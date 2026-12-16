#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HotelSuite.generated.h"

class AHUD;
class UAudioComponent;
class UPointLightComponent;

// A private top floor. The lower hotel tile and the player's save position stay intact.
UCLASS(Transient, NotPlaceable)
class AHotelSuite : public AActor
{
    GENERATED_BODY()
public:
    AHotelSuite();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(EEndPlayReason::Type Reason) override;
    bool Draw(AHUD* HUD,float W,float H) const;
    bool IsInside() const { return Guest.IsValid(); }
    bool AtHotel(const APawn* Pawn) const;
private:
    void Build();
    void Enter(APawn* Pawn);
    void Leave();
    void StopMusic();
    enum class EEvening : uint8 { Free, Welcome, Toast, Invite, Dance, Question, Kiss, Quiet, Cutaway, Dawn, Coffee, Story, Farewell };
    void WelcomeIsla();
    void CloseEvening(bool bLeaving);
    void BeginEvening();
    struct FSuiteLine
    {
        const TCHAR* Recording=nullptr;
        const TCHAR* Caption=TEXT("");
        double Delay=.41;
    };
    FSuiteLine EveningLine() const;
    void MixPiano();
    bool bSpeechFinished=false;
    void SetBeat(EEvening Next);
    void UpdateEvening(float Dt);
    bool DrawEvening(AHUD* HUD,float W,float H) const;
    EEvening Beat=EEvening::Free;
    double BeatTime=0, SpeechEnd=0, TransitionTime=0;
    EEvening Pending=EEvening::Free;
    bool bWasHidden=false, bMorning=false, bFirstStory=false, bDinnerAnswer=false;
    UPROPERTY(Transient) TObjectPtr<class AWaterfrontIsla> Isla;
    UPROPERTY(Transient) TObjectPtr<class ACameraActor> EveningCamera;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> PrivateSky;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> ChandelierLight;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Sunrise;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> WindowLight;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> LampGlow;
    UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> CookedProps;   // only so the cooker takes them
    TWeakObjectPtr<APawn> Guest;
    FTransform Before;
    FRotator Facing;
    bool bBuilt=false, bPreview=false, bStarted=false, bTide=false, bMusic=true;
    double Since=0., HintUntil=0.;
    int32 TourIndex=-1;
    TWeakObjectPtr<class ACameraActor> PreviewCamera;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Sea;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Candles;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> Orrery;
    UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Embers;
};

