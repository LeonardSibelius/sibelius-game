// LabShotsSubsystem.cpp - see header.

#include "LabShotsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"   // FScreenshotRequest

void ULabShotsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FParse::Value(FCommandLine::Get(), TEXT("LabShots="), Every);
	FParse::Value(FCommandLine::Get(), TEXT("LabShotsAfter="), After);
	FParse::Value(FCommandLine::Get(), TEXT("LabTurn="), Turn);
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
	if (PC->GetHUD())
	{
		PC->GetHUD()->bShowHUD = false;
	}
	if (Turn != 0.0f && Clock > After)
	{
		FRotator R = PC->GetControlRotation();
		R.Yaw += Turn * Dt;
		PC->SetControlRotation(R);
	}
	if (Clock >= NextShot)
	{
		NextShot = Clock + Every;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Lab_%05d.png"), Index++), /*bShowUI=*/false, /*bAddFilenameSuffix=*/false);
	}
	return true;
}
