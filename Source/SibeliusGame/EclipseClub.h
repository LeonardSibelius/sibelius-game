#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "Subsystems/WorldSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EclipseClub.generated.h"

class UAudioComponent;
class AHUD;
class USkeletalMeshComponent;

namespace Eclipse
{
    bool InClub(const UWorld* World);
    extern const FName ReturnTag;
    FTransform ReturnSpot();
}

UCLASS()
class SIBELIUSGAME_API AEclipseDoor : public AActor, public IInteractable
{
    GENERATED_BODY()
public:
    AEclipseDoor();
    bool bBooth=false;
    virtual void Interact_Implementation(AActor* Interactor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;
};

// Keep one live mix across the short trip between the forest and the club.
struct FEclipseMix;
UCLASS()
class SIBELIUSGAME_API UEclipseRadio : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    TSharedPtr<FEclipseMix,ESPMode::ThreadSafe> Mix;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Player;
    void Stop();
    virtual void Deinitialize() override;
};

UCLASS()
class SIBELIUSGAME_API UEclipseClubSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return bInside || bOutside; }
    virtual TStatId GetStatId() const override;
    void DrawClub(AHUD* HUD, float Width, float Height) const;
    void ToggleBooth();
    bool BoothOpen() const { return bMenu; }
private:
    void Stage(UWorld& World);
    void Grove(UWorld& World);
    void SetDance(int32 Desired);
    void PlayBeat(APlayerController* PC);
    void Music(float Volume);
    bool bInside=false, bOutside=false, bStarted=false, bPanel=true;
    UPROPERTY(Transient) TObjectPtr<UEclipseRadio> Radio;
    UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> Lights;
    bool bMenu=false;
    int32 Selection=0, LastLive=-1, LastBlend=-1, BarIndex=-1;
    float LastDistanceGain=-1.f;
    void SyncDancers(bool Reset);
    void DeckInput(APlayerController* PC);
    TArray<TWeakObjectPtr<USkeletalMeshComponent>> CastMeshes;
    TArray<TWeakObjectPtr<AActor>> Beams;
    TArray<FVector> Heads;
    int32 CurrentDance=0, Dances=0;
    FString Title, Feedback;
    float Clock=0, FeedbackUntil=0, FirstBeat=0;
    int32 Next=-1, Chain=0, Points=0, Best=0;
};
