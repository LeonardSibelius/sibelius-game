#include "HotelSuite.h"
#include "Waterfront.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"

namespace SkySuite
{
    const FVector Window(252,-122,2), Table(773,142,1), Floor(43,0,2), Sofa(-34,531,2);
    double Ease(double T) { return FMath::SmoothStep(0.,1.,T); }
}

void AHotelSuite::WelcomeIsla()
{
#if !UE_BUILD_SHIPPING
    if (bPreview && (FParse::Param(FCommandLine::Get(),TEXT("SuiteFilm")) ||
                     FParse::Param(FCommandLine::Get(),TEXT("SuiteTour")))) return;
    if (bPreview) bDinnerAnswer=true;
#endif
    FActorSpawnParameters Spawn;
    Spawn.Owner=this;
    Spawn.ObjectFlags|=RF_Transient;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Isla=GetWorld()->SpawnActor<AWaterfrontIsla>(AWaterfrontIsla::StaticClass(),
        GetActorLocation()+SkySuite::Window,FRotator(0,164,0),Spawn);
    if (Isla && !Isla->JoinSuite())
    {
        Isla->Destroy();
        Isla=nullptr;
    }
    UE_LOG(LogTemp,Display,TEXT("Evening: Isla ready=%d"),IsValid(Isla));
}

void AHotelSuite::BeginEvening()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    APawn* P=Guest.Get();
    if (!PC || !P || !P->InputEnabled() || PC->GetViewTarget()!=P || !IsValid(Isla) || EveningCamera) return;
    EveningCamera=GetWorld()->SpawnActor<ACameraActor>();
    if (!EveningCamera) return;
    EveningCamera->GetCameraComponent()->bConstrainAspectRatio=false;
    auto& Grade=EveningCamera->GetCameraComponent()->PostProcessSettings;
    Grade.bOverride_AutoExposureBias=true;
    Grade.AutoExposureBias=-.65f;
    Grade.bOverride_MotionBlurAmount=true;
    Grade.MotionBlurAmount=.16f;
    Grade.bOverride_DepthOfFieldFstop=true;
    Grade.DepthOfFieldFstop=2.8f;
    Grade.bOverride_DepthOfFieldFocalDistance=true;
    bWasHidden=P->IsHidden();
    if (auto* Move=P->GetMovementComponent()) Move->StopMovementImmediately();
    P->DisableInput(PC);
    P->SetActorHiddenInGame(true);
    Isla->SetActorEnableCollision(false);
    PC->SetViewTarget(EveningCamera);
    SetBeat(bMorning ? EEvening::Coffee : EEvening::Welcome);
}

void AHotelSuite::CloseEvening(bool bLeaving)
{
    if (IsValid(Isla))
    {
        Isla->EndDinnerSpeech();
        if (bLeaving) { Isla->Destroy(); Isla=nullptr; }
        else
        {
            Isla->SuiteMark(GetActorLocation()+(bMorning?SkySuite::Sofa:SkySuite::Window),bMorning?-90:164,bMorning);
            Isla->SetActorEnableCollision(!bMorning);
        }
    }
    if (EveningCamera)
    {
        auto* PC=GetWorld()->GetFirstPlayerController();
        if (auto* P=Guest.Get())
        {
            P->SetActorHiddenInGame(bWasHidden);
            if (PC && PC->GetPawn()==P)
            {
                P->EnableInput(PC);
                if (PC->GetViewTarget()==EveningCamera) PC->SetViewTarget(P);
                if (!bLeaving && PC->PlayerCameraManager)
                    PC->PlayerCameraManager->StartCameraFade(1,0,.7f,FLinearColor::Black);
            }
        }
        if (IsValid(EveningCamera)) EveningCamera->Destroy();
        EveningCamera=nullptr;
        UE_LOG(LogTemp,Display,TEXT("Evening: control restored"));
    }
    Beat=Pending=EEvening::Free;
    SpeechEnd=TransitionTime=0;
    HintUntil=GetWorld()->GetTimeSeconds()+6;
    if (bLeaving)
    {
        bMorning=false;
        if (PrivateSky) PrivateSky->SetScalarParameterValue(TEXT("Morning"),0.f);
        if (Sunrise) Sunrise->SetIntensity(0);
    }
    else MixPiano();
    if (ChandelierLight) ChandelierLight->SetIntensity(179);
    if (WindowLight) WindowLight->SetIntensity(bMorning?0:23);
    if (LampGlow) LampGlow->SetVisibility(!bMorning);
    if (IsValid(Sea)) Sea->AdjustVolume(.6f,.38f);
}

AHotelSuite::FSuiteLine AHotelSuite::EveningLine() const
{
    // Keep each response, subtitle and performance together, including the Luna choices.
    switch (Beat)
    {
    case EEvening::Welcome:
        if (!bDinnerAnswer) return {TEXT("dancer_hotel_isla_key"),
            TEXT("You kept the key. I was hoping you'd use it."),.65};
        if (bTide) return {TEXT("dancer_hotel_isla_tide"),
            TEXT("Listen. I brought the whole harbor with me."),.65};
        return {TEXT("dancer_hotel_isla_lamp"),
            TEXT("I left a lamp on for you. I kept looking down the road."),.65};
    case EEvening::Toast:
        return {TEXT("dancer_luna_isla_toast"),
            TEXT("To the little things we can take with us. And to the ones we come back for."),.78};
    case EEvening::Invite:
        return {TEXT("dancer_hotel_isla_dance"),
            TEXT("That's the song from Luna. I wanted to ask you then... would you dance with me?")};
    case EEvening::Question:
        return {TEXT("dancer_hotel_isla_kiss"),TEXT("I'd like to kiss you. May I?")};
    case EEvening::Quiet:
        return {TEXT("dancer_hotel_isla_stars"),TEXT("We can stay out here until the sun comes up."),2.};
    case EEvening::Coffee:
        return {TEXT("dancer_hotel_isla_coffee"),
            TEXT("Everyone here knows Leonard Sibelius. What do you miss about being Walt?"),1.65};
    case EEvening::Story:
        if (bFirstStory) return {TEXT("dancer_hotel_isla_make"),
            TEXT("Then let's make something today. You can show me how you start.")};
        return {TEXT("dancer_hotel_isla_pier"),
            TEXT("I knew your name before you got there. I practiced saying hello all morning.")};
    case EEvening::Farewell:
        return {TEXT("dancer_hotel_isla_goodnight"),TEXT("Good night. I'm glad you came all this way.")};
    default: return {};
    }
}

void AHotelSuite::MixPiano()
{
    if (!IsValid(Music)) return;
    float Level=.30f;
    if (Beat==EEvening::Free) Level=.34f;
    else if (Beat==EEvening::Dance) Level=.55f;
    else if (Beat==EEvening::Cutaway) Level=.08f;
    else if (EveningLine().Recording && !bSpeechFinished) Level=.105f;
    Music->AdjustVolume(.6f,bMusic ? Level : .001f);
}

void AHotelSuite::SetBeat(EEvening Next)
{
    using namespace SkySuite;
    const auto Old=Beat;
    const bool bTransition=TransitionTime>0;
    Beat=Next;
    BeatTime=GetWorld()->GetTimeSeconds();
    Pending=EEvening::Free;
    TransitionTime=SpeechEnd=0;
    bSpeechFinished=false;
    Isla->EndDinnerSpeech();
    const FVector O=GetActorLocation();
    if (ChandelierLight)
        ChandelierLight->SetIntensity(Next==EEvening::Dance || Next==EEvening::Question || Next==EEvening::Kiss ? 32 : 117);
    const bool Cut=Next!=EEvening::Invite && (Next!=EEvening::Question || bTransition) && Next!=EEvening::Kiss &&
        Next!=EEvening::Story && Next!=EEvening::Farewell;
    switch (Next)
    {
        case EEvening::Welcome: Isla->SuiteMark(O+Window,164,false); break;
        case EEvening::Toast: Isla->SuiteMark(O+Table,-159,false); break;
        case EEvening::Dance: Isla->SuiteMark(O+Floor,160,false); break;
        case EEvening::Quiet: Isla->SuiteMark(O+FVector(849,-95,1),21,false); break;
        case EEvening::Cutaway:
            if (IsValid(Sea)) Sea->AdjustVolume(2.5f,.86f);
            break;
        case EEvening::Dawn:
            bMorning=true;
            Isla->SuiteMark(O+Sofa,-90,true);
            if (IsValid(Sea)) Sea->AdjustVolume(3.f,.29f);
            break;
        case EEvening::Coffee: Isla->SuiteMark(O+Sofa,-90,true); break;
        default: break;
    }
    MixPiano();
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (Cut && PC && PC->PlayerCameraManager)
    {
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        PC->PlayerCameraManager->StartCameraFade(1,0,Next==EEvening::Dawn?1.7f:.66f,FLinearColor::Black);
    }
    UE_LOG(LogTemp,Display,TEXT("Evening: beat %d from %d"),int32(Next),int32(Old));
}

void AHotelSuite::UpdateEvening(float Dt)
{
    using namespace SkySuite;
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (!PC || !IsValid(Isla))
    {
        if (EveningCamera) CloseEvening(false);
        return;
    }
    const double Now=GetWorld()->GetTimeSeconds();
    const FVector O=GetActorLocation();
    const bool Next=PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Enter);
    const bool One=PC->WasInputKeyJustPressed(EKeys::One), Two=PC->WasInputKeyJustPressed(EKeys::Two);
    if (Beat==EEvening::Free)
    {
        if (Next && !PC->bShowMouseCursor) BeginEvening();
        if (!EveningCamera)
        {
            const FVector Eye=PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Guest->GetPawnViewLocation();
            Isla->SuitePose(Eye,Now-Since,.32f,0,0);
            return;
        }
    }
    if (PC->WasInputKeyJustPressed(EKeys::BackSpace) || !IsValid(EveningCamera) ||
        PC->GetViewTarget()!=EveningCamera)
    {
        CloseEvening(false);
        return;
    }

    auto Dissolve=[&](EEvening To,float Seconds=.44f)
    {
        Isla->EndDinnerSpeech();
        Pending=To;
        TransitionTime=Now+Seconds;
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0,1,Seconds,FLinearColor::Black,false,true);
    };
    const double Age=Now-BeatTime;
    // SpeechEnd stays set after the face is released so waiting for a reply never replays a line.
    if (TransitionTime==0)
    {
        const FSuiteLine Cue=EveningLine();
        if (Cue.Recording && SpeechEnd==0 && Age>=Cue.Delay)
        {
            const float Duration=Isla->SpeakAtDinner(Cue.Recording);
            const float CaptionTime=Beat==EEvening::Toast ? 5.28f : 3.6f;
            SpeechEnd=Now+(Duration>0.f ? Duration : CaptionTime);
        }
        if (SpeechEnd>0 && Now>=SpeechEnd && !bSpeechFinished)
        {
            Isla->EndDinnerSpeech();
            bSpeechFinished=true;
            MixPiano();
        }
    }
    if (TransitionTime>0)
    {
        if (Now>=TransitionTime) SetBeat(Pending);
    }
    else if (Age>.48 && !PC->bShowMouseCursor)
    {
        switch (Beat)
        {
        case EEvening::Welcome:
            if (One || Next) Dissolve(EEvening::Toast);
            else if (Two) SetBeat(EEvening::Farewell);
            break;
        case EEvening::Toast:
            if (Next || (SpeechEnd>0 && Now>SpeechEnd+.38)) SetBeat(EEvening::Invite);
            break;
        case EEvening::Invite:
            if (One) Dissolve(EEvening::Dance);
            else if (Two) Dissolve(EEvening::Quiet);
            break;
        case EEvening::Dance:
            if (Age>13.44) SetBeat(EEvening::Question);
            else if (Next) Dissolve(EEvening::Question);
            break;
        case EEvening::Question:
            if (One) SetBeat(EEvening::Kiss);
            else if (Two) Dissolve(EEvening::Quiet);
            break;
        case EEvening::Kiss:
            if (Age>2.42) Dissolve(EEvening::Cutaway,.70f);
            break;
        case EEvening::Quiet:
            if (Next) Dissolve(EEvening::Dawn,1.05f);
            break;
        case EEvening::Cutaway:
            if (Age>4.15) Dissolve(EEvening::Dawn,1.f);
            break;
        case EEvening::Dawn:
            if (Age>4.7 || Next) Dissolve(EEvening::Coffee);
            break;
        case EEvening::Coffee:
            if (Age>1.65 && (One || Two)) { bFirstStory=One; SetBeat(EEvening::Story); }
            break;
        case EEvening::Story:
            if (Next) { CloseEvening(false); return; }
            break;
        case EEvening::Farewell:
            if ((SpeechEnd>0 && Now>SpeechEnd+.5) || Next) { Leave(); return; }
            break;
        default: break;
        }
    }

    const double T=Now-BeatTime;
    FVector Eye, Aim;
    double Fov=50, Roll=0;
    float Smile=.35f,Hold=0,Closed=0;
    FVector Look=FVector::ZeroVector;
    const FVector Face=Isla->SuiteFace()-O;
    switch (Beat)
    {
    case EEvening::Welcome:
    case EEvening::Farewell:
        Eye=Window+FVector(-148+11*Ease(T/5.),21+2*FMath::Sin(T*.58),160);
        Aim=Face+FVector(0,13,-6);
        Fov=51;
        Smile=Beat==EEvening::Farewell?.41f:.5f;
        break;
    case EEvening::Toast:
    case EEvening::Invite:
        Eye=Table+FVector(-134,-29,158);
        Aim=Face+FVector(4,-26,-6);
        Fov=55;
        Smile=.44f;
        break;
    case EEvening::Quiet:
        Eye={708,4,155};
        Aim={1124,-56,198};
        Look={5000,80,850};
        Fov=87;
        break;
    case EEvening::Dance:
    case EEvening::Question:
    case EEvening::Kiss:
    {
        const bool Dancing=Beat==EEvening::Dance;
        const double U=Dancing?Ease(T/13.44):1.;
        const double Sway=Dancing?FMath::Sin(T*2*PI/3.36)*Ease(T/.9)*(1.-Ease((T-12.)/1.44)):0.;
        const double Turn=160.+380.*U+Sway*3.;
        const FRotator Rot(0,Turn,0);
        const FVector Forward=Rot.Vector(),Right=Rot.RotateVector(FVector::RightVector);
        const double Approach=Dancing?Ease(T/2.6):1.;
        const double Near=Beat==EEvening::Kiss?Ease(T/3.0):0.;
        const FVector Base=FVector(16,0,2)-Forward*27.+Right*6.*Sway;
        Isla->SetActorLocationAndRotation(O+Base,Rot,false,nullptr,ETeleportType::None);
        const double Distance=141.-Approach*61.-Near*39.;
        Eye=Base+Forward*Distance+Right*(2.*Sway+Near*3.)+
            FVector(0,0,160.+Sway*1.3-3.*Near);
        Aim=Face-FVector(0,0,5.-Near*2.);
        Hold=Ease(T/1.65);
        if (!Dancing) Hold=1.f;
        Closed=Ease((Near-.38)*2.45);
        Smile=(.50f-.41f*Closed);
        Fov=56.+Approach*3.+Near*5.;
        Roll=Sway*1.7+Near*6.;
        break;
    }
    case EEvening::Cutaway:
        if (bTide)
        {
            Eye={939,-26,168};
            Aim={1500,7,278+30*Ease(T/4.)};
            Fov=63;
        }
        else
        {
            Eye={249,-301,143};
            Aim={405,-314,139};
            Fov=49.-7.*Ease(T/4.);
            if (WindowLight) WindowLight->SetIntensity(23.*(1.-Ease((T-1.76)/.42)));
            if (LampGlow) LampGlow->SetVisibility(T<1.96);
        }
        break;
    case EEvening::Dawn:
    {
        const double Day=Ease(T/3.8);
        if (PrivateSky) PrivateSky->SetScalarParameterValue(TEXT("Morning"),Day);
        if (Sunrise) Sunrise->SetIntensity(1120*Day);
        if (WindowLight) WindowLight->SetIntensity(0);
        if (LampGlow) LampGlow->SetVisibility(false);
        Eye={742.+86.*Day,8,152.+19.*Day};
        Aim={1600,-92,287};
        Fov=80;
        break;
    }
    case EEvening::Coffee:
    case EEvening::Story:
        if (PrivateSky) PrivateSky->SetScalarParameterValue(TEXT("Morning"),1.f);
        if (Sunrise) Sunrise->SetIntensity(1120);
        Eye={-86,302,116};
        Aim=Face-FVector(0,0,19);
        Fov=54;
        Smile=.46f;
        if (Beat==EEvening::Coffee)
        {
            // Start on the coffee and model ship before finding her face.
            const double Wide=1.-Ease((T-.44)/2.6);
            Eye+=FVector(42,-53,14)*Wide;
            Aim-=FVector(0,0,36)*Wide;
            Fov+=7.*Wide;
        }
        if (Beat==EEvening::Story)
        {
            const double Push=Ease(T/2.3);
            Eye+=FVector(43,76,6)*Push;
            Aim+=FVector(0,0,12)*Push;
            Fov-=10*Push;
        }
        break;
    default: return;
    }
    Isla->SuitePose(O+(Look.IsZero()?Eye:Look),float(Now-Since),Smile,Hold,Closed);
    auto* Lens=EveningCamera->GetCameraComponent();
    Lens->SetFieldOfView(Fov);
    Lens->PostProcessSettings.DepthOfFieldFocalDistance=Beat==EEvening::Dawn || Beat==EEvening::Quiet ||
        (Beat==EEvening::Cutaway && bTide) ? 8000.f : (Aim-Eye).Size();
    Lens->PostProcessSettings.AutoExposureBias=Beat==EEvening::Toast || Beat==EEvening::Invite ? .02f :
        Beat==EEvening::Dawn || Beat==EEvening::Quiet || Beat==EEvening::Cutaway ? .18f : -.43f;
    auto Rotation=(Aim-Eye).Rotation();
    Rotation.Roll=Roll;
    EveningCamera->SetActorLocationAndRotation(O+Eye,Rotation);
}


bool AHotelSuite::DrawEvening(AHUD* HUD,float W,float H) const
{
    if (!IsValid(Isla)) return false;
    const double Now=GetWorld()->GetTimeSeconds(), T=Now-BeatTime;
    const float S=FMath::Min(W/1280.f,H/720.f);
    const FLinearColor Gold(1,.71f,.33f),Cream(1,.96f,.88f),Ink(.008f,.012f,.026f,.87f);
    auto Label=[&](const FString& Line,float Y,float Size,FLinearColor Color,float Max=900.f){
        float Width,Height;
        HUD->GetTextSize(Line,Width,Height,nullptr,Size*S);
        float Fit=FMath::Min(1.f,Max*S/FMath::Max(1.f,Width));
        HUD->DrawText(Line,Color,(W-Width*Fit)/2,H-Y*S-Height*Fit/2,nullptr,Size*S*Fit);
    };
    if (Beat==EEvening::Free)
    {
        if (Now<HintUntil || FVector::Dist(Guest->GetActorLocation(),Isla->GetActorLocation())<278.)
        {
            HUD->DrawRect(Ink,W/2-317*S,H-69*S,634*S,49*S);
            Label(bMorning?TEXT("[E]  Coffee with Isla       [L]  Music       [K]  Leave the suite"):
                TEXT("[E]  Talk to Isla       [L]  Music       [K]  Leave the suite"),45,1.4f,Gold);
        }
        return true;
    }
    const FSuiteLine Cue=EveningLine();
    if (TransitionTime>0 || T<Cue.Delay) return true;
    FString Reply;
    switch (Beat)
    {
    case EEvening::Welcome:
        Reply=TEXT("[1]  Come out on the balcony with me.          [2]  Good night, Isla.");
        break;
    case EEvening::Toast:
        Reply=TEXT("[E]  Raise your glass");
        break;
    case EEvening::Invite:
        Reply=TEXT("[1]  I'd love to.          [2]  Let's watch the stars together.");
        break;
    case EEvening::Dance:
        if (T>9.5)
        {
            HUD->DrawRect(Ink,W/2-105*S,H-55*S,210*S,36*S);
            Label(TEXT("[E]  Finish the dance"),37,1.15f,Gold);
        }
        return true;
    case EEvening::Question:
        Reply=TEXT("[1]  Yes.          [2]  Let's just watch the stars.");
        break;
    case EEvening::Quiet:
        Reply=TEXT("[E]  Watch the sunrise together");
        break;
    case EEvening::Coffee:
        Reply=TEXT("[1]  Making things just to see if I could.          [2]  Being a stranger on that pier.");
        break;
    case EEvening::Story:
        Reply=TEXT("[E]  Finish coffee and explore the suite");
        break;
    case EEvening::Farewell:
        break;
    default: return true;
    }
    HUD->DrawRect(Ink,W/2-483*S,H-129*S,966*S,124*S);
    HUD->DrawRect(Gold,W/2-27*S,H-129*S,54*S,2*S);
    Label(TEXT("I  S  L  A"),110,1.03f,Gold);
    Label(Cue.Caption,79,1.6f,Cream);
    Label(Reply,43,1.29f,Gold);
    Label(TEXT("[Backspace]  Free walk         [K]  Leave"),15,.91f,Cream);
    return true;
}
