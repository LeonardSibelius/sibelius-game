// HER FACE IN HIS BOUT (2026-12-11). From his eyes her face is the whole show, and it sat
// still: the struggle now reads on it. Effort in the lock-up and under his pin, pain when she
// is thrown or held down, a smirk as she drives him back and a grin on her three; she breathes
// hard after a fall, mouth open, and blinks.
//
// HOW IT REACHES HER FACE. The face's post-process graph (ABP_Face_PostProcess) copies the body's
// pose AND its curves, then RigLogic turns MetaHuman control curves (CTRL_expressions_*) into the
// face's joints and blend shapes. So the controls are set on her body's clip player
// (UWrestleAnimInstance::SetFaceCurve) and the face rig does the rest, joints and all. Driving the
// face's blend shapes alone was tried first: at full strength they barely moved her brows, since
// a MetaHuman's expressions are mostly joints.
#include "WrestlingMat.h"
#include "WrestleAnimInstance.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "AnimationRuntime.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

namespace WrestleFaceDetail
{
	// Weights per mood: effort, pain, joy, and the gather before her surge (left out = 0). The smile
	// is a little lopsided: a smirk, not a mask. Gathering, her lips press shut over bared teeth.
	struct FControl { const TCHAR* Name; float Effort, Pain, Joy, Gather; };
	const FControl Controls[] = {
		{TEXT("browDownL"), .85f, .35f, 0.f, .55f},    {TEXT("browDownR"), .85f, .35f, 0.f, .55f},
		{TEXT("browLateralL"), .6f, .35f, 0.f},        {TEXT("browLateralR"), .6f, .35f, 0.f},
		{TEXT("browRaiseInL"), 0.f, .6f, 0.f},         {TEXT("browRaiseInR"), 0.f, .6f, 0.f},
		{TEXT("browRaiseOuterL"), 0.f, 0.f, .3f},      {TEXT("browRaiseOuterR"), 0.f, 0.f, .2f},
		{TEXT("eyeSquintInnerL"), .6f, .75f, .25f, .7f}, {TEXT("eyeSquintInnerR"), .6f, .75f, .25f, .7f},
		{TEXT("eyeCheekRaiseL"), .35f, .3f, .7f},      {TEXT("eyeCheekRaiseR"), .35f, .3f, .55f},
		{TEXT("noseWrinkleL"), .5f, .45f, 0.f},        {TEXT("noseWrinkleR"), .5f, .45f, 0.f},
		{TEXT("mouthStretchL"), .55f, .65f, 0.f, -.7f}, {TEXT("mouthStretchR"), .55f, .65f, 0.f, -.7f},
		{TEXT("mouthUpperLipRaiseL"), .4f, .35f, 0.f, -.6f}, {TEXT("mouthUpperLipRaiseR"), .4f, .35f, 0.f, -.6f},
		{TEXT("mouthCornerDepressL"), 0.f, .3f, 0.f},  {TEXT("mouthCornerDepressR"), 0.f, .3f, 0.f},
		{TEXT("mouthCornerPullL"), 0.f, 0.f, .85f},    {TEXT("mouthCornerPullR"), 0.f, 0.f, .6f},
		{TEXT("neckStretchL"), .75f, .5f, 0.f},        {TEXT("neckStretchR"), .75f, .5f, 0.f},
		{TEXT("jawChinCompressL"), .45f, .25f, 0.f},   {TEXT("jawChinCompressR"), .45f, .25f, 0.f},
		{TEXT("mouthLipsPressL"), 0.f, 0.f, 0.f, .8f},  {TEXT("mouthLipsPressR"), 0.f, 0.f, 0.f, .8f},
		{TEXT("noseNostrilDilateL"), 0.f, 0.f, 0.f, .75f}, {TEXT("noseNostrilDilateR"), 0.f, 0.f, 0.f, .75f},
		{TEXT("jawClenchL"), 0.f, 0.f, 0.f, .6f},       {TEXT("jawClenchR"), 0.f, 0.f, 0.f, .6f},
	};
	FName Ctrl(const TCHAR* Short) { return FName(*(FString(TEXT("CTRL_expressions_")) + Short)); }

	USkeletalMeshComponent* FaceOf(AActor* Who)
	{
		TArray<USkeletalMeshComponent*> Meshes;
		if (Who)
		{
			Who->GetComponents<USkeletalMeshComponent>(Meshes);
		}
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			const FString Name = Mesh ? Mesh->GetName() : FString();
			if (Name.Contains(TEXT("Face")) && !Name.Contains(TEXT("PostProcess")))
			{
				return Mesh;
			}
		}
		return nullptr;
	}

	UWrestleAnimInstance* PlayerOn(USkeletalMeshComponent* Body)
	{
		return Body ? Cast<UWrestleAnimInstance>(Body->GetAnimInstance()) : nullptr;
	}
}

void AWrestlingMat::BeginFace(AActor* Who)
{
	using namespace WrestleFaceDetail;
	EndFace();
	USkeletalMeshComponent* Face = FaceOf(Who);
	if (!Face || Foe < 0 || FParse::Param(FCommandLine::Get(), TEXT("WrestleNoFace")))
	{
		return;
	}
	FaceMesh = Face;
	// No forced LOD: forcing one re-binds her hair groom, which blinks grey then bald for two
	// frames as the bout starts. Close up she is at LOD0 anyway.
	FaceEffort = FacePain = FaceJoy = 0.f;
	FaceBlinkIn = 1.5f;
	FaceBlinkAge = 1.f;
	FaceHard = 0.f;
	FaceSweat = .3f;     // she has been wrestling the match already
	FaceGather = 0.f;
	FaceSweatShown = -1.f;
	FaceLastFall = 0.f;
	FaceGaze = 0.f;
	FaceGlanceIn = 1.f;
	FaceGlanceAge = 1.f;
	FaceHead = Face->GetBoneIndex(TEXT("head"));
	if (FaceHead != INDEX_NONE && Face->GetSkinnedAsset())
	{
		// Her face's forward and up in the head bone's own space, from the reference pose, where a
		// MetaHuman faces +Y and stands along +Z.
		const FTransform Ref = FAnimationRuntime::GetComponentSpaceTransformRefPose(Face->GetSkinnedAsset()->GetRefSkeleton(), FaceHead);
		FaceFwd = Ref.InverseTransformVectorNoScale(FVector(0., 1., 0.));
		FaceUp = Ref.InverseTransformVectorNoScale(FVector(0., 0., 1.));
	}
	// The controls are the face rig's; say which of ours it does not know, so a rename shows.
	TArray<FName> Known;
	if (const USkeletalMesh* Mesh = Face->GetSkeletalMeshAsset())
	{
		if (const USkeleton* Skeleton = Mesh->GetSkeleton())
		{
			Skeleton->GetCurveMetaDataNames(Known);
		}
	}
	FString Missing;
	for (const FControl& C : Controls)
	{
		if (!Known.Contains(Ctrl(C.Name)))
		{
			Missing += FString(C.Name) + TEXT(" ");
		}
	}
	for (const TCHAR* C : {TEXT("jawOpen"), TEXT("eyeBlinkL"), TEXT("eyeBlinkR"), TEXT("mouthLowerLipDepressL"), TEXT("mouthLowerLipDepressR"),
		TEXT("eyeLookRightL"), TEXT("eyeLookLeftL"), TEXT("eyeLookUpL"), TEXT("eyeLookDownL")})
	{
		if (!Known.Contains(Ctrl(C)))
		{
			Missing += FString(C) + TEXT(" ");
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[Wrestle] face: %s, %d face curves known; unknown controls: %s"),
		*Face->GetName(), Known.Num(), Missing.IsEmpty() ? TEXT("none") : *Missing);
}

void AWrestlingMat::EndFace()
{
	using namespace WrestleFaceDetail;
	if (Foe >= 0 && Foe <= 1)
	{
		if (UWrestleAnimInstance* Player = PlayerOn(W[Foe].Body))
		{
			Player->ClearFaceCurves();
		}
		ShowSweat(0.f);
	}
	FaceMesh.Reset();
}

void AWrestlingMat::ShowSweat(float Wet)
{
	// SWEAT (2026-12-11): her skin glistens more the longer and harder she wrestles: the
	// MetaHuman skin's own post-bake roughness and specular dials, on her body and her face.
	if (FMath::Abs(Wet - FaceSweatShown) < .01f || Foe < 0 || Foe > 1)
	{
		return;
	}
	FaceSweatShown = Wet;
	const float Rough = FMath::Lerp(1.f, .45f, Wet);
	const float Shine = FMath::Lerp(1.f, 1.45f, Wet);
	for (USkeletalMeshComponent* Skin : {W[Foe].Body, FaceMesh.Get()})
	{
		if (Skin)
		{
			Skin->SetScalarParameterValueOnMaterials(TEXT("Roughness Global Multiply Post-Bake"), Rough);
			Skin->SetScalarParameterValueOnMaterials(TEXT("Specular Global Multiply Post-Bake"), Shine);
		}
	}
}

void AWrestlingMat::TickFace(float Dt)
{
	using namespace WrestleFaceDetail;
	UWrestleAnimInstance* Player = FaceMesh.IsValid() && Foe >= 0 && Foe <= 1 ? PlayerOn(W[Foe].Body) : nullptr;
	if (!Player)
	{
		return;
	}
	// What the struggle asks of her face. Balance: -1 she has driven him off, +1 he has broken her.
	float Effort = .08f, Pain = 0.f, Joy = 0.f;
	const bool bLocked = Hold == EHold::Closing || Hold == EHold::Struggle;
	if (bLocked)
	{
		Effort = .35f + .65f * FMath::Clamp(FoeForce, 0.f, 1.f);
		Pain = FMath::Max(0.f, Balance) * .55f;   // strain, not tears
		Joy = FMath::Max(0.f, -Balance) * .45f;
	}
	else if (Hold == EHold::Won)
	{
		Pain = .45f;   // he broke her grip
		Effort = .3f;
	}
	else if (Hold == EHold::Lost)
	{
		Joy = .6f;     // she drove him back
	}
	else if (Hold == EHold::Moves)
	{
		if (BoutNow.bHolding)
		{
			Effort = .55f + .4f * KickOut;   // fighting up from under his pin
			Pain = .6f;
		}
		else if (BoutNow.bKickable)
		{
			Effort = .45f;                    // bearing down on his
			Joy = .35f + .2f * FMath::Clamp(HoldAge, 0.f, 2.f);
		}
		else if (BoutNow.bEmbrace)
		{
			Effort = BoutNow.bHeAttacks ? .45f : .25f;
			Pain = BoutNow.bHeAttacks ? .35f : 0.f;
			Joy = BoutNow.bHeAttacks ? 0.f : .5f;
		}
		else if (BoutNow.Row != INDEX_NONE)
		{
			// A throw: she strains to put him down, or braces as she goes over.
			Effort = BoutNow.bHeAttacks ? .3f : .9f;
			Pain = BoutNow.bHeAttacks ? .75f : 0.f;
		}
	}
	// The three: hers is a grin, his leaves her hurting, and either lasts through the get-up,
	// where he can see it (at the three itself his eyes are on the eclipse).
	const float After = ThreeSign != 0.f ? 1.f - FMath::SmoothStep(5.f, 8.f, GloryAge) : 0.f;
	if (ThreeSign < 0.f && After > 0.f)
	{
		Joy = FMath::Max(Joy, After);
		Effort *= 1.f - After;
		Pain *= 1.f - After;
	}
	else if (ThreeSign > 0.f && After > 0.f)
	{
		Pain = FMath::Max(Pain, .7f * After);
		Effort *= 1.f - .7f * After;
		Joy *= 1.f - After;
	}
	// Rise fast, let go slower: a face that snaps into strain and eases out of it.
	auto Ease = [Dt](float& Now, float Want)
	{
		Now = FMath::FInterpTo(Now, FMath::Clamp(Want, 0.f, 1.f), Dt, Want > Now ? 7.f : 2.5f);
	};
	Ease(FaceEffort, Effort);
	Ease(FacePain, Pain);
	Ease(FaceJoy, Joy);
	// HER TELL (2026-12-11): just before she surges in the lock-up, or bucks under his pin, she
	// gathers: a sharp breath in, her eyes lock on his and narrow, lips pressed, nostrils wide, jaw
	// set. Read her face and brace.
	float GatherWant = 0.f;
	if (Hold == EHold::Struggle)
	{
		GatherWant = 1.f - FMath::SmoothStep(.12f, .7f, FoeNextSurge);
	}
	else if (Hold == EHold::Moves && BoutNow.bHolding)
	{
		GatherWant = .7f * (1.f - FMath::SmoothStep(.1f, .45f, FoeNextSurge));
	}
	FaceGather = FMath::FInterpTo(FaceGather, GatherWant, Dt, 16.f);
	for (const FControl& C : Controls)
	{
		const float V = FaceEffort * C.Effort + FacePain * C.Pain + FaceJoy * C.Joy + FaceGather * C.Gather;
		Player->SetFaceCurve(Ctrl(C.Name), FMath::Clamp(V, 0.f, 1.f));
	}

	// Breath: hard after every fall (the slam or the three), easing to calm over some seconds;
	// her mouth opens on each breath in, wider the harder she breathes.
	if (ImpactAge < FaceLastFall)
	{
		FaceHard = 1.f;
	}
	FaceLastFall = ImpactAge;
	FaceHard = FMath::Max(FaceHard - Dt / 9.f, FMath::Max(FaceEffort, FacePain) * .45f);
	// Sweat builds with the work, faster the harder she strains, and never dries mid-bout.
	FaceSweat = FMath::Min(1.f, FaceSweat + Dt * (.012f + .05f * FMath::Max(FaceEffort, FaceHard)));
	if (!FParse::Param(FCommandLine::Get(), TEXT("WrestleNoSweat")))
	{
		ShowSweat(FaceSweat);
	}
	FaceBreath += Dt * PI * 2.f * (.28f + .42f * FaceHard);
	const float In = .5f + .5f * FMath::Sin(FaceBreath);
	const float Inhale = FaceGather < .5f ? FaceGather * 2.f : (1.f - FaceGather) * 2.f;
	const float Open = ((.02f + .22f * FaceHard) * In + .12f * FaceJoy) * (1.f - FaceGather) + .16f * Inhale;
	Player->SetFaceCurve(Ctrl(TEXT("jawOpen")), FMath::Clamp(Open, 0.f, 1.f));
	const float Part = (.05f + .3f * FaceHard) * In;
	Player->SetFaceCurve(Ctrl(TEXT("mouthLowerLipDepressL")), Part);
	Player->SetFaceCurve(Ctrl(TEXT("mouthLowerLipDepressR")), Part);

	// Blinks every two to five seconds; eyes screwed half shut in pain.
	FaceBlinkIn -= Dt;
	if (FaceBlinkIn <= 0.f)
	{
		FaceBlinkIn = FMath::FRandRange(2.f, 5.f);
		FaceBlinkAge = 0.f;
	}
	FaceBlinkAge += Dt;
	const float Lid = FaceBlinkAge < .16f ? FMath::Sin(PI * FaceBlinkAge / .16f) : 0.f;
	const float Shut = FMath::Clamp(FMath::Max(Lid, FacePain * .35f), 0.f, 1.f);
	Player->SetFaceCurve(Ctrl(TEXT("eyeBlinkL")), Shut);
	Player->SetFaceCurve(Ctrl(TEXT("eyeBlinkR")), Shut);

	// HER EYES FIND HIS (2026-12-11). Her head already turns to him in the lock-up; her eyes now
	// hold his, through the lock-up, either pin and her grin, with a quick glance away now and
	// then. Beaten, she looks down. Where he is, in her face's own frame, becomes the rig's four
	// look controls per eye.
	float GazeWant = 0.f, Down = 0.f;
	if (bLocked || Hold == EHold::Won || Hold == EHold::Lost || Hold == EHold::Squared)
	{
		GazeWant = 1.f;
	}
	else if (Hold == EHold::Moves)
	{
		GazeWant = BoutNow.bKickable ? 1.f : BoutNow.bHolding ? .8f : BoutNow.bEmbrace ? .7f : 0.f;
	}
	if (ThreeSign < 0.f && After > 0.f)
	{
		GazeWant = 1.f;           // her grin, at him
	}
	else if (ThreeSign > 0.f && After > 0.f)
	{
		GazeWant = 0.f;           // beaten: eyes down
		Down = .45f * After;
	}
	FaceGlanceIn -= Dt;
	if (FaceGlanceIn <= 0.f)
	{
		FaceGlanceIn = FMath::FRandRange(1.8f, 4.5f) * (bLocked ? 1.6f : 1.f);   // locked up, she holds his eyes longer
		FaceGlanceAge = 0.f;
		FaceGlance = FVector2D(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-12.f, 2.f));
	}
	FaceGlanceAge += Dt;
	const bool bGlancing = FaceGlanceAge < .35f && FaceGather < .2f;
	if (FaceGather > .2f)
	{
		GazeWant = FMath::Max(GazeWant, 1.f);
	}
	float Yaw = 0.f, Pitch = 0.f;
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	USkeletalMeshComponent* Face = FaceMesh.Get();
	if (Camera && FaceHead != INDEX_NONE && !FaceFwd.IsNearlyZero())
	{
		const FTransform Head = Face->GetBoneTransform(FaceHead);
		const FVector Fwd = Head.TransformVectorNoScale(FaceFwd).GetSafeNormal();
		const FVector Up = Head.TransformVectorNoScale(FaceUp).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(Up, Fwd).GetSafeNormal();
		const FVector Eyes = Head.GetLocation() + Up * 9.0 + Fwd * 8.0;
		const FVector To = (Camera->GetCameraLocation() - Eyes).GetSafeNormal();
		Yaw = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(To, Right), FVector::DotProduct(To, Fwd)));
		Pitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(To, Up), -1.0, 1.0)));
		if (FMath::Abs(Yaw) > 65.f)
		{
			GazeWant = 0.f;       // he is behind her shoulder: no straining round for him
		}
	}
	else
	{
		GazeWant = 0.f;
	}
	if (bGlancing)
	{
		Yaw += FaceGlance.X;
		Pitch += FaceGlance.Y;
	}
	FaceGaze = FMath::FInterpTo(FaceGaze, GazeWant, Dt, 6.f);
	// Her right is the rig's Right; a full control turns the eye about thirty-five degrees across
	// and thirty up or down.
	// (Checked 2026-12-11: eyeLookRight turns her eyes to her own right.)
	const float Across = FMath::Clamp(Yaw / 35.f, -1.f, 1.f) * FaceGaze;
	const float Lift = FMath::Clamp(Pitch / 30.f, -1.f, 1.f) * FaceGaze;
	const float LookDown = FMath::Clamp(FMath::Max(-Lift, 0.f) + Down, 0.f, 1.f);
	for (const TCHAR* Eye : {TEXT("L"), TEXT("R")})
	{
		Player->SetFaceCurve(Ctrl(*(FString(TEXT("eyeLookRight")) + Eye)), FMath::Max(Across, 0.f));
		Player->SetFaceCurve(Ctrl(*(FString(TEXT("eyeLookLeft")) + Eye)), FMath::Max(-Across, 0.f));
		Player->SetFaceCurve(Ctrl(*(FString(TEXT("eyeLookUp")) + Eye)), FMath::Max(Lift, 0.f));
		Player->SetFaceCurve(Ctrl(*(FString(TEXT("eyeLookDown")) + Eye)), LookDown);
	}
	static bool bLogged = false;   // once a bout's worth: is the frame right?
	if (FaceGaze > .9f && !bLogged && bLocked)
	{
		bLogged = true;
		UE_LOG(LogTemp, Display, TEXT("[Wrestle] face gaze: him at %.0f deg across, %.0f up, in her face's frame."), Yaw, Pitch);
	}
}
