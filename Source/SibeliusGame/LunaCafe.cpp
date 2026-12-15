#include "LunaCafe.h"
#include "Waterfront.h"
#include "SibeliusHUD.h"
#include "ProgressionSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Misc/CommandLine.h"

ALunaCafe::ALunaCafe()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Luna"));
    auto* Door = CreateDefaultSubobject<UBoxComponent>(TEXT("TerraceDoors"));
    Door->SetupAttachment(RootComponent);
    Door->SetRelativeLocation(FVector(0,321,-450));
    Door->SetBoxExtent(FVector(149,25,165));
    Door->SetCollisionProfileName(TEXT("NoCollision"));
    Door->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Door->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Door->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
    auto* Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Reservation"));
    Sign->SetupAttachment(RootComponent);
    Sign->SetRelativeLocationAndRotation(FVector(0,340,-357),FRotator(0,-90,0));
    Sign->SetWorldSize(25);
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetTextRenderColor(FColor(255,224,164));
    Sign->SetText(FText::FromString(TEXT("TABLE FOR TWO")));
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALunaCafe::SetGuest(AWaterfrontIsla* Guest) { Isla = Guest; }

bool ALunaCafe::HasInvitation() const
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("LabLuna"))) return true;
#endif
    const auto* P = UProgressionSubsystem::Get(this);
    return P && P->HasClaimedGrant(SibeliusWaterfront::GoldenKeyGrant);
}

FText ALunaCafe::GetInteractionPrompt_Implementation() const
{
    return HasInvitation() ? NSLOCTEXT("Luna","Enter","[E] Luna Cafe  -  Dinner with Isla")
                           : NSLOCTEXT("Luna","Meet","Luna Cafe  -  Meet Isla on the pier first");
}

void ALunaCafe::Interact_Implementation(AActor* Interactor)
{
    auto* PC = GetWorld()->GetFirstPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (Camera || !Pawn || !Pawn->InputEnabled() || !PC->GetHUD() || Interactor != Pawn) return;
    if (!HasInvitation())
    {
        ASibeliusHUD::Toast(this,TEXT("Isla is waiting at the end of the pier under the SIBELIUS arch."),5.f,FLinearColor::White);
        return;
    }
    if (!Isla.IsValid() || !Isla->TakeSeat(FTransform(FRotator(0,90,0),GetActorLocation()+FVector(0,-76,0))))
    {
        ASibeliusHUD::Toast(this,TEXT("Isla is unavailable for dinner."),4.f,FLinearColor::White);
        return;
    }
    FActorSpawnParameters Spawn;
    Spawn.Owner = this;
    Spawn.ObjectFlags |= RF_Transient;
    Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),GetActorLocation(),FRotator::ZeroRotator,Spawn);
    if (!Camera) { Isla->ReturnToPier(); return; }
    if (!Room) BuildRoom();
    Room->SetVisibility(true,true);
    Fish->SetVisibility(false,true);
    Roast->SetVisibility(false,true);
    Cups->SetVisibility(false,true);
    Diner = Pawn;
    Previous = PC->GetViewTarget();
    if (auto* Move = Pawn->GetMovementComponent()) Move->StopMovementImmediately();
    Pawn->DisableInput(PC);
    Course = ECourse::Menu;
    bWide = bFish = bHome = false;
    Started = GetWorld()->GetTimeSeconds();
    QueueLine(Started);
    Camera->GetCameraComponent()->bConstrainAspectRatio = false;
    Frame(0.f);
    PC->SetViewTarget(Camera);
    if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1,0,.85f,FLinearColor::Black);
    if (auto* Song = LoadObject<USoundBase>(nullptr,TEXT("/Game/Luna/LastTable.LastTable"),nullptr,LOAD_NoWarn | LOAD_Quiet))
    {
        Music = UGameplayStatics::CreateSound2D(this,Song);
        if (Music) Music->FadeIn(1.f,.12f);
    }
    SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("Luna: dinner started"));
}

void ALunaCafe::Leave()
{
    if (!Camera) return;
    SetActorTickEnabled(false);
    if (IsValid(Music)) Music->FadeOut(.65f,0);
    Music = nullptr;
    if (auto* PC = GetWorld()->GetFirstPlayerController())
    {
        if (Diner.IsValid()) Diner->EnableInput(PC);
        if (PC->GetViewTarget() == Camera)
        {
            PC->SetViewTarget(Previous.IsValid() ? Previous.Get() : PC->GetPawn());
            if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1,0,.5f,FLinearColor::Black);
        }
    }
    if (Isla.IsValid()) Isla->ReturnToPier();
    Room->SetVisibility(false,true);
    Camera->Destroy();
    Camera = nullptr;
    UE_LOG(LogTemp,Display,TEXT("Luna: returned to promenade"));
}

void ALunaCafe::EndPlay(EEndPlayReason::Type Reason)
{
    if (Camera && Reason == EEndPlayReason::Destroyed) Leave();
    Super::EndPlay(Reason);
}

const TCHAR* ALunaCafe::DinnerRecording() const
{
    switch (Course)
    {
    case ECourse::Menu:     return TEXT("dancer_luna_isla_menu");
    case ECourse::Main:     return bFish ? TEXT("dancer_luna_isla_fish") : TEXT("dancer_luna_isla_chicken");
    case ECourse::Question: return TEXT("dancer_luna_isla_question");
    case ECourse::Answer:   return bHome ? TEXT("dancer_luna_isla_lamp") : TEXT("dancer_luna_isla_tide");
    case ECourse::Toast:    return TEXT("dancer_luna_isla_toast");
    case ECourse::Reveal:   return TEXT("dancer_luna_isla");
    case ECourse::Coffee:   return bHome ? TEXT("dancer_luna_isla_coffee_lamp") : TEXT("dancer_luna_isla_coffee_tide");
    }
    return TEXT("");
}

void ALunaCafe::QueueLine(double Now)
{
    // The player may respond mid-sentence or even before the camera settles.
    // Stop both parts of the previous performance before queuing the next.
    Isla->EndDinnerSpeech();
    Changed = Now;
    VoiceDuration = 0.f;
    bVoiceQueued = true;
    if (IsValid(Music)) Music->AdjustVolume(.25f,.12f);
}

void ALunaCafe::UpdateLine(double Now)
{
    const double Delay = Course == ECourse::Reveal ? 1.05 : Course == ECourse::Menu ? .8 :
        Course == ECourse::Main || Course == ECourse::Coffee ? .6 : .32;
    if (bVoiceQueued && Now-Changed >= Delay)
    {
        bVoiceQueued = false;
        VoiceDuration = Isla->SpeakAtDinner(DinnerRecording());
        VoiceStart = GetWorld()->GetTimeSeconds();
        // Only the reveal has timed captions and progresses on its own.
        if (VoiceDuration <= 0.f && Course == ECourse::Reveal) VoiceDuration = 13.48f;
        if (VoiceDuration <= 0.f && IsValid(Music)) Music->AdjustVolume(1.f,.52f);
    }
    if (Course != ECourse::Reveal && VoiceDuration > 0.f && Now-VoiceStart >= VoiceDuration)
    {
        Isla->EndDinnerSpeech();
        VoiceDuration = 0.f;
        if (IsValid(Music)) Music->AdjustVolume(1.5f,.52f);
    }
}

void ALunaCafe::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !Isla.IsValid() || !Diner.IsValid() || PC->GetPawn()!=Diner.Get() ||
        !IsValid(Camera) || PC->GetViewTarget()!=Camera) { Leave(); return; }
    const double Now = GetWorld()->GetTimeSeconds();
    if (PC->WasInputKeyJustPressed(EKeys::BackSpace)) { Leave(); return; }
    if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) { bWide = !bWide; ViewChanged = Now; }
    const bool First = PC->WasInputKeyJustPressed(EKeys::One);
    const bool Second = PC->WasInputKeyJustPressed(EKeys::Two);
    if (Course == ECourse::Reveal)
    {
        const bool Skip = Now-Changed > .35 && !bWide &&
            (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Enter));
        if (Skip || (VoiceDuration > 0.f && Now-VoiceStart >= VoiceDuration+1.25))
        {
            Course = ECourse::Coffee;
            QueueLine(Now);
            UE_LOG(LogTemp,Display,TEXT("Luna: speech %s, coffee"),Skip ? TEXT("skipped") : TEXT("finished"));
        }
    }
    else if (Now-Changed > .3 && !bWide)
    {
        const ECourse Old = Course;
        if (Course == ECourse::Menu && (First || Second))
        {
            bFish = First;
            (bFish ? Fish : Roast)->SetVisibility(true,true);
            Course = ECourse::Main;
        }
        else if (Course == ECourse::Question && (First || Second))
        {
            bHome = First;
            if (auto* P = UProgressionSubsystem::Get(this)) P->RememberLuna(bHome);
            Course = ECourse::Answer;
        }
        else if (PC->WasInputKeyJustPressed(EKeys::E) || PC->WasInputKeyJustPressed(EKeys::Enter))
        {
            if (Course == ECourse::Coffee) { Leave(); return; }
            if (Course == ECourse::Toast)
            {
                Fish->SetVisibility(false,true);
                Roast->SetVisibility(false,true);
                Cups->SetVisibility(true,true);
                Course = ECourse::Reveal;
            }
            else if (Course == ECourse::Answer) Course = ECourse::Toast;
            else if (Course == ECourse::Main) Course = ECourse::Question;
        }
        if (Course != Old)
        {
            QueueLine(Now);
            if ((Course == ECourse::Main || Course == ECourse::Reveal) && PC->PlayerCameraManager)
                PC->PlayerCameraManager->StartCameraFade(.8f,0,.55f,FLinearColor::Black);
            UE_LOG(LogTemp,Display,TEXT("Luna: course %d fish %d home %d"),int(Course),bFish,bHome);
        }
    }
    UpdateLine(Now);
    Frame(Dt);
}

void ALunaCafe::Frame(float Dt)
{
    const double T = GetWorld()->GetTimeSeconds()-Started;
    Candle->SetIntensity(2.7f+.27f*FMath::Sin(T*11.)+.15f*FMath::Sin(T*17.1));
    const bool Portrait = Course==ECourse::Answer || Course==ECourse::Toast || Course==ECourse::Reveal;
    const bool Meal = Course==ECourse::Main || Course==ECourse::Coffee;
    const FVector Face = Isla->DinnerFace()-GetActorLocation();
    const FVector Eye = bWide ? FVector(90,100,140) : FVector(3.5*FMath::Sin(T*.36),Portrait?67:93,Meal?139:125);
    Isla->DinnerLook(GetActorLocation()+(bWide ? FVector(0,93,125) : Eye),float(T),Portrait?.47f:.30f);
    const FVector Aim = bWide ? FVector(-72,-77,104) : Portrait ? Face-FVector(0,0,6) :
                        FVector(0,-39,Meal?94:102);
    auto* Lens = Camera->GetCameraComponent();
    const float Fov = bWide ? 85.f : Portrait ? 42.f : Meal ? 76.f : 66.f;
    Lens->SetFieldOfView(Dt ? FMath::FInterpTo(Lens->FieldOfView,Fov,Dt,4.f) : Fov);
    const auto At = GetActorLocation()+Eye;
    const auto Rot = (Aim-Eye).Rotation();
    Camera->SetActorLocationAndRotation(Dt ? FMath::VInterpTo(Camera->GetActorLocation(),At,Dt,4.f) : At,
        Dt ? FMath::RInterpTo(Camera->GetActorRotation(),Rot,Dt,4.f) : Rot);
}

bool ALunaCafe::DrawDinner(AHUD* Hud,float W,float H)
{
    auto* PC = Hud->GetOwningPlayerController();
    auto* View = PC ? PC->GetViewTarget() : nullptr;
    auto* Cafe = View ? Cast<ALunaCafe>(View->GetOwner()) : nullptr;
    if (!Cafe || Cafe->Camera!=View) return false;
    Cafe->DrawCard(Hud,W,H);
    return true;
}

void ALunaCafe::DrawCard(AHUD* Hud,float W,float H) const
{
    const FLinearColor Gold(1,.67f,.28f), Cream(1,.94f,.82f), Ink(.009f,.012f,.024f,.89f);
    const float S = FMath::Min(W/1280.f,H/720.f);
    auto Label = [&](const FString& Line,float X,float Y,float Size,FLinearColor Tint,float Limit)
    {
        float Width,Height;
        Hud->GetTextSize(Line,Width,Height,nullptr,Size*S);
        const float Fit = FMath::Min(1.f,Limit*S/FMath::Max(1.f,Width));
        Hud->DrawText(Line,Tint,X-Width*Fit/2,Y-Height*Fit/2,nullptr,Size*S*Fit);
    };
    if (bWide)
    {
        if (GetWorld()->GetTimeSeconds()-ViewChanged<2.5)
            Label(TEXT("[Space]  Back to the table"),W/2,H-30*S,1.3f,Cream,600);
        return;
    }
    FString Line,Options;
    switch (Course)
    {
    case ECourse::Menu:
        Line=TEXT("I saved us a table by the window, Walt. What shall we share?");
        Options=TEXT("[1]  Smoked mackerel with lemon         [2]  Roast chicken with grapes");
        break;
    case ECourse::Main:
        Line=bFish ? TEXT("The boats came in at four. I was on the pier, practicing how to say hello.")
                   : TEXT("I asked for two drumsticks. I didn't want to spend our first dinner being polite.");
        Options=bFish ? TEXT("[E]  What were you going to say?")
                      : TEXT("[E]  Good. You can ask me anything, Isla.");
        break;
    case ECourse::Question:
        Line=TEXT("I wanted to ask you something. What would make that hotel room feel like home?");
        Options=TEXT("[1]  A light left on for me         [2]  The sound of this harbor");
        break;
    case ECourse::Answer:
        Line=bHome ? TEXT("Then look for the one warm window on Grok. I'll leave a lamp on the sill.")
                   : TEXT("I'll record the tide tonight. Even on Grok, you'll hear it under the floorboards.");
        Options=TEXT("[E]  Raise a glass");
        break;
    case ECourse::Toast:
        Line=TEXT("To the little things we can take with us. And to the ones we come back for.");
        Options=TEXT("[E]  Stay for coffee");
        break;
    case ECourse::Reveal:
    {
        if (VoiceDuration <= 0.f) return;
        const double At=(GetWorld()->GetTimeSeconds()-VoiceStart)*13.48/VoiceDuration;
        if (At < 4.24) Line=TEXT("Walt, after dinner, follow the path through the forest to your house.");
        else if (At < 7.18) Line=TEXT("All the AI agents are waiting for you there.");
        else if (At < 9.52) Line=TEXT("If they give you all their powers,");
        else if (At < 12.04) Line=TEXT("you'll have a new name.");
        else Line=TEXT("Leonard Sibelius.");
        Options=TEXT("[E]  Skip");
        break;
    }
    case ECourse::Coffee:
        Line=bHome ? TEXT("One lamp, one window. I won't forget. Stay as long as you like.")
                   : TEXT("Listen. There's the sound I'm taking with me. Stay as long as you like.");
        Options=TEXT("[E]  Thank Isla and return to the promenade");
        break;
    }
    const float X=W*.5f,Y=H-80*S;
    Hud->DrawRect(Ink,X-494*S,Y-55*S,988*S,119*S);
    Hud->DrawRect(Gold,X-35*S,Y-55*S,70*S,2*S);
    Label(TEXT("L U N A    /    I S L A"),X,Y-36*S,1.21f,Gold,440);
    Label(Line,X,Y-7*S,1.69f,Cream,946);
    Label(Options,X,Y+22*S,1.45f,Gold,938);
    Label(TEXT("[Space]  Wide view       [Backspace]  Leave dinner"),X,Y+47*S,1.12f,FLinearColor(.65f,.73f,.8f),910);
}

void ALunaCafe::BuildRoom()
{
    // Local centimetres. The outer wall opens south onto the actual harbour.
    auto Group = [&](USceneComponent* Parent)
    {
        auto* G = NewObject<USceneComponent>(this);
        G->SetupAttachment(Parent);
        G->RegisterComponent();
        return G;
    };
    Room=Group(RootComponent);
    Fish=Group(Room);
    Roast=Group(Room);
    Cups=Group(Room);
    auto Mesh = [&](USceneComponent* Parent,UStaticMesh* M,FVector At,FVector Scale,FRotator Rot,UMaterialInterface* Mat)
    {
        auto* C = NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(Parent);
        C->SetStaticMesh(M);
        if (Mat) C->SetMaterial(0,Mat);
        C->SetRelativeTransform(FTransform(Rot,At,Scale));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Round=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Ball=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    TMap<FString,UMaterialInterface*> Mats;
    auto Shape = [&](UStaticMesh* M,FVector P,FVector Size,const TCHAR* Name,float Yaw=0.f)
    {
        auto*& Mat=Mats.FindOrAdd(Name);
        if (!Mat) Mat=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Developers/wpark/Waterfront/M_%s.M_%s"),Name,Name));
        Mesh(Room,M,P,Size*.01,FRotator(0,Yaw,0),Mat);
    };
    auto Prop = [&](USceneComponent* Parent,const TCHAR* Name,FVector P,double Width,double Yaw=0.)
    {
        FString Path=FString(Name).StartsWith(TEXT("SM_")) ?
            FString::Printf(TEXT("/Game/RestaurantScene/Meshes/%s.%s"),Name,Name) :
            FString::Printf(TEXT("/Game/Scene_Banquet/Assets/Megascans/3D_Assets/%s/SM_%s.SM_%s"),Name,Name,Name);
        auto* M=LoadObject<UStaticMesh>(nullptr,*Path);
        if (!M) return;
        const auto Bounds=M->GetBoundingBox();
        const auto Size=Bounds.GetSize();
        const FRotator R(0,Yaw,0);
        const double Scale=Width/FMath::Max(1.,FMath::Max(Size.X,Size.Y));
        P-=R.RotateVector(Bounds.GetCenter()-FVector(0,0,Size.Z*.5))*Scale;
        Mesh(Parent,M,P,FVector(Scale),R,nullptr);
    };
    auto Light = [&](FVector P,float Cd,float Radius,FLinearColor Col,float Source)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(Room);
        L->SetRelativeLocation(P);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetIntensity(Cd);
        L->SetAttenuationRadius(Radius);
        L->SetSourceRadius(Source);
        L->SetLightColor(Col);
        L->SetCastShadows(false);
        L->RegisterComponent();
        return L;
    };
    const auto Wood=TEXT("Timber"), Wine=TEXT("Velvet"), Gold=TEXT("Brass"), Sea=TEXT("Copper");
    const auto Dark=TEXT("Iron"), Glow=TEXT("Room"), Cream=TEXT("Ivory");
    const FLinearColor Warm(1,.47f,.18f);
    Shape(Cube,{0,0,-10},{980,764,20},Wood);
    Shape(Cube,{0,0,339},{980,764,20},Dark);
    Shape(Cube,{0,370,164},{980,16,330},Sea);
    Shape(Cube,{0,-370,24},{980,18,48},Dark);
    for (int Z : {46,54,276,305,320})
        Shape(Cube,{0,-366,double(Z)},{980,24,5},Z==276?Glow:Gold);
    for (double X : {-462.,-288.,-126.,126.,288.,462.})
    {
        Shape(Cube,{X,-368,170},{12,14,320},Dark);
        Shape(Cube,{X,-359,170},{2,4,320},Gold);
        Shape(Cube,{X,0,321},{12,756,16},Wood);
        for (double I : {-2.,-1.,0.,1.,2.})
        {
            const double D=I*8;
            Shape(Round,{X+D,-344+4*FMath::Cos(I*3.),170},{13,17,311},Wine);
        }
        Shape(Cube,{X,-340,109},{49,30,6},Gold);
    }
    for (int S : {-1,1})
    {
        const double Side=double(S);
        Shape(Cube,{Side*482,0,165},{16,758,332},Sea);
        for (int I=0;I<11;++I)
            Shape(Cube,{Side*471,-340.+68*I,161},{6,8,324},Gold);
        for (double Y : {-218.,28.,251.})
        {
            const double X=Side*329.;
            Shape(Round,{X,Y,40},{13,13,80},Gold);
            Shape(Round,{X,Y,75},{114,114,5},Wood);
            Shape(Round,{X,Y,74},{115,115,1.5},Gold);
            Shape(Round,{X,Y,85},{8,8,15},Glow);
            for (double D : {-1.,1.})
            {
                Shape(Cube,{X,Y+69*D,26},{60,51,50},Wine);
                Shape(Cube,{X,Y+91*D,64},{60,9,68},Wine);
                Prop(Room,TEXT("SM_Plate"),{X,Y+31*D,77.5},28);
            }
            Light({X,Y,155},58,248,Warm,12);
        }
        Prop(Room,TEXT("SM_PlantPot"),{Side*204,-272,0},92,25*Side);
        for (int K=0;K<5;++K)
        {
            const double X=Side*(86+K*63), Z=182.+32*FMath::Sin(K*2.1);
            Shape(Round,{X,-246,(Z+330)/2},{1.4,1.4,330-Z},Gold);
            Shape(Round,{X,-246,Z+10},{10,10,16},Gold);
            Shape(Ball,{X,-246,Z},{17,17,22},Glow);
        }
        Shape(Cube,{0,Side*76,24},{61,50,45},Wine);
        Shape(Cube,{0,Side*76,44},{62,48,6},Wine);
        Shape(Cube,{0,Side*101,65},{63,7,81},Wine);
        Shape(Cube,{0,Side*101,106},{63,8,2},Gold);
        for (int J=-4;J<=4;J++)
            Shape(Round,{J*6.8,Side*97,76},{7.8,7,57},Wine);
        Shape(Cube,{0,Side*101,9},{62,10,4},Gold);
    }
    // Two place settings, with separate courses so a second visit can order differently.
    Shape(Round,{0,0,38},{16,16,76},Gold);
    Shape(Round,{0,0,4},{56,56,6},Dark);
    Shape(Round,{0,0,73},{124,124,5},Wood);
    Shape(Round,{0,0,74.5},{124.4,124.4,1.2},Gold);
    Shape(Cube,{0,0,75.6},{25,119,.25},Wine,90);
    for (double S : {-1.,1.})
    {
        const double Y=35*S;
        Shape(Round,{0,Y,75.75},{35,35,.45},Gold);
        Prop(Room,TEXT("SM_Plate"),{0,Y,76},32,90*S);
        Prop(Room,TEXT("SM_Fork"),{-21*S,Y,75.65},21,S>0?0:180);
        Prop(Room,TEXT("SM_Knife"),{21*S,Y,75.65},22,S>0?0:180);
        Prop(Cups,TEXT("SM_CoffeMug"),{32*S,28*S,75.6},12,58*S);
        Prop(Fish,TEXT("Food_Fish_Mackerel_Smoked_01"),{0,Y,77.6},26,20*S);
        Prop(Fish,TEXT("Food_Fruit_Lemon_Fresh_01"),{5*S,Y-7*S,77.8},7);
        Prop(Roast,TEXT("Food_Meat_Chicken_Leg_Roasted_01"),{1,Y,77.7},21,-32*S);
        Prop(Roast,TEXT("Food_Fruit_Grape_Red_Bunch_01"),{-6*S,Y-6*S,78},11,35);
        Prop(Cups,TEXT("His_Ban_Bread_Round_Fresh_05"),{0,Y,77.8},14);
        Prop(Cups,TEXT("Food_Fruit_Grape_Red_Bunch_01"),{8*S,Y-4*S,78},9);
    }
    Prop(Room,TEXT("SM_Winebottle_2"),{43,-6,75.6},9);
    Prop(Room,TEXT("SM_Shaker_Pepper"),{33,-4,75.8},5);
    Prop(Room,TEXT("SM_Shaker_Salt"),{34,3,75.8},5);
    Prop(Room,TEXT("His_Ban_Bread_Round_Fresh_05"),{4,0,76},19,30);
    // Brass coupes beside the plates.
    for (double S : {-1.,1.})
    {
        const double X=22*S, Y=16*S;
        Shape(Round,{X,Y,76.4},{7,7,.45},Gold);
        Shape(Round,{X,Y,81},{.72,.72,9.3},Gold);
        Shape(Ball,{X,Y,86},{9,9,4},Gold);
        Shape(Round,{X,Y,87.5},{9,9,3.5},Gold);
        Shape(Round,{X,Y,89.28},{8,8,.12},Dark);
    }
    for (double X : {-42.,-34.,-29.})
    {
        const double H=X==-34.?23.:X==-42.?14.:9.;
        const double Y=X==-34.?-6.:4.;
        Shape(Round,{X,Y,76.2},{9,9,1},Gold);
        Shape(Round,{X,Y,76.7+H/2},{5,5,H},Cream);
        Shape(Ball,{X,Y,78.8+H},{1.3,1.3,4},TEXT("Bulb"));
    }
    Candle=Light({-33,-6,105},3,115,Warm,5);
    Light({-74,61,177},33,294,{1,.81f,.68f},40);
    Light({102,19,135},16,224,{.59f,.76f,1},35);
    Light({42,-147,159},10,169,Warm,16);
}
