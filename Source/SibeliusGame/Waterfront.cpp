// Waterfront.cpp - see header.

#include "Waterfront.h"
#include "LunaCafe.h"
#include "WrestleAnimInstance.h"
#include "GroomComponent.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForestHouseEntrance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"
#include "DancerAgentComponent.h"
#include "ForestSignpost.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProgressionSubsystem.h"
#include "SibeliusHUD.h"
#include "TimerManager.h"
#include "TravelTransitionSubsystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogWaterfront, Log, All);

const FName SibeliusWaterfront::Level(TEXT("L_FirstLight"));
const FName SibeliusWaterfront::GoldenKeyGrant(TEXT("Waterfront.GoldenKey"));
const FName SibeliusWaterfront::ForestArrivalTag(TEXT("FromWaterfront"));

namespace WaterfrontDetail   // named, not anonymous: the unity-build rule (PinballTable.cpp)
{
	// Map notes from docs/WATERFRONT_HANDOFF.md, in cm. X runs along the quay (west is -X), Y points
	// inland. The player starts on the west pier at (-6450,-4470) facing yaw 35, out over the harbour.
	const FVector IslaSpot(-6250.f, -4000.f, 0.f);       // on the pier, 5 m off, in the first look
	const FVector StartSpot(-6450.f, -4470.f, 0.f);      // she faces where the player stands
	const FVector SignSpot(-7000.f, 300.f, 0.f);         // where the pier meets the promenade, west side
	const FVector GateSpot(-22250.f, 600.f, 0.f);        // the promenade's west end (it stops at -22900)
	constexpr float GateYaw = 0.f;                       // its face looks east, back along the promenade

	// The far end of the walk to the house: forest road BP_SubBiome_Road_Poplar_C_9, 860 m along its
	// spline (ground -1340), about 280 m of road before it passes the house door. Surveyed 2026-12-13.
	const FVector ForestRoadSpot(-207.f, 33339.f, -1220.f);
	constexpr float ForestRoadYaw = -30.f;

	const TCHAR* const IslaClass = TEXT("/Game/MetaHumans/MHC_IslaRowan/BP_MHC_IslaRowan.BP_MHC_IslaRowan_C");
	const TCHAR* const IdleAnim = TEXT("/Game/Characters/Retargeting/Anims/Idle/MM_Idle_MH.MM_Idle_MH");   // retarget_idle_mh.py

	// What she says. 0-2 are the first meeting, the words of the recording (Walt, 2026-12-15: "There
	// you are Walt ... this is my memoir after all"); 3 is the way to go, always written; 4 is what
	// she says once the key is his.
	const TCHAR* const Lines[] = {
		TEXT("There you are, Walt. I'm Isla. I've been waiting for you."),
		TEXT("This golden key is yours. It opens a room at the Sibelius Hotel, far from here, on a planet called Grok."),
		TEXT("Keep it with you, the whole way. And when you finally open that door, I'll be there."),
		TEXT("Come have dinner with me at Luna, under the clock tower. Or head west to the forest path. Follow it past Eclipse to the Sibelius house."),
		TEXT("Dinner at Luna? Follow the lights to the clock tower. The forest path to the house is west."),
	};
	constexpr int32 KeyLine = 1;

	// The recording, and the same words cut where she breathes: {second she starts it, words}. A new
	// take of another length stretches these to fit; retime them when the take changes.
	const TCHAR* const VoiceName = TEXT("dancer_pier_isla");
	struct FCue { float At; const TCHAR* Words; };
	const FCue Cues[] = {
		{ 0.0f,  TEXT("There you are, Walt. I'm Isla. I've been waiting for you.") },
		{ 5.4f,  TEXT("This golden key is yours...") },
		{ 7.7f,  TEXT("it opens a room at the Sibelius Hotel,") },
		{ 9.95f, TEXT("far from here, on a planet called Grok.") },
		{ 13.4f, TEXT("Keep it with you, the whole way.") },
		{ 16.4f, TEXT("And when you finally open that door...") },
		{ 20.2f, TEXT("I'll be there.") },
	};
	constexpr float CuesWrittenFor = 21.f;   // the take they were measured on (ffmpeg silencedetect, 2026-12-15)
	constexpr int32 KeyCue = 1;
	constexpr float Tail = 1.5f;             // hold her face a beat after the last word

	// Head and shoulders, her face above the captions. The office portrait is 48 cm at this lens;
	// that fills the screen with her and leaves the words nowhere to go but over her mouth.
	constexpr float CameraBack = 114.f;
	constexpr float CameraFOV = 38.f;
	constexpr float FaceLift = 2.5f;         // aim this far under her face, so it sits high in the frame
	constexpr float BlendIn = 0.7f, BlendOut = 0.6f;

	FString VoiceAsset()
	{
		FString Name = VoiceName;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("LabPierVoice="), Name);   // another clip, to test the shot
#endif
		return Name;
	}

	template <typename T> T* LoadVoice(const FString& Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Audio/Dancers/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	FVector FacePoint(const USkeletalMeshComponent* Face, const FVector& Fallback)
	{
		if (!Face || Face->GetBoneIndex(TEXT("FACIAL_L_Eye")) == INDEX_NONE || Face->GetBoneIndex(TEXT("FACIAL_R_Eye")) == INDEX_NONE) return Fallback;
		const FVector Eyes = (Face->GetBoneLocation(TEXT("FACIAL_L_Eye")) + Face->GetBoneLocation(TEXT("FACIAL_R_Eye"))) * 0.5;
		return Eyes - FVector(0.0, 0.0, 3.0);   // between her eyes and her mouth
	}

	float SecondsFor(const TCHAR* Line)
	{
		TArray<FString> Words;
		FString(Line).ParseIntoArrayWS(Words);
		return FMath::Clamp(2.5f + 0.33f * Words.Num(), 5.f, 9.f);
	}

	float GroundZ(const UWorld* World, const FVector& At, float Fallback)
	{
		FHitResult Hit;
		const FVector From(At.X, At.Y, At.Z + 2000.f), To(At.X, At.Y, At.Z - 2000.f);
		return World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic))
			? Hit.ImpactPoint.Z : Fallback;
	}

	bool HasKey(const UObject* Context)
	{
		const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(Context);
		return Progression && Progression->HasClaimedGrant(SibeliusWaterfront::GoldenKeyGrant);
	}
}

bool SibeliusWaterfront::IsWaterfront(const UWorld* World)
{
	return World && FName(*UWorld::RemovePIEPrefix(World->GetMapName())) == Level;
}

FTransform SibeliusWaterfront::ForestArrival()
{
	return FTransform(FRotator(0.f, WaterfrontDetail::ForestRoadYaw, 0.f), WaterfrontDetail::ForestRoadSpot);
}

// --- the subsystem: Isla, the sign and the gate, when the waterfront starts -------------------

bool UWaterfrontSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UWaterfrontSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_DedicatedServer || !SibeliusWaterfront::IsWaterfront(&World)) return;

	FActorSpawnParameters Spawn;
	Spawn.OverrideLevel = World.PersistentLevel;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	FVector Isla = WaterfrontDetail::IslaSpot;
	Isla.Z = WaterfrontDetail::GroundZ(&World, WaterfrontDetail::IslaSpot, 0.f);
	const float Facing = (WaterfrontDetail::StartSpot - WaterfrontDetail::IslaSpot).Rotation().Yaw;
	AWaterfrontIsla* Guest = World.SpawnActor<AWaterfrontIsla>(AWaterfrontIsla::StaticClass(), Isla, FRotator(0.f, Facing, 0.f), Spawn);
	// First floor of the Exchange, over the two doors at (76,916) in walk.py.
	if (ALunaCafe* Luna = World.SpawnActor<ALunaCafe>(ALunaCafe::StaticClass(), FVector(76,554,615), FRotator::ZeroRotator, Spawn))
	{
		Luna->SetGuest(Guest);
	}

	FVector Gate = WaterfrontDetail::GateSpot;
	Gate.Z = WaterfrontDetail::GroundZ(&World, WaterfrontDetail::GateSpot, 0.f);
	World.SpawnActor<AWaterfrontForestGate>(AWaterfrontForestGate::StaticClass(), Gate, FRotator(0.f, WaterfrontDetail::GateYaw, 0.f), Spawn);

	FVector Sign = WaterfrontDetail::SignSpot;
	Sign.Z = WaterfrontDetail::GroundZ(&World, WaterfrontDetail::SignSpot, 0.f);
	if (AForestSignpost* Post = World.SpawnActor<AForestSignpost>(AForestSignpost::StaticClass(), Sign, FRotator::ZeroRotator, Spawn))
	{
		Post->AddArm(NSLOCTEXT("Waterfront", "SignForest", "FOREST PATH"), Gate);
		Post->AddArm(NSLOCTEXT("Waterfront","SignEclipse","ECLIPSE"), Gate);
	}
	UE_LOG(LogWaterfront, Display, TEXT("Waterfront: Isla at %.0f,%.0f,%.0f facing %.0f; gate at %.0f,%.0f,%.0f; sign at %.0f,%.0f,%.0f"),
		Isla.X, Isla.Y, Isla.Z, Facing, Gate.X, Gate.Y, Gate.Z, Sign.X, Sign.Y, Sign.Z);
}

// --- Isla -------------------------------------------------------------------------------------

AWaterfrontIsla::AWaterfrontIsla()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // BeginSpeech turns it on, EndSpeech off
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Feet"));
	Presence = CreateDefaultSubobject<UBoxComponent>(TEXT("Presence"));
	Presence->SetupAttachment(RootComponent);
	Presence->SetRelativeLocation(FVector(0.f, 0.f, 92.f));
	Presence->SetBoxExtent(FVector(32.f, 32.f, 90.f));
	Presence->SetCollisionProfileName(TEXT("NoCollision"));
	Presence->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Presence->SetCollisionObjectType(ECC_WorldDynamic);
	Presence->SetCollisionResponseToAllChannels(ECR_Ignore);
	Presence->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // the [E] trace finds her
	Presence->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);         // and nobody walks through her
}

void AWaterfrontIsla::BeginPlay()
{
	Super::BeginPlay();
	UClass* Class = LoadClass<AActor>(nullptr, WaterfrontDetail::IslaClass, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Class)
	{
		UE_LOG(LogWaterfront, Warning, TEXT("Waterfront: no Isla (%s) - the conversation still works"), WaterfrontDetail::IslaClass);
		return;
	}
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Body = GetWorld()->SpawnActor<AActor>(Class, GetActorLocation(), GetActorRotation(), Spawn);
	if (!Body) return;

	// The sunset is behind Isla. Keep her face and the teal kit readable
	// from the starting mark, with the light falling off before the decking.
	USpotLightComponent* Key = NewObject<USpotLightComponent>(this, TEXT("PierPortrait"));
	Portrait = Key;
	Key->SetupAttachment(RootComponent);
	Key->SetMobility(EComponentMobility::Movable);
	const FVector From(163.f, -82.f, 196.f);
	Key->SetRelativeLocationAndRotation(From, (FVector(0.f, 0.f, 124.f) - From).Rotation());
	Key->SetIntensityUnits(ELightUnits::Candelas);
	Key->SetIntensity(69.f);
	Key->SetLightColor(FLinearColor(1.f, .88f, .76f));
	Key->SetSourceRadius(43.f);
	Key->SetAttenuationRadius(288.f);
	Key->SetInnerConeAngle(12.f);
	Key->SetOuterConeAngle(25.f);
	Key->SetCastShadows(false);
	Key->RegisterComponent();

	TArray<USkeletalMeshComponent*> Meshes;
	Body->GetComponents<USkeletalMeshComponent>(Meshes);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (!Mesh) continue;
		const FString Name = Mesh->GetName();
		if (!BodyMesh && Name.Contains(TEXT("Body"))) BodyMesh = Mesh;
		if (!Face && Name.Contains(TEXT("Face")) && !Name.Contains(TEXT("PostProcess"))) Face = Mesh;
	}
	if (!BodyMesh && Meshes.Num() > 0) BodyMesh = Meshes[0];

	// A MetaHuman looks along her mesh's +Y, and her blueprint may turn the mesh again: a quarter
	// turn less, less the mesh's own turn, faces her the way this actor faces (WrestlingMat.cpp).
	// The first try left her with her back to the player.
	const double MeshYaw = BodyMesh ? BodyMesh->GetRelativeRotation().Yaw : 0.0;
	Body->SetActorRotation(FRotator(0.0, GetActorRotation().Yaw - 90.0 - MeshYaw, 0.0));
	Body->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

	// Her blueprint's capsule is wider than Presence and caught the [E] ray first, so nothing
	// answered. The ray passes through her now and finds Presence.
	TArray<UPrimitiveComponent*> Parts;
	Body->GetComponents<UPrimitiveComponent>(Parts);
	for (UPrimitiveComponent* Part : Parts)
	{
		if (Part) Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}

	// Her blueprint names a dance to play, and the agent scan (UDancerAgentSubsystem) adopts anyone
	// whose mesh names one: she became a living-room agent, and [E] opened her chat instead of this
	// conversation. She names no dance here.
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (Mesh && UDancerAgentComponent::IsKnownDance(Cast<UAnimSequence>(Mesh->AnimationData.AnimToPlay)))
		{
			Mesh->AnimationData.AnimToPlay = nullptr;
		}
	}

	// Standing, breathing, glancing about: the mannequin idle, retargeted onto the agents.
	if (UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, WaterfrontDetail::IdleAnim, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		if (BodyMesh)
		{
			BodyMesh->PlayAnimation(Idle, /*bLooping=*/true);
			BodyMesh->AnimationData.AnimToPlay = Idle;
		}
	}
	else
	{
		UE_LOG(LogWaterfront, Warning, TEXT("Waterfront: no idle (%s) - run Tools/Scripts/retarget_idle_mh.py"), WaterfrontDetail::IdleAnim);
	}
}

void AWaterfrontIsla::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bSpeaking) EndSpeech();
	if (bAtDinner) EndDinnerSpeech();
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(LineTimer);
	if (Body) Body->Destroy();
	Super::EndPlay(Reason);
}

FText AWaterfrontIsla::GetInteractionPrompt_Implementation() const
{
	return (bSpeaking || bSuiteGuest) ? FText::GetEmpty()
	     : bTalking ? NSLOCTEXT("Waterfront", "IslaNext", "[E] Next")
	                : NSLOCTEXT("Waterfront", "IslaTalk", "[E] Talk to Isla");
}

void AWaterfrontIsla::Interact_Implementation(AActor* Interactor)
{
	if (bSuiteGuest) return;
	if (bSpeaking)
	{
		EndSpeech();   // [E] skips to the end of the recording; the key is still his
		SayNext();
		return;
	}
	if (!bTalking)
	{
		Queue.Reset();
		if (!bSpoken && BeginSpeech())
		{
			bTalking = true;
			Queue.Add(3);   // and then the way to go, written
			return;
		}
		if (WaterfrontDetail::HasKey(this)) Queue.Add(4);
		else Queue.Append({ 0, 1, 2, 3 });
		bTalking = true;
	}
	SayNext();   // while talking, [E] moves her on to the next line
}

void AWaterfrontIsla::SayNext()
{
	UWorld* World = GetWorld();
	if (!World) return;
	World->GetTimerManager().ClearTimer(LineTimer);
	if (Queue.Num() == 0)
	{
		bTalking = false;
		// The banner sat on top of her words when it came with the key line (the lab, 2026-12-13).
		if (bKeyBannerDue)
		{
			bKeyBannerDue = false;
			ASibeliusHUD::Speech(this, FString(), FString(), 0.f);   // her last words go first
			ASibeliusHUD::Toast(this, TEXT("You have the GOLDEN KEY"), 7.f, FLinearColor(1.0f, 0.78f, 0.25f));
		}
		return;
	}
	const int32 Line = Queue[0];
	Queue.RemoveAt(0);
	const float Seconds = WaterfrontDetail::SecondsFor(WaterfrontDetail::Lines[Line]);
	ASibeliusHUD::Speech(this, TEXT("ISLA"), WaterfrontDetail::Lines[Line], Seconds + 0.4f);

	if (Line == WaterfrontDetail::KeyLine) GiveKey();
	World->GetTimerManager().SetTimer(LineTimer, FTimerDelegate::CreateUObject(this, &AWaterfrontIsla::SayNext), Seconds, false);
}

void AWaterfrontIsla::GiveKey()
{
	UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (Progression && Progression->ClaimOneTimeGrant(SibeliusWaterfront::GoldenKeyGrant))
	{
		bKeyBannerDue = true;
		UE_LOG(LogWaterfront, Display, TEXT("Waterfront: Isla gave the golden key"));
	}
}

bool AWaterfrontIsla::JoinSuite()
{
	if (!IsValid(Body) || !IsValid(BodyMesh) || !IsValid(Face)) return false;
	bSuiteGuest = true;
	bAtDinner = true; // permits the shared voice + face playback, blocks the pier flow
	Presence->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
	Body->SetActorEnableCollision(false);
	if (Portrait)
	{
		Portrait->SetIntensity(15.f);
		Portrait->SetLightColor(FLinearColor(1.f,.82f,.68f));
	}
	BodyMesh->SetAnimInstanceClass(UWrestleAnimInstance::StaticClass());
	SuiteMark(GetActorLocation(),GetActorRotation().Yaw,false);
	return true;
}

void AWaterfrontIsla::SuiteMark(FVector Feet, double Yaw, bool bSeated)
{
	if (!bSuiteGuest || !IsValid(BodyMesh)) return;
	SetActorLocationAndRotation(Feet,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
	auto* Clip = LoadObject<UAnimSequence>(nullptr,bSeated ?
		TEXT("/Game/Characters/Retargeting/Anims/Idle/Luna_Seat.Luna_Seat") : WaterfrontDetail::IdleAnim);
	if (Clip)
	{
		BodyMesh->SetAnimation(Clip);
		BodyMesh->Play(true);
		BodyMesh->SetPlayRate(bSeated ? .92f : .78f);
		bSuiteSeated = bSeated;
	}
	if (IsValid(Body))
	{
		TArray<UGroomComponent*> Grooms;
		Body->GetComponents(Grooms);
		for (auto* Groom : Grooms) Groom->ResetSimulation();
	}
}

FVector AWaterfrontIsla::SuiteFace() const
{
	const FVector Estimate = GetActorLocation()+FVector(0,0,bSuiteSeated ? 119 : 158);
	const FVector Actual = WaterfrontDetail::FacePoint(Face,Estimate);
	return FVector::DistSquared(Actual,Estimate) < 32*32 ? Actual : Estimate;
}

void AWaterfrontIsla::SuitePose(const FVector& Eye, float Time, float Smile, float Hold, float Closed)
{
	auto* Anim = BodyMesh ? Cast<UWrestleAnimInstance>(BodyMesh->GetAnimInstance()) : nullptr;
	if (!Anim) return;
	DinnerLook(Eye,Time,Smile);
	// The seated glance at the menu is much too deep at arm's length.
	const float Drift=FMath::Sin(Time*1.35f);
	Anim->SetLook(Eye+GetActorRightVector()*(1.3f*Drift)+FVector(0,0,1.5),.98f);
	if (Closed>0.f)
	{
		Anim->SetLook(Eye,1.f);
		Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeBlinkL"),Closed);
		Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeBlinkR"),Closed);
		Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthPurseUL"),Closed*.27f);
		Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthPurseUR"),Closed*.27f);
	}
	else
	{
		Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthPurseUL"),0);
		Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthPurseUR"),0);
	}
	// Her hands travel toward the two shoulders on either side of the first-person lens.
	const FVector F=GetActorForwardVector(), R=GetActorRightVector(), Z=FVector::UpVector;
	for(int32 Side=0; Side<2; ++Side)
	{
		const double Out=Side ? 1. : -1.;
		const FVector Target=GetActorLocation()+F*43.+R*(Out*22.)+Z*(132.+2.*FMath::Sin(Time*1.9f));
		Anim->SetReach(Side,Target,Hold);
		Anim->SetHandAim(Side,F-Z*.24,-Out*R,Hold);
	}
}

bool AWaterfrontIsla::TakeSeat(const FTransform& Seat)
{
	if (bSpeaking || bAtDinner || !IsValid(BodyMesh) || !IsValid(Body)) return false;
	auto* Sitting = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Retargeting/Anims/Idle/Luna_Seat.Luna_Seat"));
	if (!Sitting || !BodyMesh->AnimationData.AnimToPlay) return false;
	GetWorldTimerManager().ClearTimer(LineTimer);
	Queue.Reset();
	bTalking = bKeyBannerDue = false;
	ASibeliusHUD::Speech(this, FString(), FString(), 0.f);
	PierTransform = GetActorTransform();
	bAtDinner = true;
	Presence->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Portrait) Portrait->SetVisibility(false);
	SetActorTransform(Seat, false, nullptr, ETeleportType::TeleportPhysics);
	// Use the project's single-node player for eye contact and expression curves.
	BodyMesh->SetAnimInstanceClass(UWrestleAnimInstance::StaticClass());
	BodyMesh->SetAnimation(Sitting);
	BodyMesh->Play(true);
	TArray<UGroomComponent*> Grooms;
	Body->GetComponents(Grooms);
	for (auto* Groom : Grooms) Groom->ResetSimulation();
	return true;
}

FVector AWaterfrontIsla::DinnerFace() const
{
	const FVector Fallback = GetActorLocation() + FVector(0,13,119);
	const FVector Actual = WaterfrontDetail::FacePoint(Face, Fallback);
	return FVector::DistSquared(Actual, Fallback) < 400. ? Actual : Fallback;
}

void AWaterfrontIsla::DinnerLook(const FVector& Eye, float Time, float Mood)
{
	auto* Anim = BodyMesh ? Cast<UWrestleAnimInstance>(BodyMesh->GetAnimInstance()) : nullptr;
	if (!Anim) return;
	const float Beat = FMath::Fmod(Time, 9.4f);
	const float Glance = FMath::SmoothStep(4.f, 4.55f, Beat) * (1.f - FMath::SmoothStep(4.9f, 5.6f, Beat));
	Anim->SetLook(Eye + FVector(-17*Glance, 0, 3-40*Glance), .95f);
	const float Blink = FMath::Max(0.f, 1.f - FMath::Min(FMath::Abs(Beat-2.15f), FMath::Abs(Beat-6.24f)) * 9.f);
	const float Smile = Mood + .05f * FMath::Sin(Time*1.86f);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeBlinkL"), Blink);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeBlinkR"), Blink);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthCornerPullL"), Smile);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_mouthCornerPullR"), Smile*.84f);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeCheekRaiseL"), Smile*.58f);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_eyeCheekRaiseR"), Smile*.54f);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_browRaiseOuterL"), Smile*.22f);
	Anim->SetFaceCurve(TEXT("CTRL_expressions_browRaiseOuterR"), Smile*.18f);
}

// The table already owns the view and input. Only borrow the face and voice from the pier.
float AWaterfrontIsla::SpeakAtDinner(const FString& Name)
{
	if (!bAtDinner || bSpeaking) return 0.f;
	auto* Clip = WaterfrontDetail::LoadVoice<USoundBase>(Name);
	if (!Clip || Clip->GetDuration() <= 0.f || Clip->GetDuration() > 90.f)
	{
		UE_LOG(LogWaterfront, Warning, TEXT("Luna: missing %s, using captions"), *Name);
		return 0.f;
	}
	if (IsValid(Face))
	{
		if (auto* Performance = WaterfrontDetail::LoadVoice<UAnimSequence>(Name + TEXT("_face")))
		{
			FaceModeBefore = static_cast<uint8>(Face->GetAnimationMode());
			Face->PlayAnimation(Performance, false);
			bDinnerFacePlaying = true;
		}
	}
	if (FApp::CanEverRenderAudio())
	{
		Voice = UGameplayStatics::CreateSound2D(this, Clip);
		if (Voice) Voice->Play();
	}
	UE_LOG(LogWaterfront, Display, TEXT("Luna: %s %.2fs, face=%d audio=%d"),
		*Name, Clip->GetDuration(), bDinnerFacePlaying, IsValid(Voice) && Voice->IsPlaying());
	return Clip->GetDuration();
}

void AWaterfrontIsla::EndDinnerSpeech()
{
	if (IsValid(Voice)) Voice->FadeOut(.12f, 0.f);
	Voice = nullptr;
	if (bDinnerFacePlaying && IsValid(Face))
		Face->SetAnimationMode(static_cast<EAnimationMode::Type>(FaceModeBefore));
	bDinnerFacePlaying = false;
}

void AWaterfrontIsla::ReturnToPier()
{
	if (!bAtDinner) return;
	EndDinnerSpeech();
	bAtDinner = false;
	SetActorTransform(PierTransform, false, nullptr, ETeleportType::TeleportPhysics);
	Presence->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (Portrait) Portrait->SetVisibility(true);
	if (IsValid(Body))
	{
		TArray<UGroomComponent*> Grooms;
		Body->GetComponents(Grooms);
		for (auto* Groom : Grooms) Groom->ResetSimulation();
	}
	if (IsValid(BodyMesh))
	{
		if (auto* Idle = LoadObject<UAnimSequence>(nullptr, WaterfrontDetail::IdleAnim))
			BodyMesh->PlayAnimation(Idle, true);
	}
}

// --- Isla speaks ------------------------------------------------------------------------------

bool AWaterfrontIsla::BeginSpeech()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const FString Name = WaterfrontDetail::VoiceAsset();
	USoundBase* Clip = WaterfrontDetail::LoadVoice<USoundBase>(Name);
	if (!PC || !Clip || !Body)
	{
		UE_LOG(LogWaterfront, Warning, TEXT("Waterfront: Isla has no recording (%s) - captions only"), *Name);
		return false;
	}
	SpeechSeconds = Clip->GetDuration();
	if (SpeechSeconds <= 0.f || SpeechSeconds > 90.f) return false;   // a looping wave reports an absurd length

	bSpeaking = bSpoken = true;
	SpeechStart = World->GetTimeSeconds();
	NextCue = 0;

	// She turns to whoever is talking to her; the portrait light is hers and turns with her.
	ListenerEye = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : GetActorLocation() + GetActorForwardVector() * 200.0;
	const FVector To = (ListenerEye - GetActorLocation()).GetSafeNormal2D();
	if (!To.IsNearlyZero()) SetActorRotation(FRotator(0.0, To.Rotation().Yaw, 0.0), ETeleportType::TeleportPhysics);

	if (Face)
	{
		Face->SetForcedLOD(1);   // LOD0: her face fills the screen
		FaceModeBefore = static_cast<uint8>(Face->GetAnimationMode());
		if (UAnimSequence* Performance = WaterfrontDetail::LoadVoice<UAnimSequence>(Name + TEXT("_face")))
		{
			Face->PlayAnimation(Performance, /*bLooping=*/false);
		}
		else
		{
			UE_LOG(LogWaterfront, Warning, TEXT("Waterfront: no face for %s - her mouth stays still"), *Name);
		}
	}

	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	Spawn.ObjectFlags |= RF_Transient;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpeechCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), ListenerEye, To.Rotation(), Spawn);
	if (SpeechCamera)
	{
		SpeechCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		SpeechCamera->GetCameraComponent()->SetFieldOfView(WaterfrontDetail::CameraFOV);
		FrameAt = FVector::ZeroVector;
		FrameHer(0.f);
		ViewBefore = PC->GetViewTarget();
		PC->SetViewTargetWithBlend(SpeechCamera, WaterfrontDetail::BlendIn, VTBlend_Cubic);
	}
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	if (APawn* Pawn = PC->GetPawn(); Pawn && !Pawn->IsHidden())
	{
		Pawn->SetActorHiddenInGame(true);   // the camera stands about where he does
		HiddenPlayer = Pawn;
	}
	if (ASibeliusHUD* Hud = Cast<ASibeliusHUD>(PC->GetHUD()))
	{
		Hud->HoldCinematic(SpeechSeconds + WaterfrontDetail::Tail + WaterfrontDetail::BlendOut);
	}
	if (!IsRunningCommandlet() && FApp::CanEverRenderAudio())
	{
		Voice = UGameplayStatics::CreateSound2D(World, Clip);   // 2D: the voice IS the scene
		if (Voice) Voice->Play();
	}
	SetActorTickEnabled(true);
	UE_LOG(LogWaterfront, Display, TEXT("Waterfront: Isla speaks (%s, %.2f s)"), *Name, SpeechSeconds);
	return true;
}

void AWaterfrontIsla::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSpeaking) return;
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds() - SpeechStart);
	const float Stretch = SpeechSeconds / WaterfrontDetail::CuesWrittenFor;
	if (NextCue < UE_ARRAY_COUNT(WaterfrontDetail::Cues) && Now >= WaterfrontDetail::Cues[NextCue].At * Stretch)
	{
		const float Until = NextCue + 1 < UE_ARRAY_COUNT(WaterfrontDetail::Cues)
			? WaterfrontDetail::Cues[NextCue + 1].At * Stretch : SpeechSeconds + WaterfrontDetail::Tail;
		// Past the next cue by a little: a caption fades in its last half second, and they should not
		// dim between every two.
		ASibeliusHUD::Speech(this, TEXT("ISLA"), WaterfrontDetail::Cues[NextCue].Words, Until - Now + 0.5f, /*bOverCinematic=*/true);
		if (NextCue == WaterfrontDetail::KeyCue) GiveKey();
		++NextCue;
	}
	FrameHer(DeltaSeconds);
	if (Now >= SpeechSeconds + WaterfrontDetail::Tail)
	{
		EndSpeech();
		SayNext();
	}
}

void AWaterfrontIsla::FrameHer(float DeltaSeconds)
{
	if (!SpeechCamera) return;
	const FVector At = WaterfrontDetail::FacePoint(Face, GetActorLocation() + FVector(0.0, 0.0, 158.0));
	FrameAt = FrameAt.IsZero() ? At : FMath::VInterpTo(FrameAt, At, DeltaSeconds, 2.5f);   // she sways; the camera barely does
	FVector Out = (ListenerEye - FrameAt).GetSafeNormal2D();
	if (Out.IsNearlyZero()) Out = GetActorForwardVector();

	// Her idle turns her head a little, and the solved eyes look straight out of it, so she talked
	// past him. She comes round, slowly, until her face is on the camera (her feet are out of frame).
	if (Face && DeltaSeconds > 0.f && Face->GetBoneIndex(TEXT("FACIAL_C_NoseTip")) != INDEX_NONE)
	{
		const FVector Nose = (Face->GetBoneLocation(TEXT("FACIAL_C_NoseTip")) - At).GetSafeNormal2D();
		if (!Nose.IsNearlyZero())
		{
			const double Off = FMath::FindDeltaAngleDegrees(Nose.Rotation().Yaw, Out.Rotation().Yaw);
			if (FMath::Abs(Off) < 60.0)
			{
				AddActorWorldRotation(FRotator(0.0, Off * (1.0 - FMath::Exp(-2.0 * DeltaSeconds)), 0.0), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}

	const FVector Aim = FrameAt - FVector(0.0, 0.0, WaterfrontDetail::FaceLift);
	const FVector From = Aim + Out * WaterfrontDetail::CameraBack + FVector(0.0, 0.0, 3.0);
	SpeechCamera->SetActorLocationAndRotation(From, (Aim - From).Rotation());
}

void AWaterfrontIsla::EndSpeech()
{
	if (!bSpeaking) return;
	bSpeaking = false;
	SetActorTickEnabled(false);
	GiveKey();   // skipped before she said it, the key is still his
	if (IsValid(Voice)) Voice->FadeOut(0.15f, 0.f);
	Voice = nullptr;
	if (Face)
	{
		Face->SetAnimationMode(static_cast<EAnimationMode::Type>(FaceModeBefore));   // her own face back
		Face->SetForcedLOD(0);
	}
	if (AActor* Player = HiddenPlayer.Get()) Player->SetActorHiddenInGame(false);
	HiddenPlayer = nullptr;
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		AActor* Back = ViewBefore.IsValid() ? ViewBefore.Get() : PC->GetPawn();
		if (Back) PC->SetViewTargetWithBlend(Back, WaterfrontDetail::BlendOut, VTBlend_Cubic);
		if (ASibeliusHUD* Hud = Cast<ASibeliusHUD>(PC->GetHUD()))
		{
			Hud->ReleaseCinematic();
			Hud->HoldCinematic(WaterfrontDetail::BlendOut);   // nothing pops back over her face
		}
	}
	if (SpeechCamera) SpeechCamera->SetLifeSpan(WaterfrontDetail::BlendOut + 0.5f);
	SpeechCamera = nullptr;
}

// --- the forest gate --------------------------------------------------------------------------

namespace WaterfrontGateDetail   // named: the Shipping unity build met WrestleEclipse's Glow and Brass
{
	const FLinearColor Timber(0.045f, 0.026f, 0.014f);
	const FLinearColor Board(0.10f, 0.045f, 0.018f);
	const FLinearColor Brass(0.55f, 0.38f, 0.12f);
	const FLinearColor Glow(1.0f, 0.72f, 0.35f);
	const FColor Cream(250, 236, 200);
	constexpr float Half = 290.f;       // posts this far either side of the middle
	constexpr float PostTall = 460.f;
	constexpr float BeamZ = 430.f;

	// The waterfront's own street trees: Downtown West ships with the game already. The forest's whole
	// poplars do not (it builds its trees from parts), and five of them added 250 MB to the package
	// for one grove (the 2.14.0 cook, 2026-12-13).
	const TCHAR* const Poplars[] = {
		TEXT("/Game/Downtown_West/Assets/foliage/tree_narrowleaf/SM_tree_narrowleaf_a.SM_tree_narrowleaf_a"),
		TEXT("/Game/Downtown_West/Assets/foliage/tree_pine_a/SM_tree_pine_a.SM_tree_pine_a"),
		TEXT("/Game/Downtown_West/Assets/foliage/tree_narrowleaf/SM_tree_narrowleaf_c.SM_tree_narrowleaf_c"),
		TEXT("/Game/Downtown_West/Assets/foliage/bush/SM_bush_a.SM_bush_a"),
		TEXT("/Game/Downtown_West/Assets/foliage/bush/SM_bush_b.SM_bush_b"),
	};
	// Behind the gate (local -X is west, away from the promenade): a few trees so it reads as the
	// edge of a wood. {back, across, which, scale, turn}
	const float Grove[][5] = {
		{ 230.f, -470.f, 0, 1.0f,  20.f },
		{ 300.f,  430.f, 1, 1.0f, 140.f },
		{ 520.f,  -60.f, 2, 1.1f, 260.f },
		{ 160.f, -760.f, 3, 1.0f,  60.f },
		{ 170.f,  720.f, 4, 1.0f, 200.f },
	};
}

AWaterfrontForestGate::AWaterfrontForestGate()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Ground"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapePaint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeMesh.Object;
	Cylinder = CylinderMesh.Object;
	Sphere = SphereMesh.Object;
	Paint = ShapePaint.Object;

	// [E] anywhere in the opening, from either side. Nothing walks into it.
	Way = CreateDefaultSubobject<UBoxComponent>(TEXT("Way"));
	Way->SetupAttachment(RootComponent);
	Way->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Way->SetBoxExtent(FVector(40.f, WaterfrontGateDetail::Half - 20.f, 200.f));
	Way->SetCollisionProfileName(TEXT("NoCollision"));
	Way->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Way->SetCollisionResponseToAllChannels(ECR_Ignore);
	Way->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

UStaticMeshComponent* AWaterfrontForestGate::Part(UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation,
                                                  const FVector& Scale, const FLinearColor& Color, bool bSolid)
{
	auto* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Location);
	C->SetRelativeRotation(Rotation);
	C->SetRelativeScale3D(Scale);
	C->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (Paint && Mesh != nullptr && Color.A > 0.f)
	{
		if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this))
		{
			M->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, M);
		}
	}
	C->RegisterComponent();
	AddInstanceComponent(C);
	return C;
}

UTextRenderComponent* AWaterfrontForestGate::Words(const FString& Text, const FVector& Location, float Yaw, float Size, const FColor& Color)
{
	auto* T = NewObject<UTextRenderComponent>(this);
	T->SetupAttachment(RootComponent);
	T->SetText(FText::FromString(Text));
	T->SetWorldSize(Size);
	T->SetTextRenderColor(Color);
	T->SetHorizontalAlignment(EHTA_Center);
	T->SetVerticalAlignment(EVRTA_TextCenter);
	T->SetRelativeLocation(Location);
	T->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	T->SetCastShadow(false);
	T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	T->RegisterComponent();
	AddInstanceComponent(T);
	return T;
}

void AWaterfrontForestGate::BeginPlay()
{
	Super::BeginPlay();
	if (!Cube || !Cylinder || !Sphere) return;

	// Two timber posts with brass caps and lamps, a beam across, and a board hung from it that says
	// where the path goes, on both faces. Local +X faces back along the promenade (east).
	for (const float Side : { -1.f, 1.f })
	{
		const float Y = Side * WaterfrontGateDetail::Half;
		Part(Cylinder, FVector(0.f, Y, WaterfrontGateDetail::PostTall * .5f), FRotator::ZeroRotator, FVector(.30f, .30f, WaterfrontGateDetail::PostTall / 100.f), WaterfrontGateDetail::Timber, true);
		Part(Cylinder, FVector(0.f, Y, WaterfrontGateDetail::PostTall + 6.f), FRotator::ZeroRotator, FVector(.36f, .36f, .12f), WaterfrontGateDetail::Brass);
		Part(Sphere, FVector(0.f, Y, WaterfrontGateDetail::PostTall + 34.f), FRotator::ZeroRotator, FVector(.34f), WaterfrontGateDetail::Glow);
		auto* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocation(FVector(30.f, Y, WaterfrontGateDetail::PostTall + 34.f));
		Lamp->SetIntensity(2600.f);
		Lamp->SetAttenuationRadius(900.f);
		Lamp->SetLightColor(FLinearColor(1.0f, 0.70f, 0.40f));
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		AddInstanceComponent(Lamp);
	}
	Part(Cube, FVector(0.f, 0.f, WaterfrontGateDetail::BeamZ), FRotator::ZeroRotator, FVector(.34f, (WaterfrontGateDetail::Half * 2.f + 70.f) / 100.f, .30f), WaterfrontGateDetail::Timber);
	Part(Cube, FVector(0.f, 0.f, WaterfrontGateDetail::BeamZ - 86.f), FRotator::ZeroRotator, FVector(.08f, 4.30f, 1.20f), WaterfrontGateDetail::Board);
	for (const float Face : { 1.f, -1.f })
	{
		const float X = Face * 5.f;
		const float Yaw = Face > 0.f ? 0.f : 180.f;
		Words(TEXT("FOREST PATH"), FVector(X, 0.f, WaterfrontGateDetail::BeamZ - 70.f), Yaw, 46.f, WaterfrontGateDetail::Cream);
		Words(TEXT("TO THE SIBELIUS HOUSE"), FVector(X, 0.f, WaterfrontGateDetail::BeamZ - 118.f), Yaw, 22.f, WaterfrontGateDetail::Cream);
	}
	auto* SignLight = NewObject<UPointLightComponent>(this);
	SignLight->SetupAttachment(RootComponent);
	SignLight->SetRelativeLocation(FVector(140.f, 0.f, WaterfrontGateDetail::BeamZ - 40.f));
	SignLight->SetIntensity(1800.f);
	SignLight->SetAttenuationRadius(500.f);
	SignLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.52f));
	SignLight->SetCastShadows(false);
	SignLight->RegisterComponent();
	AddInstanceComponent(SignLight);

	// The edge of a wood behind it, from the forest the path leads to.
	for (const auto& T : WaterfrontGateDetail::Grove)
	{
		if (UStaticMesh* Tree = LoadObject<UStaticMesh>(nullptr, WaterfrontGateDetail::Poplars[(int32)T[2]], nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Part(Tree, FVector(-T[0], T[1], 0.f), FRotator(0.f, T[4], 0.f), FVector(T[3]), FLinearColor(0.f, 0.f, 0.f, 0.f), true);
		}
	}
}

FText AWaterfrontForestGate::GetInteractionPrompt_Implementation() const
{
	return NSLOCTEXT("Waterfront", "GateGo", "[E] Forest path to Eclipse and the Sibelius house");
}

void AWaterfrontForestGate::Interact_Implementation(AActor* Interactor)
{
	if (bLeaving) return;
	bLeaving = true;
	UE_LOG(LogWaterfront, Display, TEXT("Waterfront: the forest gate - off to the far end of the road"));
	UTravelTransitionSubsystem::Travel(this, AForestHouseEntrance::ForestLevel, SibeliusWaterfront::ForestArrivalTag);
}
