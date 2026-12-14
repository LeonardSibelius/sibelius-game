#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "Subsystems/WorldSubsystem.h"
#include "CrownArena.generated.h"

class ACameraActor;
class AHUD;
class AWrestlingMat;
class USoundWave;
class UAudioComponent;

namespace Crown
{
	bool Inside(const UWorld* World);
	extern const FName Arrival;
	FTransform Outside();
	FString ForestHint(const FVector& Player);
}

UCLASS(Transient, NotBlueprintable)
class SIBELIUSGAME_API ACrownVenue : public AActor, public IInteractable
{
	GENERATED_BODY()
public:
	ACrownVenue();
	virtual void BeginPlay() override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;
private:
	void BuildEntrance();
	void BuildStadium();
	void ClearSite();
};

UCLASS()
class SIBELIUSGAME_API UCrownArenaSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsTickable() const override { return bArena && !bLeaving; }
	virtual TStatId GetStatId() const override;
	void Leave();
	void Draw(AHUD* HUD,float Width,float Height) const;
private:
	void CameraMove(float Dt);
	void Ringside(APlayerController* PC);
	void Choose(int32 Direction);
	void Sound(USoundWave* S,float Gain);
	UPROPERTY(Transient) TObjectPtr<ACameraActor> Rig;
	UPROPERTY(Transient) TObjectPtr<AWrestlingMat> Ring;
	UPROPERTY(Transient) TObjectPtr<USoundWave> Bell;
	UPROPERTY(Transient) TObjectPtr<USoundWave> Ovation;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	bool bArena=false, bLeaving=false, bStarted=false, bInBout=false, bPanel=true, bWide=false, bMoveMenu=false;
	int32 Cursor=0;
	float Age=0, Wide=0, LastImpact=0, LastCheer=-10, LastGlory=0;
	int32 Featured=0, Mine=0, Theirs=0;
	TSet<int32> Defeated;
	float CelebrateUntil=0;
	FVector Focus=FVector(0,0,100);
};


