// LabShotsSubsystem.cpp - see header.

#include "LabShotsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"   // FScreenshotRequest
#include "Camera/CameraActor.h"

void ULabShotsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FParse::Value(FCommandLine::Get(), TEXT("LabShots="), Every);
	FParse::Value(FCommandLine::Get(), TEXT("LabShotsAfter="), After);
	FParse::Value(FCommandLine::Get(), TEXT("LabTurn="), Turn);
	FParse::Value(FCommandLine::Get(), TEXT("LabAt="), At);
	FParse::Value(FCommandLine::Get(), TEXT("LabAim="), Aim);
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
	if (!bCamPlaced && !At.IsEmpty())
	{
		bCamPlaced = true;
		TArray<FString> P, R;
		At.ParseIntoArray(P, TEXT(","));
		Aim.ParseIntoArray(R, TEXT(","));
		if (P.Num() == 3)
		{
			const FVector Loc(FCString::Atod(*P[0]), FCString::Atod(*P[1]), FCString::Atod(*P[2]));
			const FRotator Rot(R.Num() > 1 ? FCString::Atod(*R[1]) : 0.0, R.Num() > 0 ? FCString::Atod(*R[0]) : 0.0, 0.0);
			if (ACameraActor* Cam = World->SpawnActor<ACameraActor>(Loc, Rot))
			{
				PC->SetViewTargetWithBlend(Cam, 0.0f);
			}
		}
	}
	if (PC->GetHUD())
	{
		PC->GetHUD()->bShowHUD = false;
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
	if (Clock >= NextShot)
	{
		NextShot = Clock + Every;
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Lab_%05d.png"), Index++), /*bShowUI=*/false, /*bAddFilenameSuffix=*/false);
	}
	return true;
}
