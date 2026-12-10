// ForestHouseEntrance.h - the way into the Sibelius story from the forest (Walt, 2026-12-10: "a house
// in the forest that you can do 'E' when you approach it and you are taken to the Sibelius living
// room ... E will take you to Kaia's intro speech which then takes you to living room").
//
// An invisible box at the forest house's front door. [E]: the first time in a session, Kaia's
// intro (which opens the living room when it ends); after that, straight to the living room.
// The way back is the Home key, from anywhere (ASibeliusGameCharacter).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ForestHouseEntrance.generated.h"

class UBoxComponent;

UCLASS()
class SIBELIUSGAME_API AForestHouseEntrance : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AForestHouseEntrance();

	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	/** The forest every story returns to. */
	static const FName ForestLevel;

	/** Home arrives here: on the doorstep, facing the forest (ASibeliusGameGameMode::ChoosePlayerStart). */
	static const FName ArrivalTag;

private:
	UPROPERTY(VisibleAnywhere, Category = "Forest")
	TObjectPtr<UBoxComponent> Door;
};
