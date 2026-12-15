// LabShotsSubsystem.h - the lab's eyes in ANY level (forest hub, 2026-12-10).
//
// The wrestling mat had its own picture-taking (-WrestleShots). The forest needs the same in a
// level that has no mat: with -LabShots=N on the command line this takes a picture every N
// seconds of game time (Lab_00000.png ...) once -LabShotsAfter=S seconds have passed, with the
// HUD hidden; -LabTurn=D turns the player's view D degrees a second, so a run looks all round.
// -LabAt=X,Y,Z -LabAim=Yaw,Pitch puts the player there (or a camera, where there is no player).
// -LabKeys=E@25,Home@70 presses those keys at those game times (seconds since the lab began).
// -LabMap=L_Grok -LabMapAfter=12 goes to that level then: a packaged game ignores a map named on its
// command line, and Grok is hours into the story (the Sky Suite, 2026-12-15).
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
	float AtAfter = 0.0f;   // -LabAtAfter=S: move there only after S seconds (see where the game put him first)
	bool bShowUI = false;   // -LabUI: the pictures include the HUD (prompts, toasts, menus)
	FString At, Aim;
	FString Map;             // -LabMap: the level to go to, once, at MapAfter seconds
	float MapAfter = 12.0f;
	TArray<TTuple<float, FKey, bool>> Keys;   // when, which, down (true) or up
};
