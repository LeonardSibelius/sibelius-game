// ForestSignpost.cpp - see header.

#include "ForestSignpost.h"

#include "Components/TextRenderComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForestHouseEntrance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogForestSignpost, Log, All);

namespace
{
	// Where the arrows point. One line per building: the words on the board, the streamed level
	// it lives in, and a spot in front of its door in that level's own coordinates (the arrow
	// aims at where it lands in the forest, so moving the building moves the arrow).
	struct FSignDestination
	{
		const TCHAR* Label;
		const TCHAR* LevelPath;
		FVector Door;
	};
	const FSignDestination Destinations[] = {
		// build_forest_theatre.py's OUTSIDE: under the marquee, on the street side.
		{ TEXT("SIBELIUS THEATRE"), TEXT("/Maps/Forest/L_ForestTheatre"), FVector(-128.f, -1300.f, 0.f) },
	};

	// The post stands in the yard this far out from the doorstep, and this far to the left of
	// the way out (the side the theatre is on, and in view as you arrive facing the house).
	constexpr float PostOut = 600.f;
	constexpr float PostLeft = 300.f;

	// Painted park-sign wood, cream lettering. Sizes in cm.
	const FLinearColor PostWood(0.045f, 0.026f, 0.014f);
	const FLinearColor BoardWood(0.10f, 0.045f, 0.018f);
	const FColor Lettering(250, 236, 200);
	constexpr float PostHeight = 320.f;
	constexpr float FirstArm = 268.f;   // the top board's middle, above head height
	constexpr float ArmStep = 58.f;     // each further board hangs this much lower
	constexpr float BoardHeight = 44.f;
	constexpr float BoardThick = 6.f;
	constexpr float LetterSize = 26.f;
	constexpr float PostGap = 9.f;      // board starts at the post's skin
}

// --- the subsystem: puts the post up and adds an arm per building as it streams in ----------

bool UForestSignpostSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UForestSignpostSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_DedicatedServer || !AForestHouseEntrance::IsForest(&World)) return;
	FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UForestSignpostSubsystem::OnLevelAdded);
	Refresh();
}

void UForestSignpostSubsystem::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.RemoveAll(this);
	Super::Deinitialize();
}

void UForestSignpostSubsystem::OnLevelAdded(ULevel* Level, UWorld* World)
{
	if (World && World == GetWorld()) Refresh();
}

void UForestSignpostSubsystem::Refresh()
{
	UWorld* World = GetWorld();
	if (!World) return;

	if (!Post.IsValid())
	{
		TActorIterator<AForestHouseEntrance> It(World);
		if (!It) return;   // the doorstep has not streamed in yet
		const FVector Step = It->GetActorLocation();
		const float Yaw = It->GetActorRotation().Yaw;   // the way out of the house (Home faces you)
		FVector Spot = Step + FRotator(0.f, Yaw, 0.f).Vector() * PostOut + FRotator(0.f, Yaw - 90.f, 0.f).Vector() * PostLeft;

		// Stand it on the ground (world-static only: the landscape and the yard, not people).
		FHitResult Hit;
		const FVector From(Spot.X, Spot.Y, Step.Z + 400.f), To(Spot.X, Spot.Y, Step.Z - 3000.f);
		Spot.Z = World->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic))
			? Hit.ImpactPoint.Z : Step.Z - 190.f;

		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = World->PersistentLevel;
		Spawn.ObjectFlags |= RF_Transient;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Post = World->SpawnActor<AForestSignpost>(AForestSignpost::StaticClass(), Spot, FRotator(0.f, Yaw, 0.f), Spawn);
		if (!Post.IsValid()) return;
		UE_LOG(LogForestSignpost, Display, TEXT("Signpost at %.0f,%.0f,%.0f (doorstep %.0f,%.0f,%.0f, ground %s)"),
			Spot.X, Spot.Y, Spot.Z, Step.X, Step.Y, Step.Z, Hit.bBlockingHit ? TEXT("found") : TEXT("guessed"));
	}

	for (int32 i = 0; i < UE_ARRAY_COUNT(Destinations); ++i)
	{
		if (ArmsAdded.Contains(i)) continue;
		for (ULevelStreaming* Streaming : World->GetStreamingLevels())
		{
			ULevel* Loaded = Streaming ? Streaming->GetLoadedLevel() : nullptr;
			if (!Loaded || !UWorld::RemovePIEPrefix(Loaded->GetOutermost()->GetName()).EndsWith(Destinations[i].LevelPath)) continue;
			const FVector Target = Streaming->LevelTransform.TransformPosition(Destinations[i].Door);
			Post->AddArm(FText::FromString(Destinations[i].Label), Target);
			ArmsAdded.Add(i);
			UE_LOG(LogForestSignpost, Display, TEXT("Arm '%s' points at %.0f,%.0f (%.0f m away)"), Destinations[i].Label,
				Target.X, Target.Y, FVector::Dist2D(Target, Post->GetActorLocation()) / 100.f);
			break;
		}
	}
}

// --- the signpost itself ---------------------------------------------------------------------

AForestSignpost::AForestSignpost()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Ground"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapePaint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeMesh.Object;
	Cylinder = CylinderMesh.Object;
	Cone = ConeMesh.Object;
	Paint = ShapePaint.Object;
}

UStaticMeshComponent* AForestSignpost::Part(UStaticMesh* Mesh, USceneComponent* Parent, const FVector& Location,
                                            const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color)
{
	auto* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(Parent);
	C->SetRelativeLocation(Location);
	C->SetRelativeRotation(Rotation);
	C->SetRelativeScale3D(Scale);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Paint, this))
	{
		M->SetVectorParameterValue(TEXT("Color"), Color);
		C->SetMaterial(0, M);
	}
	C->RegisterComponent();
	AddInstanceComponent(C);
	return C;
}

void AForestSignpost::AddArm(const FText& Label, const FVector& Target)
{
	if (!Cube || !Cylinder || !Cone || !Paint) return;

	if (Arms == 0)   // the post, sunk a little into the ground, with a pointed cap; you bump into it
	{
		const float Sunk = 40.f;
		UStaticMeshComponent* Pole = Part(Cylinder, RootComponent, FVector(0.f, 0.f, (PostHeight - Sunk) * .5f),
			FRotator::ZeroRotator, FVector(.16f, .16f, (PostHeight + Sunk) / 100.f), PostWood);
		Pole->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Part(Cone, RootComponent, FVector(0.f, 0.f, PostHeight + 9.f), FRotator::ZeroRotator, FVector(.22f, .22f, .18f), PostWood);
	}

	// The arm turns about the post to face its building, level.
	auto* Arm = NewObject<USceneComponent>(this);
	Arm->SetupAttachment(RootComponent);
	const FVector Way = (Target - GetActorLocation()).GetSafeNormal2D();
	Arm->SetRelativeLocation(FVector(0.f, 0.f, FirstArm - ArmStep * Arms));
	Arm->RegisterComponent();
	AddInstanceComponent(Arm);
	Arm->SetWorldRotation(FRotator(0.f, Way.Rotation().Yaw, 0.f));

	// Lettering on both faces, each reading the right way round for whoever stands on that side.
	auto Letters = [&](float Side)
	{
		auto* T = NewObject<UTextRenderComponent>(this);
		T->SetupAttachment(Arm);
		T->SetText(Label);
		T->SetWorldSize(LetterSize);
		T->SetTextRenderColor(Lettering);
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetRelativeRotation(FRotator(0.f, Side * 90.f, 0.f));
		T->SetCastShadow(false);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		T->RegisterComponent();
		AddInstanceComponent(T);
		return T;
	};
	UTextRenderComponent* Front = Letters(-1.f);
	UTextRenderComponent* Back = Letters(1.f);

	// The board is as long as its words need; the point is a square turned on its corner.
	const float Words = Front->GetTextLocalSize().Y;
	const float Length = FMath::Max(Words + 46.f, 120.f);
	const float Middle = PostGap + Length * .5f;
	Part(Cube, Arm, FVector(Middle, 0.f, 0.f), FRotator::ZeroRotator,
		FVector(Length / 100.f, BoardThick / 100.f, BoardHeight / 100.f), BoardWood);
	const float Side = BoardHeight / UE_SQRT_2;
	Part(Cube, Arm, FVector(PostGap + Length, 0.f, 0.f), FRotator(45.f, 0.f, 0.f),
		FVector(Side / 100.f, BoardThick / 100.f, Side / 100.f), BoardWood);
	// Letters sit just proud of each face, nudged toward the post so the point stays clear.
	Front->SetRelativeLocation(FVector(Middle, -BoardThick * .5f - .6f, 0.f));
	Back->SetRelativeLocation(FVector(Middle, BoardThick * .5f + .6f, 0.f));

	++Arms;
}
