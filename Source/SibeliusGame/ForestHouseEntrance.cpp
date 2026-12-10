// ForestHouseEntrance.cpp - see header.

#include "ForestHouseEntrance.h"

#include "Components/BoxComponent.h"
#include "TravelTransitionSubsystem.h"

const FName AForestHouseEntrance::ForestLevel(TEXT("L_Forest"));
const FName AForestHouseEntrance::ArrivalTag(TEXT("FromForestHouse"));

namespace ForestHouseDetail
{
	// Once a session: Kaia's speech is a welcome, not a toll at the door.
	bool bIntroPlayed = false;
}

AForestHouseEntrance::AForestHouseEntrance()
{
	PrimaryActorTick.bCanEverTick = false;
	Door = CreateDefaultSubobject<UBoxComponent>(TEXT("Door"));
	Door->SetBoxExtent(FVector(120.0, 90.0, 130.0));
	Door->SetCollisionProfileName(TEXT("NoCollision"));
	Door->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Door->SetCollisionResponseToAllChannels(ECR_Ignore);
	Door->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // the [E] trace finds it; nothing walks into it
	RootComponent = Door;
}

FText AForestHouseEntrance::GetInteractionPrompt_Implementation() const
{
	return NSLOCTEXT("Forest", "HouseEnter", "[E] Go inside");
}

void AForestHouseEntrance::Interact_Implementation(AActor* Interactor)
{
	if (!ForestHouseDetail::bIntroPlayed)
	{
		ForestHouseDetail::bIntroPlayed = true;
		UTravelTransitionSubsystem::Travel(this, TEXT("L_Cine_KaiaIntro"));   // ends by opening the living room
		return;
	}
	UTravelTransitionSubsystem::Travel(this, TEXT("L_Office_v02"));
}
