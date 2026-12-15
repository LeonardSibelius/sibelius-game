#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "LunaCafe.generated.h"

class ACameraActor;
class AWaterfrontIsla;
class AHUD;
class UPointLightComponent;
class UAudioComponent;

// First-person table above the marquee. The pawn stays safe outside, just as for the pier portrait.
UCLASS(NotPlaceable, Transient)
class ALunaCafe : public AActor, public IInteractable
{
    GENERATED_BODY()
public:
    ALunaCafe();
    void SetGuest(AWaterfrontIsla* Guest);
    virtual FText GetInteractionPrompt_Implementation() const override;
    virtual void Interact_Implementation(AActor* Interactor) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    static bool DrawDinner(AHUD* Hud, float W, float H);

private:
    enum class ECourse : uint8 { Menu, Main, Question, Answer, Toast, Reveal, Coffee };
    ECourse Course = ECourse::Menu;
    bool bFish = false, bHome = false, bWide = false;
    double Started = 0., Changed = 0., ViewChanged = 0.;
    // Every course queues exactly one performance, independent of the camera.
    bool bVoiceQueued = false;
    double VoiceStart = 0.;
    float VoiceDuration = 0.f;
    TWeakObjectPtr<AWaterfrontIsla> Isla;
    TWeakObjectPtr<APawn> Diner;
    TWeakObjectPtr<AActor> Previous;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Candle;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Room;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Fish;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Roast;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Cups;
    bool HasInvitation() const;
    void BuildRoom();
    void Leave();
    const TCHAR* DinnerRecording() const;
    void QueueLine(double Now);
    void UpdateLine(double Now);
    void Frame(float Dt);
    void DrawCard(AHUD* Hud, float W, float H) const;
};
