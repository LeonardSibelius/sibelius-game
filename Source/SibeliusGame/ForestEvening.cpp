#include "ForestEvening.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace ForestDusk
{
	// Sampled centreline of the existing poplar road. Yaw is the tangent toward the house.
	const FVector4 Path[] = {
		FVector4(-207,33339,-1340,-23.88),FVector4(1525,32349,-1406,-35.83),FVector4(3085,31096,-1485,-40.32),
		FVector4(4637,29834,-1432,-35.9),FVector4(6327,28767,-1300,-31.44),FVector4(7893,27538,-1164,-47.8),
		FVector4(9071,25921,-1118,-56.53),FVector4(10295,24342,-963,-43.62),FVector4(11934,23227,-1007,-22.08),
		FVector4(13887,22872,-1032,-1.05),FVector4(15880,22733,-1081,-13.39),FVector4(17722,21970,-1110,-31.05),
		FVector4(19051,20524,-1077,-66.03),FVector4(19554,18590,-1099,-80.79),FVector4(19816,16603,-1118,-82.74),
		FVector4(19802,15526,-1110,151),FVector4(18816,16085,-999,151)
	};

	UMaterialInterface* Look(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Maps/Eclipse/M_%s.M_%s"),Name,Name));
	}

	UInstancedStaticMeshComponent* Group(AActor* Owner, const TCHAR* Shape, UMaterialInterface* Finish, int32 Custom = 0)
	{
		auto* C = NewObject<UInstancedStaticMeshComponent>(Owner);
		C->SetupAttachment(Owner->GetRootComponent());
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Shape,Shape)));
		C->SetMaterial(0,Finish);
		C->NumCustomDataFloats = Custom;
		C->RegisterComponent();
		return C;
	}
}

AForestEvening::AForestEvening()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Dusk"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f / 30.f;
}

void AForestEvening::BeginPlay()
{
	Super::BeginPlay();
	LightValley();
	Lanterns();
	Fireflies();
}

void AForestEvening::LightValley()
{
	using namespace ForestDusk;
	auto* Sunset = Look(TEXT("ForestDusk"));
	if (!Sunset) return;
	auto* Sky = Group(this,TEXT("Sphere"),Sunset);
	Sky->AddInstance(FTransform(FRotator::ZeroRotator,FVector::ZeroVector,FVector(5200.)));
	const FLinearColor SunColour(1.f,.385f,.146f);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A->GetLevel()->GetOutermost()->GetName().EndsWith(TEXT("EB_LightingDaytime"))) continue;
		if (auto* Sun = A->FindComponentByClass<UDirectionalLightComponent>())
		{
			Sun->SetAtmosphereSunLight(false);
			Sun->SetWorldRotation(FRotator(-7.3,162,0));
			Sun->SetLightColor(SunColour);
			Sun->SetLightSourceAngle(2.2f);
			Sun->SetIntensity(10.f);
			Sun->SetVolumetricScatteringIntensity(1.3f);
			UE_LOG(LogTemp,Display,TEXT("Dusk: low sun"));
		}
		if (auto* Atmosphere = A->FindComponentByClass<USkyAtmosphereComponent>())
			Atmosphere->SetVisibility(false);
		if (auto* Bounce = A->FindComponentByClass<USkyLightComponent>())
		{
			Bounce->SetIntensity(2.05f);
			Bounce->SetLightColor(FLinearColor(.68f,.91f,1.f));
			Bounce->SetCaptureIsDirty();
		}
		if (auto* Mist = A->FindComponentByClass<UExponentialHeightFogComponent>())
		{
			Mist->SetWorldLocation(FVector(0,0,-1210));
			Mist->SetFogInscatteringColor(FLinearColor(.148f,.088f,.223f));
			Mist->SetFogDensity(.029f);
			Mist->SetFogHeightFalloff(.22f);
			Mist->SetSecondFogDensity(.047f);
			Mist->SetSecondFogHeightOffset(-50.f);
			Mist->SetSecondFogHeightFalloff(1.24f);
			Mist->SetStartDistance(330.f);
			Mist->SetFogCutoffDistance(140000.f);
			Mist->SetVolumetricFog(true);
			Mist->SetVolumetricFogDistance(8500.f);
			Mist->SetVolumetricFogScatteringDistribution(.48f);
			Mist->SetVolumetricFogExtinctionScale(.54f);
			UE_LOG(LogTemp,Display,TEXT("Dusk: valley mist"));
		}
	}
	// Cool overhead light keeps the undergrowth readable between amber lanterns.
	auto* Fill = NewObject<UDirectionalLightComponent>(this);
	Fill->SetupAttachment(RootComponent);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetAtmosphereSunLight(false);
	Fill->SetCastShadows(false);
	Fill->SetRelativeRotation(FRotator(-54,-48,0));
	Fill->SetIntensity(4.85f);
	Fill->SetLightColor(FLinearColor(.54f,.71f,1.f));
	Fill->SetVolumetricScatteringIntensity(.05f);
	Fill->RegisterComponent();

	auto* Grade = NewObject<UPostProcessComponent>(this);
	Grade->SetupAttachment(RootComponent);
	Grade->bUnbound = true;
	Grade->Priority = 65.f;
	FPostProcessSettings& S = Grade->Settings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
	S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 1.45f;
	S.AutoExposureBias = 0;
	S.bOverride_BloomIntensity = S.bOverride_BloomThreshold = true;
	S.BloomIntensity = .54f;
	S.BloomThreshold = .74f;
	S.bOverride_ColorGamma = true;
	S.ColorGamma = FVector4(1.,1.,1.,1.075);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = .22f;
	S.bOverride_LensFlareIntensity = true;
	S.LensFlareIntensity = .055f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = .11f;
	Grade->RegisterComponent();
}

void AForestEvening::Lanterns()
{
	using namespace ForestDusk;
	auto* Black = Group(this,TEXT("Cylinder"),Look(TEXT("Iron")));
	auto* Brass = Group(this,TEXT("Cylinder"),Look(TEXT("Gold")));
	auto* Core = Group(this,TEXT("Cylinder"),Look(TEXT("Bulb")));
	auto* Bead = Group(this,TEXT("Sphere"),Look(TEXT("Room")));
	auto Glow = [this](FVector At, float Power, float Radius)
	{
		auto* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocation(At);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(Power);
		Lamp->SetLightColor(FLinearColor(1.f,.377f,.086f));
		Lamp->SetSourceRadius(16.f);
		Lamp->SetCastShadows(false);
		Lamp->SetVolumetricScatteringIntensity(.24f);
		Lamp->SetAttenuationRadius(Radius);
		Lamp->RegisterComponent();
	};
	auto Post = [&](FVector Base, double H)
	{
		auto Part = [&](UInstancedStaticMeshComponent* G, double Height, double R, double Len)
		{
			G->AddInstance(FTransform(FRotator::ZeroRotator,Base+FVector(0,0,Height),FVector(R*.02,R*.02,Len*.01)));
		};
		Part(Black,(H-102)*.5,5,H+48);
		Part(Brass,H-29,7,10);
		Part(Black,H-21,17,6);
		Part(Core,H,10,36);
		Part(Brass,H+19,16,4);
		Part(Black,H+24,20,6);
		Part(Bead,H+31,5,11);
		for (int32 K=0; K<4; ++K)
		{
			const FVector Offset = FRotator(0,K*90.,0).Vector()*12.;
			Black->AddInstance(FTransform(FRotator::ZeroRotator,Base+FVector(0,0,H)+Offset,FVector(.024,.024,.38)));
		}
		Glow(Base+FVector(0,0,H),56.f,620.f);
	};
	for (int32 I=0; I<15; ++I)
	{
		const FVector4& P=Path[I];
		const FVector Right = FRotator(0,P.W+90,0).Vector();
		const FVector Along = FRotator(0,P.W,0).Vector();
		Post(FVector(P)+Right*(I%2 ? 206. : -206.)+Along*(I==0 ? 552. : 0.),139.);
	}
	// Lower lamps on the bends keep the dirt lane legible beyond the marquee.
	const FVector4 Bends[] = {
		FVector4(7155,28209,-1254,-37.44),FVector4(8511,26751,-1129,-54.77),
		FVector4(9637,25095,-1000,-53.65),FVector4(11058,23702,-974,-35.07),
		FVector4(12889,22941,-1029,-9.04),FVector4(14888,22852,-1052,-2.47),
		FVector4(16823,22406,-1091,-21.81),FVector4(18502,21350,-1095,-46.92),
		FVector4(19361,19571,-1100,-76.35),FVector4(19694,17599,-1102,-82.82)
	};
	for (int32 I=0; I<UE_ARRAY_COUNT(Bends); ++I)
	{
		const FVector4& B=Bends[I];
		Post(FVector(B)+FRotator(0,B.W+90,0).Vector()*(I%2 ? -184. : 184.),97.);
	}
	const FVector Porch(18642,16183,-998);
	const FVector Out = FRotator(0,-29.2,0).Vector();
	const FVector Side(-Out.Y,Out.X,0);
	for (int32 Sign : {-1,1})
	{
		Post(Porch+Out*618.+Side*(Sign*189.)-FVector(0,0,104),151.);
		Post(Porch+Out*1340.+Side*(Sign*227.)-FVector(0,0,128),142.);
	}
	Glow(Porch+Out*183.+FVector(0,0,188),117.f,620.f);
	Glow(FVector(18633,16667,-621),81.f,612.f);
	Glow(FVector(18567,15962,-575),96.f,626.f);
}

void AForestEvening::Fireflies()
{
	using namespace ForestDusk;
	auto* M = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Genesis/M_WrestleMote.M_WrestleMote"));
	if (!M) return;
	Swarm = Group(this,TEXT("Sphere"),M,3);
	FRandomStream R(1142);
	for (const FVector4& P : Path)
	{
		const FVector Along = FRotator(0,P.W,0).Vector();
		const FVector Side(-Along.Y,Along.X,0);
		for (int32 I=0; I<29; ++I)
		{
			FVector Base=FVector(P)+Along*R.FRandRange(-970,970)+Side*R.FRandRange(124,730)*(I%2 ? 1. : -1.);
			Base.Z+=R.FRandRange(57,234);
			Roots.Add(Base);
			Flight.Add(FTransform(FRotator::ZeroRotator,Base,FVector(.01)));
		}
	}
	Swarm->AddInstances(Flight,false,false);
	UE_LOG(LogTemp,Display,TEXT("Dusk: %d fireflies"),Roots.Num());
}

void AForestEvening::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Swarm || !PC) return;
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye,Look);
	const float T = GetWorld()->GetTimeSeconds();
	for (int32 I=0; I<Roots.Num(); ++I)
	{
		const float Range=FVector::Dist(Eye,Roots[I]);
		if (Range>5130.f)
		{
			Flight[I].SetScale3D(FVector::ZeroVector);
			continue;
		}
		const float A=I*2.39996f;
		const float Phase=T*(.39f+.029f*(I%13))+A;
		const float Pulse=.5f+.5f*FMath::Sin(A*3.7f+T*(1.16f+.094f*(I%17)));
		const float Fade=FMath::SmoothStep(100.f,340.f,Range)*(1.f-FMath::SmoothStep(2800.f,5000.f,Range));
		const float Strength=(.86f+86.f*Pulse*Pulse*Pulse)*Fade;
		const FVector Shift(72*FMath::Sin(Phase),56*FMath::Cos(Phase*.83f+A),31*FMath::Sin(Phase*1.31f));
		Flight[I].SetLocation(Roots[I]+Shift);
		Flight[I].SetScale3D(FVector((.022f+.005f*(I%6))*Fade));
		const float Data[3] = {Strength,Strength*(.56f+.098f*(I%5)),.064f*Strength};
		Swarm->SetCustomData(I,MakeArrayView(Data,3),false);
	}
	Swarm->BatchUpdateInstancesTransforms(0,Flight,true,true,true);
}
