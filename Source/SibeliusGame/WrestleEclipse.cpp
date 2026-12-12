// The Eclipse arena. All set pieces live on the mat so a flight takes them down
// with the match. No changes to map lights or collision.
#include "WrestlingMat.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "TableSounds.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "SibeliusGameCharacter.h"
#include "Misc/App.h"
#include "SibeliusGame.h"
#include "Misc/CommandLine.h"

void AWrestlingMat::BuildEclipse()
{
	// Genesis is the city's always-cooked material directory. Older content
	// builds can still use the original canvas and three lamps.
	auto* Sky = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Genesis/M_WrestleEclipse.M_WrestleEclipse"));
	auto* Ink = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Genesis/M_WrestleCanvas.M_WrestleCanvas"));
	auto* Neon = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Genesis/M_GenesisGlow.M_GenesisGlow"));
	auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto* Drum = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Sky || !Ink || !Neon || !Sphere || !Drum || !Mat->GetStaticMesh())
	{
		return;
	}
	NightSky = UMaterialInstanceDynamic::Create(Sky, this);
	NightCanvas = UMaterialInstanceDynamic::Create(Ink, this);
	Mat->SetMaterial(0, NightCanvas.Get());
	Markings->SetVisibility(false);
	auto Setup = [this](UStaticMeshComponent* Part, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		Part->SetupAttachment(SceneRoot);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Material);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetVisibleInRayTracing(false);
		Part->SetAffectDistanceFieldLighting(false);
		Part->SetAffectDynamicIndirectLighting(false);
	};
	auto* Dome = NewObject<UStaticMeshComponent>(this);
	Setup(Dome, Sphere, NightSky.Get());
	Dome->SetRelativeLocation(FVector(0.,0.,95.));
	Dome->SetRelativeScale3D(FVector(16.4));
	Dome->SetVisibility(false);
	Dome->RegisterComponent();
	RingSky = Dome;

	// Dark apron and warm/cool tiers of practical lights. Leave the mat's
	// original physical surface and every interaction ray untouched.
	auto Glow = [this, Neon](FLinearColor Tint, float Power)
	{
		auto* M = UMaterialInstanceDynamic::Create(Neon, this);
		M->SetVectorParameterValue(TEXT("Color"), Tint);
		M->SetScalarParameterValue(TEXT("Intensity"), Power);
		return M;
	};
	auto* Dark = Glow(FLinearColor(.004f,.009f,.025f),1.f);
	auto* Apron = NewObject<UStaticMeshComponent>(this);
	Setup(Apron, Drum, Dark);
	Apron->SetRelativeLocation(FVector(0.,0.,MatThick-7.));
	Apron->SetRelativeScale3D(FVector(16.6,16.6,.08));
	Apron->RegisterComponent();
	auto Bank = [&](UMaterialInterface* Material)
	{
		auto* C = NewObject<UInstancedStaticMeshComponent>(this);
		Setup(C, Mat->GetStaticMesh(), Material);
		C->RegisterComponent();
		return C;
	};
	auto* Brass = Bank(Glow(FLinearColor(1.f,.40f,.085f),3.4f));
	auto* Ice = Bank(Glow(FLinearColor(.045f,.53f,1.f),2.3f));
	auto* Obsidian = Bank(Dark);
	// Instanced, fixed geometry. Tall pairs of fins between banks of lamps.
	for (int32 I=0; I<144; ++I)
	{
		const double A=2.*PI*I/144.;
		const FQuat Q(FVector::UpVector,A);
		auto Piece = [&](UInstancedStaticMeshComponent* BankMesh, double R, double H, double Depth, double Width, double Height)
		{
			BankMesh->AddInstance(FTransform(Q, Q.RotateVector(FVector(R,0.,H)), FVector(Depth,Width,Height)*.01));
		};
		Piece(Obsidian, 570., 19., 14., 25.6, 35.);
		Piece(Brass, 561., 37., 2., 24.8, 1.15);
		Piece(Ice, 561., 12., 2., 24.8, .9);
		Piece(Ice, 553., 26., 1.5, 3., 1.7);
		const int32 J=FMath::Abs(I%12-6);
		const double H=48.+115.*FMath::Exp(-J*J*.57);
		Piece(Obsidian, 656., H*.5, 16., 26., H);
		Piece(J<2 ? Brass : Ice, 646., H-2., 1.4, 24., 1.4);
		if (J==0)
		{
			Piece(Brass, 646., H*.5+15., 1.4, 2., H-34.);
			for (int32 K=0; K<5; ++K)
			{
				Piece(Brass, 645., H-4.-K*4., 1., 22.-K*4., .8);
			}
			Piece(Brass, 654., H+7., 2., 1., 14.);
			Piece(Brass, 654., H+17., 3., 3., 3.);
		}
	}
	auto* Grade = NewObject<UPostProcessComponent>(this);
	Grade->SetupAttachment(SceneRoot);
	Grade->bUnbound = true;
	Grade->bEnabled = false;
	Grade->Priority = 30.f;
	auto& S=Grade->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = -1.15f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = .73f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = .48f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = .035f;
	Grade->RegisterComponent();
	RingGrade = Grade;

	// MOTES (2026-12-11): a slow swirl of glowing dust rising through the arena light, amber and
	// cyan like the lamps. Drawn before depth of field, so the lens turns the ones behind her
	// into soft orbs. Slams scatter them, slow motion slows them, and the three turns them gold
	// for his pin or red for hers.
	if (auto* MoteLook = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Genesis/M_WrestleMote.M_WrestleMote")))
	{
		auto* Dust = NewObject<UInstancedStaticMeshComponent>(this);
		Setup(Dust, Sphere, MoteLook);
		Dust->NumCustomDataFloats = 3;
		Dust->SetVisibility(false);
		Dust->RegisterComponent();
		FRandomStream R(5249380);
		const int32 MoteCount = 280;
		MoteState.SetNum(MoteCount);
		MoteKind.SetNum(MoteCount);
		TArray<FTransform> Start;
		for (int32 I = 0; I < MoteCount; ++I)
		{
			// Angle, radius (even over the floor), height through the column 0..1, phase.
			MoteState[I] = FVector4f(R.FRandRange(0.f, 2.f * PI), FMath::Sqrt(R.FRandRange(.03f, 1.f)) * 640.f, R.FRand(), R.FRandRange(0.f, 2.f * PI));
			// Orbit (rad/s, mostly one way, so it swirls), rise (cm/s), size (cm), warm 0..1.
			const float Way = R.FRand() < .8f ? 1.f : -1.f;
			MoteKind[I] = FVector4f(Way * R.FRandRange(.025f, .07f), R.FRandRange(4.f, 11.f), R.FRandRange(2.f, 4.5f), R.FRand() < .65f ? 1.f : 0.f);
			Start.Add(FTransform(FVector(0., 0., -100000.)));
		}
		Dust->AddInstances(Start, false, false);
		Motes = Dust;
	}

	// SEARCHLIGHTS (2026-12-11): six beams rise from the arena's rim into the aurora behind her,
	// each sweeping on its own slow swing, amber and cyan like the lamps. At the three they swing
	// together onto the eclipse, gold for his pin, red for hers. Engine cone, our own additive
	// beam material, placed by where the mesh's own tip sits, whatever its pivot.
	auto* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	auto* BeamLook = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Genesis/M_WrestleBeam.M_WrestleBeam"));
	if (Cone && BeamLook)
	{
		for (int32 I = 0; I < 6; ++I)
		{
			auto* Beam = NewObject<UStaticMeshComponent>(this);
			auto* Look = UMaterialInstanceDynamic::Create(BeamLook, this);
			Setup(Beam, Cone, Look);
			Beam->SetUsingAbsoluteLocation(true);
			Beam->SetUsingAbsoluteRotation(true);
			Beam->SetUsingAbsoluteScale(true);
			Beam->SetVisibility(false);
			Beam->RegisterComponent();
			Beams.Add(Beam);
			BeamLooks.Add(Look);
		}
	}
	AimEclipse(GetActorForwardVector());
}

void AWrestlingMat::AimEclipse(FVector Forward)
{
	NightAxis = Forward.GetSafeNormal2D(UE_SMALL_NUMBER,GetActorForwardVector());
	const FVector Right=FVector::CrossProduct(FVector::UpVector,NightAxis);
	const FVector Focus=MatTop()+FVector(0.,0.,117.);
	// Key, cyan edge and amber hair light. Only the broad key casts shadows.
	const FVector Local[]={{-305.,-190.,162.},{210.,280.,110.},{235.,-230.,196.}};
	const FLinearColor Tint[]={{1.f,.76f,.59f},{.055f,.53f,1.f},{1.f,.33f,.07f}};
	const float Lux[]={7.4f,17.f,18.f};
	for (int32 I=0; I<3; ++I)
	{
		auto* L=Lamps[I].Get();
		const FVector From=NightAxis*Local[I].X+Right*Local[I].Y+FVector::UpVector*Local[I].Z;
		L->SetWorldLocationAndRotation(Focus+From,(-From).Rotation());
		L->SetLightColor(Tint[I]);
		LampTint[I] = Tint[I];
		LampBase[I] = static_cast<float>(Lux[I]*From.SizeSquared()*.0001);
		L->SetIntensity(LampBase[I]);
		L->SetInnerConeAngle(24.f);
		L->SetOuterConeAngle(48.f);
		L->SetAttenuationRadius(810.f);
		L->SetSourceRadius(I==0?55.f:24.f);
		L->SetCastShadows(I==0);
		// The cyan and amber backlights turned Kaia's hair white up close (2026-12-11): strands
		// scatter a backlight straight through. They light channel 2 only (AI City uses 1), which RimLit gives the
		// wrestlers' skin and clothes but never their hair; the key lights everything.
		L->SetLightingChannels(I==0, false, I!=0);
	}
}

void AWrestlingMat::TickEclipse(float Dt)
{
	if (bSlowing)
	{
		// Real seconds, not the slowed ones: the ease back must not stretch itself.
		SlowAge += static_cast<float>(FApp::GetDeltaTime());
		if (!bPlayerBout || SlowAge >= SlowHold + SlowEase)
		{
			EndEclipseSlow();
		}
		else
		{
			const float T = FMath::Clamp((SlowAge - SlowHold) / FMath::Max(SlowEase, .01f), 0.f, 1.f);
			UGameplayStatics::SetGlobalTimeDilation(this, FMath::Lerp(SlowDepth, 1.f, T * T * (3.f - 2.f * T)));
		}
	}
	Glory = FMath::FInterpConstantTo(Glory, 0.f, Dt, .22f);
	GloryAge = FMath::Min(GloryAge + Dt, 10.f);
	const auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
	const bool bOn=Camera && (bPlayerBout || FVector::DistSquared(Camera->GetCameraLocation(),MatTop())<FMath::Square(715.));
	if (bOn!=RingGrade->bEnabled)
	{
		RingGrade->bEnabled=bOn;
		RingSky->SetVisibility(bOn);
		if (Motes.IsValid())
		{
			Motes->SetVisibility(bOn);
		}
		for (const TWeakObjectPtr<UStaticMeshComponent>& Beam : Beams)
		{
			if (Beam.IsValid())
			{
				Beam->SetVisibility(bOn);
			}
		}
		// Preserve the live score sign in AI City. Keep capture frames clean.
		if (FParse::Param(FCommandLine::Get(),TEXT("WrestlePlay")) ||
			FCString::Strifind(FCommandLine::Get(),TEXT("WrestleShots=")))
		{
			Sign->SetVisibility(!bOn);
		}
		if (bOn && !bPlayerBout)
		{
			AimEclipse(-ViewDir());
		}
	}
	if (!bOn)
	{
		return;
	}
	if (bNightPlayer!=bPlayerBout)
	{
		bNightPlayer=bPlayerBout;
		AimEclipse(bPlayerBout ? BoutLine : -ViewDir());
		LastLowHip=0.f;
	}
	// Detect the actual landing from the lower pelvis, not an animation's
	// nominal duration. Both the ringside match and playable bout use this.
	ImpactAge=FMath::Min(ImpactAge+Dt,10.f);
	const auto* Me=bPlayerBout ? Cast<ASibeliusGameCharacter>(UGameplayStatics::GetPlayerPawn(this,0)) : nullptr;
	const auto* A=Me ? Me->GetFirstPersonMesh() : MatchBody(0);
	const auto* B=bPlayerBout && Foe<0 ? nullptr : MatchBody(bPlayerBout ? Foe : 1);
	if (IsValid(A) && IsValid(B) && (Phase==EPhase::Match || Phase==EPhase::PlayerBout))
	{
		static const FName Pelvis(TEXT("pelvis"));
		const float Hip=static_cast<float>(FMath::Min(A->GetBoneLocation(Pelvis).Z,B->GetBoneLocation(Pelvis).Z)-MatZ);
		if (Hip<37.f && LastLowHip>=37.f && ImpactAge>1.2f)
		{
			ImpactAge=0.f;
			TableSounds::Play(this,ETableSound::BowlRelease,.85f,.76f);
			TableSounds::Play(this,ETableSound::KartSlap,.37f,.60f);
			if (!BoutNow.bKickable && !BoutNow.bHolding)
			{
				EclipseMoment(.12f,.10f,.85f);   // the slam, not a buck under a pin
			}
		}
		LastLowHip=Hip;
	}
	// Every slam and count flashes the three lamps on the wrestlers, and they settle back.
	const float Flash = ImpactAge < 1.5f ? FMath::Exp(-ImpactAge * 5.f) : 0.f;
	// At the three the lamps on the wrestlers wash gold for his pin, red for hers, with the
	// searchlights, and drift back to their own colours over about seven seconds (2026-12-11).
	const float Wash = FMath::SmoothStep(0.f, .35f, FMath::Abs(Glory)) * (1.f - FMath::SmoothStep(4.5f, 7.f, GloryAge));
	// THE ARENA BREATHES WITH HER (2026-12-11): in his bout the lamps on the wrestlers rise and
	// fall with her breathing, and dim as she gathers for a surge, the whole room holding its
	// breath, then come back up as she pushes.
	const bool bBreathe = bPlayerBout && FaceMesh.IsValid();
	const float Breath = bBreathe ? (.5f + .5f * FMath::Sin(FaceBreath)) : .5f;
	const float Held = bBreathe ? FaceGather : 0.f;
	const float Room = (1.f + .16f * (Breath - .5f) * (1.f - Held)) * (1.f - .3f * Held);
	if (Flash > .002f || bLampFlash || Wash > .002f || bLampWash || bBreathe || bLampBreath)
	{
		bLampFlash = Flash > .002f;
		bLampWash = Wash > .002f;
		bLampBreath = bBreathe;
		const FLinearColor Won = Glory >= 0.f ? FLinearColor(1.f, .7f, .32f) : FLinearColor(1.f, .1f, .05f);
		for (int32 I = 0; I < 3 && I < Lamps.Num(); ++I)
		{
			if (Lamps[I])
			{
				Lamps[I]->SetIntensity(LampBase[I] * (1.f + 1.8f * Flash) * (1.f + .5f * Wash) * (I == 0 ? 1.f : Room) * (I == 0 ? 1.f - .15f * Held : 1.f));
				Lamps[I]->SetLightColor(FMath::Lerp(LampTint[I], Won, Wash * (I == 0 ? .55f : .9f)));
			}
		}
	}
	// A LENS ON HER (2026-12-11). In his bout the view focuses on her face and the arena and city
	// behind go soft, the way a long lens sees a fighter. A wide view barely blurs, so the lens
	// gets a bigger sensor for a longer focal length at the same field of view. At the three the
	// focus pulls out to the eclipse with his eyes. Every impact jolts the picture: the colours
	// fringe and the frame darkens for a moment.
	{
		FPostProcessSettings& S = RingGrade->Settings;
		USkeletalMeshComponent* Face = FaceMesh.Get();
		const bool bLens = bPlayerBout && Camera && Face && FaceHead != INDEX_NONE
			&& !FParse::Param(FCommandLine::Get(), TEXT("WrestleNoLens"));
		if (bLens)
		{
			const float Real = (float)FApp::GetDeltaTime();
			// On her eyes, not the head bone: that sits a hand's width behind them, and close up in a
			// takedown her face went soft.
			const FTransform Head = Face->GetBoneTransform(FaceHead);
			const FVector Eyes = Head.GetLocation() + Head.TransformVectorNoScale(FaceUp) * 9.0 + Head.TransformVectorNoScale(FaceFwd) * 8.0;
			const float Near = (float)FVector::Dist(Camera->GetCameraLocation(), Eyes);
			const float Want = FMath::Lerp(FMath::Max(Near, 25.f), 4000.f, FMath::Clamp(BoutSkyLift, 0.f, 1.f));
			LensFocus = LensFocus <= 0.f ? Want : FMath::Exp(FMath::FInterpTo(FMath::Loge(LensFocus), FMath::Loge(Want), Real, 14.f));
			S.bOverride_DepthOfFieldFocalDistance = true;
			S.DepthOfFieldFocalDistance = LensFocus;
			S.bOverride_DepthOfFieldFstop = true;
			// The sharp zone shrinks with the square of the distance: right in his face only her
			// eyes were sharp and her mouth went soft. Stop down up close, as a focus puller would.
			S.DepthOfFieldFstop = FMath::Clamp(2.f * FMath::Square(55.f / FMath::Max(LensFocus, 1.f)), 2.f, 11.f);
			S.bOverride_DepthOfFieldSensorWidth = true;
			S.DepthOfFieldSensorWidth = 48.f;
		}
		else if (S.bOverride_DepthOfFieldFocalDistance)
		{
			S.bOverride_DepthOfFieldFocalDistance = false;
			S.bOverride_DepthOfFieldFstop = false;
			S.bOverride_DepthOfFieldSensorWidth = false;
			LensFocus = 0.f;
		}
		const float Kick = bPlayerBout ? Flash : 0.f;
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 2.6f * Kick;
		S.VignetteIntensity = .48f + .32f * Kick;
		S.BloomIntensity = .73f + .45f * Kick;
	}
	if (UInstancedStaticMeshComponent* Dust = Motes.Get())
	{
		const float Now = (float)GetWorld()->GetTimeSeconds();
		const FVector Hub = MatTop();
		const FVector Eye = Camera->GetCameraLocation();
		const float G = FMath::Clamp(Glory, 0.f, 1.f), L = FMath::Clamp(-Glory, 0.f, 1.f);
		const float Lift = 1.f + 2.5f * FMath::Abs(Glory);
		const FLinearColor Amber(1.f, .5f, .2f), Cyan(.2f, .55f, 1.f), Gold(1.f, .7f, .25f), Red(1.f, .1f, .06f);
		TArray<FTransform> Xf;
		Xf.SetNum(MoteState.Num());
		for (int32 I = 0; I < MoteState.Num(); ++I)
		{
			FVector4f& M = MoteState[I];
			const FVector4f& K = MoteKind[I];
			M.X += K.X * Dt * Lift;
			M.Z += K.Y * Dt * Lift / 320.f;
			if (M.Z > 1.f)
			{
				M.Z -= 1.f;
			}
			// A slam blows them outward for a breath and they drift back.
			const float Rad = M.Y + 70.f * Flash * (1.f - M.Y / 900.f);
			const FVector P = Hub + FVector(FMath::Cos(M.X) * Rad, FMath::Sin(M.X) * Rad, 8. + M.Z * 320.)
				+ FVector(FMath::Sin(Now * .7f + M.W) * 9.f, FMath::Cos(Now * .53f + M.W) * 9.f, FMath::Sin(Now * 1.1f + M.W) * 5.f);
			Xf[I] = FTransform(FRotator::ZeroRotator, P, FVector(K.Z * .01f));
			// Fade in at the floor and out at the top, twinkle, and never a blot right on the lens.
			const float Near = FMath::SmoothStep(30.f, 90.f, (float)FVector::Dist(P, Eye));
			const float Bright = 24.f * FMath::Sin(PI * M.Z) * (.65f + .35f * FMath::Sin(Now * 2.3f + M.W * 3.f)) * Near * (1.f + 1.5f * Flash);
			FLinearColor C = FMath::Lerp(Cyan, Amber, K.W);
			C = FMath::Lerp(C, Gold, G);
			C = FMath::Lerp(C, Red, L);
			const float Data[3] = {C.R * Bright, C.G * Bright, C.B * Bright};
			Dust->SetCustomData(I, MakeArrayView(Data, 3), false);
		}
		Dust->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	}
	if (Beams.Num() == BeamLooks.Num() && Beams.Num() > 0 && Beams[0].IsValid())
	{
		const float Now = (float)GetWorld()->GetTimeSeconds();
		const FVector Hub = MatTop();
		const FBox Box = Beams[0]->GetStaticMesh()->GetBoundingBox();
		const double Tall = FMath::Max(Box.Max.Z - Box.Min.Z, 1.0);
		const double Wide = FMath::Max(Box.Max.X - Box.Min.X, 1.0) * .5;
		const FVector Sun = (Hub + EclipseDir() * 800.0);
		const float G = FMath::Clamp(Glory, 0.f, 1.f), L = FMath::Clamp(-Glory, 0.f, 1.f);
		const float Converge = FMath::SmoothStep(0.f, .35f, FMath::Abs(Glory)) * (1.f - FMath::SmoothStep(4.5f, 7.f, GloryAge));
		const FLinearColor Amber(1.f, .55f, .2f), Cyan(.2f, .55f, 1.f), Gold(1.f, .72f, .3f), Red(1.f, .1f, .05f);
		for (int32 I = 0; I < Beams.Num(); ++I)
		{
			UStaticMeshComponent* Beam = Beams[I].Get();
			UMaterialInstanceDynamic* Look = BeamLooks[I].Get();
			if (!Beam || !Look)
			{
				continue;
			}
			const double Bearing = 2.0 * PI * I / Beams.Num() + .35;
			const FVector Out(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.);
			const FVector Side(-Out.Y, Out.X, 0.);
			const FVector Foot = Hub + Out * 600.0 + FVector(0., 0., 30.);
			const float Swing = FMath::DegreesToRadians(42.f * FMath::Sin(Now * (.19f + .03f * I) + I * 1.7f));
			const float Lean = FMath::DegreesToRadians(24.f + 9.f * FMath::Sin(Now * (.13f + .02f * I) + I * 2.3f));
			const FVector Toward = -Out * FMath::Cos(Swing) + Side * FMath::Sin(Swing);
			FVector Dir = (FVector::UpVector * FMath::Cos(Lean) + Toward * FMath::Sin(Lean)).GetSafeNormal();
			Dir = FMath::Lerp(Dir, (Sun - Foot).GetSafeNormal(), Converge).GetSafeNormal();
			const double Length = 1000.0;
			const double Reach = 95.0;   // the beam's radius at its far end
			const FQuat Turn = FRotationMatrix::MakeFromZ(-Dir).ToQuat();   // the mesh's tip (+Z) at the foot
			const FVector Scale(Reach / Wide, Reach / Wide, Length / Tall);
			const FVector Loc = Foot - Turn.RotateVector(FVector(0., 0., Box.Max.Z * Scale.Z));
			Beam->SetWorldTransform(FTransform(Turn, Loc, Scale));
			FLinearColor C = (I % 2) ? Cyan : Amber;
			C = FMath::Lerp(C, Gold, G * Converge);
			C = FMath::Lerp(C, Red, L * Converge);
			const float Bright = .7f * (1.f + 1.4f * Flash) * (1.f + 1.6f * Converge);
			Look->SetVectorParameterValue(TEXT("Colour"), C * Bright);
			Look->SetVectorParameterValue(TEXT("Foot"), FLinearColor(Foot.X, Foot.Y, Foot.Z, 0.f));
			Look->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Dir.X, Dir.Y, Dir.Z, 0.f));
			Look->SetScalarParameterValue(TEXT("Length"), (float)Length);
		}
	}
	NightLead=FMath::FInterpTo(NightLead,bPlayerBout ? Balance : 0.f,Dt,5.f);
	const FLinearColor Bearing(NightAxis.X,NightAxis.Y,NightLead,1.);
	for (auto* Material : {NightSky.Get(),NightCanvas.Get()})
	{
		Material->SetVectorParameterValue(TEXT("Bearing"),Bearing);
		Material->SetScalarParameterValue(TEXT("ImpactAge"),ImpactAge);
		Material->SetScalarParameterValue(TEXT("Glory"),Glory);
	}
}

void AWrestlingMat::FitEclipseKit(USkeletalMeshComponent* Body, int32 Slot)
{
	// The neutral training kit is part of the baked body texture. Use the
	// instance's own albedo to select the fabric without editing the cast.
	auto* Existing = Body->GetMaterial(0);
	UTexture* Source = nullptr;
	if (!Existing || Body->GetOverlayMaterial() ||
		!Existing->GetTextureParameterValue(FName(TEXT("Basecolor Baked VT")),Source) ||
		!Source || Source->GetName()!=TEXT("T_Body_BC_VT"))
	{
		return;
	}
	auto* Kit = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Genesis/M_WrestleKit.M_WrestleKit"));
	if (Kit)
	{
		auto* Instance=UMaterialInstanceDynamic::Create(Kit,Body);
		Instance->SetTextureParameterValue(TEXT("ClothSource"),Source);
		Instance->SetVectorParameterValue(TEXT("Team"),Slot==0 ?
			FLinearColor(.008f,.23f,.38f) : FLinearColor(.42f,.008f,.068f));
		Body->SetOverlayMaterial(Instance);
	}
}

void AWrestlingMat::EclipseMoment(float Depth, float HoldSec, float EaseSec, float GloryKick)
{
	if (GloryKick != 0.f)
	{
		Glory = GloryKick;
		GloryAge = 0.f;
		ThreeSign = GloryKick > 0.f ? 1.f : -1.f;
	}
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] eclipse moment: time x%.2f for %.2f s, glory %+.0f"), Depth, HoldSec + EaseSec, GloryKick);
	// Spectators in the city keep their own time; only his bout slows.
	if (!bPlayerBout || Depth >= 1.f || FParse::Param(FCommandLine::Get(), TEXT("WrestleNoSlow")))
	{
		return;
	}
	SlowDepth = Depth;
	SlowHold = HoldSec;
	SlowEase = EaseSec;
	SlowAge = 0.f;
	bSlowing = true;
	UGameplayStatics::SetGlobalTimeDilation(this, Depth);
}

void AWrestlingMat::EndEclipseSlow()
{
	if (bSlowing)
	{
		bSlowing = false;
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
}

void AWrestlingMat::EclipseCount(const FString& Say, bool bHisPin)
{
	if (!NightSky.IsValid())
	{
		return;
	}
	// The count slaps the mat: a ring rolls out from under them and the sky answers. The three is
	// the fall: time slows, and the eclipse blazes (his) or bleeds red (hers).
	if (Say == TEXT("1") || Say == TEXT("2"))
	{
		ImpactAge = 0.f;
		TableSounds::Play(this, ETableSound::Bumper, .55f, Say == TEXT("1") ? .55f : .62f);
	}
	else if (Say == TEXT("3"))
	{
		ImpactAge = 0.f;
		TableSounds::Play(this, ETableSound::Bumper, .7f, .7f);
		TableSounds::Play(this, bHisPin ? ETableSound::KartChest : ETableSound::LanternOver, .5f, 1.f);
		EclipseMoment(.35f, .45f, 1.6f, bHisPin ? 1.f : -1.f);
	}
	else if (Say.Contains(TEXT("KICK")) || Say.Contains(TEXT("FREE")))
	{
		ImpactAge = 0.f;
		TableSounds::Play(this, ETableSound::Bumper, .6f, .5f);
		EclipseMoment(.3f, .12f, .7f);
	}
}

FVector AWrestlingMat::EclipseDir() const
{
	// The sky shader's sun axis (-.625, .245, 1) in its frame: across, up, along the bearing.
	const FVector F = NightAxis.GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector());
	const FVector R(-F.Y, F.X, 0.);
	return (R * -.625 + F + FVector::UpVector * .245).GetSafeNormal();
}

void AWrestlingMat::RimLit(AActor* Who)
{
	if (!Who)
	{
		return;
	}
	TArray<UPrimitiveComponent*> Parts;
	Who->GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts)
	{
		// By name: the groom's class lives in the hair plugin, which this module does not link.
		if (Part && !Part->GetClass()->GetName().Contains(TEXT("Groom")))
		{
			const FLightingChannels Was = Part->LightingChannels;
			Part->SetLightingChannels(Was.bChannel0, Was.bChannel1, true);
		}
	}
}
