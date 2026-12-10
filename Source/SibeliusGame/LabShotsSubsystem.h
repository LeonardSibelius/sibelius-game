// LabShotsSubsystem.h - the lab's eyes in ANY level (forest hub, 2026-12-10).
//
// The wrestling mat had its own picture-taking (-WrestleShots). The forest needs the same in a
// level that has no mat: with -LabShots=N on the command line this takes a picture every N
// seconds of game time (Lab_00000.png ...) once -LabShotsAfter=S seconds have passed, with the
// HUD hidden; -LabTurn=D turns the player's view D degrees a second, so a run looks all round.
// -LabAt=X,Y,Z -LabAim=Yaw,Pitch puts a camera there instead (levels with no start point).
// Without the switch it does nothing.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "LabShotsSubsystem.generated.h"

UCLASS()
class SIBELIUSGAME_API ULabShotsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	bool Tick(float Dt);

	FTSTicker::FDelegateHandle TickHandle;
	float Every = 0.0f;
	float After = 8.0f;
	float Turn = 0.0f;
	float Clock = 0.0f;
	float NextShot = 0.0f;
	int32 Index = 0;
	bool bCamPlaced = false;
	FString At, Aim;
};
