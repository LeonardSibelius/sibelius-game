#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "Subsystems/WorldSubsystem.h"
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
    virtual void Interact_Implementation(AActor* Interactor) override;
    virtual FText GetInteractionPrompt_Implementation() const override;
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
private:
    void Stage(UWorld& World);
    void Grove(UWorld& World);
    void SetDance(int32 Desired);
    void PlayBeat(APlayerController* PC);
    void Music(float Volume);
    bool bInside=false, bOutside=false, bStarted=false, bPanel=true;
    TWeakObjectPtr<UAudioComponent> Audio;
    TArray<TWeakObjectPtr<USkeletalMeshComponent>> CastMeshes;
    TArray<TWeakObjectPtr<AActor>> Beams;
    TArray<FVector> Heads;
    int32 CurrentDance=0, Dances=0;
    FString Title, Feedback;
    float Clock=0, FeedbackUntil=0, FirstBeat=0;
    int32 Next=-1, Chain=0, Points=0, Best=0;
};
