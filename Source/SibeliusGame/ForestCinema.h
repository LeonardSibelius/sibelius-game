#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Styling/SlateBrush.h"
#include "ForestCinema.generated.h"

class UMediaPlayer;
class UMediaTexture;
class UMediaSoundComponent;
class UWidgetComponent;

// The theatre streams independently of the forest, including after BeginPlay.
UCLASS()
class UForestCinemaSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
protected:
	virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
	void OnLevelAdded(ULevel* Level, UWorld* World);
	TWeakObjectPtr<class AForestCinema> Cinema;
};

UCLASS(NotPlaceable, Transient)
class AForestCinema : public AActor
{
	GENERATED_BODY()
public:
	AForestCinema();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UWidgetComponent* MakeDisplay(FVector Offset, float Width);
	void ShowBill();
	void ProjectorTimeout();
	void ToggleFilm();
	void ToggleFullscreen();
	UFUNCTION() void StopFilm();
	UFUNCTION() void OpenFailed(FString Url);
	UFUNCTION() void Opened(FString Url);

	UPROPERTY() TObjectPtr<UMediaSoundComponent> Sound;
	UPROPERTY() TObjectPtr<UMediaPlayer> Player;
	UPROPERTY() TObjectPtr<UMediaTexture> Film;
	UPROPERTY() TObjectPtr<UWidgetComponent> Screen;
	UPROPERTY() FSlateBrush Still;
	UPROPERTY() FSlateBrush Projection;
	TWeakObjectPtr<APlayerController> Viewer;
	TWeakObjectPtr<AActor> PreviousView;
	TArray<TPair<TWeakObjectPtr<class UUserWidget>, ESlateVisibility>> TuckedNotes;   // memo cards hidden for the film
	FTimerHandle Deadline;
	bool bShowing = false;
	bool bFullscreen = false;
	bool bBound = false;
	bool bInRoom = false;
	bool bLoggedFrame = false;
};
