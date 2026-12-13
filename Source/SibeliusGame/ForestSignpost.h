// ForestSignpost.h - the wooden signpost in the house's yard, one arrow board per place to go.
//
// Walt, 2026-12-12: "add a sign next to the house that says 'Sibelius Theatre' with an arrow
// pointing to the theatre. When i make new buildings i will add signs pointing to them too so
// the player knows there are more sub-games to play."
//
// Nothing is placed in a map (the forest maps are gitignored kit work). UForestSignpostSubsystem
// spawns the post beside the doorstep (AForestHouseEntrance) when the forest starts, and adds an
// arm for each entry of the destination table in ForestSignpost.cpp as that building's streamed
// level arrives, aimed at a spot in front of its door. A new building is one more table line.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "ForestSignpost.generated.h"

class UMaterialInterface;

UCLASS()
class UForestSignpostSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

private:
	void OnLevelAdded(ULevel* Level, UWorld* World);
	void Refresh();

	TWeakObjectPtr<class AForestSignpost> Post;
	TSet<int32> ArmsAdded;
};

UCLASS(NotPlaceable, Transient)
class AForestSignpost : public AActor
{
	GENERATED_BODY()

public:
	AForestSignpost();

	/** One arrow board under the last, its point aimed (level) at Target. */
	void AddArm(const FText& Label, const FVector& Target);

private:
	UStaticMeshComponent* Part(UStaticMesh* Mesh, USceneComponent* Parent, const FVector& Location,
	                           const FRotator& Rotation, const FVector& Scale, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UStaticMesh> Cone;
	UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
	int32 Arms = 0;
};
