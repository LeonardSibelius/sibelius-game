// ForestHouseEntrance.cpp - see header.

#include "ForestHouseEntrance.h"

#include "Components/BoxComponent.h"
#include "TravelTransitionSubsystem.h"
#include "SibeliusHUD.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

const FName AForestHouseEntrance::ForestLevel(TEXT("L_Forest"));
const FName AForestHouseEntrance::ArrivalTag(TEXT("FromForestHouse"));

namespace ForestHouseDetail
{
	// Once a session: Kaia's speech is a welcome, not a toll at the door.
	bool bIntroPlayed = false;
	bool bToldHouse = false;     // "a house in these woods" - the boot hint
	bool bToldHome = false;      // "[Home] - back to the forest" - after the first way in

	void ToastSoon(APawn* Player, float Delay, const FText& Text, float Seconds)
	{
		if (UWorld* World = Player->GetWorld())
		{
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Player, [Player, Text, Seconds]()
			{
				ASibeliusHUD::Toast(Player, Text.ToString(), Seconds);
			}), Delay, false);
		}
	}
}

bool AForestHouseEntrance::IsForest(const UWorld* World)
{
	return World && FName(*UWorld::RemovePIEPrefix(World->GetMapName())) == ForestLevel;
}

void AForestHouseEntrance::PlayerArrived(APawn* Player)
{
	using namespace ForestHouseDetail;
	const UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)   // (not IsPlayerControlled: at BeginPlay the controller may not have possessed it yet)
	{
		return;
	}
	const bool bInForest = IsForest(World);
	const bool bCinematic = World->GetMapName().Contains(TEXT("Cine_"));   // Kaia's intro: its world ends before a hint shows
	if (bInForest && !bIntroPlayed && !bToldHouse)
	{
		bToldHouse = true;
		ToastSoon(Player, 4.0f, NSLOCTEXT("Forest", "HintHouse", "A house stands in these woods. Walk to its front door and press [E]."), 10.0f);
	}
	else if (!bInForest && !bCinematic && bIntroPlayed && !bToldHome)
	{
		bToldHome = true;
		ToastSoon(Player, 12.0f, NSLOCTEXT("Forest", "HintHome", "[Home] takes you back to the forest, from anywhere."), 10.0f);
	}
}

AForestHouseEntrance::AForestHouseEntrance()
{
	PrimaryActorTick.bCanEverTick = false;
	Arrival = CreateDefaultSubobject<USceneComponent>(TEXT("Arrival"));
	RootComponent = Arrival;
	Door = CreateDefaultSubobject<UBoxComponent>(TEXT("Door"));
	Door->SetupAttachment(Arrival);
	Door->SetRelativeLocation(FVector(-170.0, 0.0, 30.0));   // from 20 cm inside the door to 80 cm out
	Door->SetBoxExtent(FVector(50.0, 90.0, 130.0));
	Door->SetCollisionProfileName(TEXT("NoCollision"));
	Door->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Door->SetCollisionResponseToAllChannels(ECR_Ignore);
	Door->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // the [E] trace finds it; nothing walks into it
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
