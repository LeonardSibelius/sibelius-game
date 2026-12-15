// LabShotsSubsystem.cpp - see header.

#include "LabShotsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Kismet/GameplayStatics.h"   // OpenLevel (-LabMap)
#include "UnrealClient.h"   // FScreenshotRequest
#include "Camera/CameraActor.h"
#include "GameFramework/Pawn.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformTime.h"

void ULabShotsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FParse::Value(FCommandLine::Get(), TEXT("LabShots="), Every);
	FParse::Value(FCommandLine::Get(), TEXT("LabShotsAfter="), After);
	FParse::Value(FCommandLine::Get(), TEXT("LabAtAfter="), AtAfter);
	FParse::Value(FCommandLine::Get(), TEXT("LabMap="), Map);
	FParse::Value(FCommandLine::Get(), TEXT("LabMapAfter="), MapAfter);
	bShowUI = FParse::Param(FCommandLine::Get(), TEXT("LabUI"));
	FParse::Value(FCommandLine::Get(), TEXT("LabTurn="), Turn);
	FParse::Value(FCommandLine::Get(), TEXT("LabAt="), At, false);   // false: keep the commas
	FParse::Value(FCommandLine::Get(), TEXT("LabAim="), Aim, false);
	FString KeyList;
	if (FParse::Value(FCommandLine::Get(), TEXT("LabKeys="), KeyList, false))
	{
		TArray<FString> Items;
		KeyList.ParseIntoArray(Items, TEXT(","));
		for (const FString& Item : Items)
		{
			FString Name, When;
			if (Item.Split(TEXT("@"), &Name, &When))
			{
				// Down, then up a fifth of a second later: Enhanced Input reads the key once a frame, and
				// a press and release in the same frame never "started" anything. "W@27+8" holds it 8 s
				// (walking somewhere: the way into the forest theatre).
				FString Start = When, Hold;
				float HoldFor = 0.2f;
				if (When.Split(TEXT("+"), &Start, &Hold))
				{
					HoldFor = FMath::Max(0.2f, FCString::Atof(*Hold));
				}
				Keys.Add(MakeTuple(FCString::Atof(*Start), FKey(*Name), true));
				Keys.Add(MakeTuple(FCString::Atof(*Start) + HoldFor, FKey(*Name), false));
			}
		}
	}
	if (Every > 0.0f)
	{
		NextShot = After;
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULabShotsSubsystem::Tick));
	}
}

void ULabShotsSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	}
	Super::Deinitialize();
}

bool ULabShotsSubsystem::Tick(float Dt)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return true;
	}
	Clock += Dt;
	if (!Map.IsEmpty() && Clock >= MapAfter)
	{
		const FName Level(*Map);
		Map.Reset();   // once
		UGameplayStatics::OpenLevel(World, Level);
		return true;
	}
#if !UE_BUILD_SHIPPING
	// -LabShots=1 -ForestTour records the walk in one forest load.
	static const bool bForestTour = FParse::Param(FCommandLine::Get(), TEXT("ForestTour"));
	if (bForestTour && PC->GetPawn() && World->GetMapName().EndsWith(TEXT("L_Forest")))
	{
		struct FView { double X,Y,Z,Yaw,Pitch; };
		static const FView Views[] = {
			{-207,33339,-1220,-30,4}, {3050,31119,-1365,-53,4},
			{5160,29716,-1220,-123.43,12}, {10600,24040,-885,-34,3},
			{20387,15206,-1027,151,8}, {19120,15920,-961,151,2}
		};
		for (int32 I=0; I<UE_ARRAY_COUNT(Views); ++I)
		{
			const float Start = .22f + 3.f*I;
			if (Clock < Start || Clock-Dt >= Start) continue;
			const auto& V = Views[I];
			PC->GetPawn()->SetActorLocationAndRotation(FVector(V.X,V.Y,V.Z), FRotator(0,V.Yaw,0), false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator(V.Pitch,V.Yaw,0));
		}
	}
#endif
	if (!bCamPlaced && !At.IsEmpty() && Clock >= AtAfter && (PC->GetPawn() || Clock > AtAfter + 5.0f))
	{
		bCamPlaced = true;
		TArray<FString> P, R;
		At.ParseIntoArray(P, TEXT(","));
		Aim.ParseIntoArray(R, TEXT(","));
		if (P.Num() == 3)
		{
			const FVector Loc(FCString::Atod(*P[0]), FCString::Atod(*P[1]), FCString::Atod(*P[2]));
			const FRotator Rot(R.Num() > 1 ? FCString::Atod(*R[1]) : 0.0, R.Num() > 0 ? FCString::Atod(*R[0]) : 0.0, 0.0);
			if (APawn* Pawn = PC->GetPawn())
			{
				// Straight there: TeleportTo refuses a spot it judges blocked (by a porch step) and left
				// the player on the road.
				Pawn->SetActorLocationAndRotation(Loc, FRotator(0.0, Rot.Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
				PC->SetControlRotation(Rot);
			}
			else if (ACameraActor* Cam = World->SpawnActor<ACameraActor>(Loc, Rot))
			{
				PC->SetViewTargetWithBlend(Cam, 0.0f);
			}
		}
	}
	if (PC->GetHUD())
	{
		PC->GetHUD()->bShowHUD = bShowUI;   // -LabUI keeps the HUD (prompts, toasts) in the pictures
	}
	if (Turn != 0.0f && Clock > After)
	{
		if (AActor* View = PC->GetViewTarget(); View && View->IsA<ACameraActor>())
		{
			View->AddActorWorldRotation(FRotator(0.0, Turn * Dt, 0.0));
		}
		else
		{
			FRotator R = PC->GetControlRotation();
			R.Yaw += Turn * Dt;
			PC->SetControlRotation(R);
		}
	}
	for (int32 K = Keys.Num() - 1; K >= 0; --K)
	{
		if (Clock >= Keys[K].Get<0>())
		{
			const bool bDown = Keys[K].Get<2>();
			PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Keys[K].Get<1>(), bDown ? IE_Pressed : IE_Released, bDown ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
			UE_LOG(LogTemp, Display, TEXT("[Lab] %s %s at %.1f s in %s"), bDown ? TEXT("pressed") : TEXT("released"), *Keys[K].Get<1>().ToString(), Clock, *World->GetMapName());
			Keys.RemoveAt(K);
		}
	}
	if (Clock >= NextShot)
	{
		NextShot = Clock + Every;
		if (bShowUI)
		{
			const AHUD* Hud = PC->GetHUD();
			UE_LOG(LogTemp, Display, TEXT("[Lab] shot %d in %s: HUD %s, shown %d, pawn %s"), Index, *World->GetMapName(),
				*GetNameSafe(Hud ? Hud->GetClass() : nullptr), Hud ? (int32)Hud->bShowHUD : -1, *GetNameSafe(PC->GetPawn()));
		}
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Lab_%05d.png"), Index++), /*bShowUI=*/bShowUI, /*bAddFilenameSuffix=*/false);
	}
	return true;
}
