#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ForestEvening.generated.h"

class UInstancedStaticMeshComponent;

// A transient actor for the forest journey. No edits to EasyBiomes or to the house map.
UCLASS(Transient, NotBlueprintable)
class SIBELIUSGAME_API AForestEvening : public AActor
{
	GENERATED_BODY()
public:
	AForestEvening();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
private:
	void LightValley();
	void Lanterns();
	void Fireflies();
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Swarm;
	TArray<FVector> Roots;
	TArray<FTransform> Flight;
};
