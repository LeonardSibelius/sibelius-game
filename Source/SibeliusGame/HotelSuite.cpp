#include "HotelSuite.h"
#include "GrokEndingSubsystem.h"
#include "ProgressionSubsystem.h"
#include "Waterfront.h"
#include "SibeliusHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AHotelSuite::AHotelSuite()
{
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("CelestialSuite"));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    // Nothing else in the game uses these four, and the cooker ignored PAL_SibeliusSuite: the first
    // 2.18.0 package had no golden trees, lanterns or carpets. A hard reference always cooks.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Tree(TEXT("/Game/ElvenArchitecture/Meshes/SM_PL_GoldenTree.SM_PL_GoldenTree"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Lantern(TEXT("/Game/ElvenArchitecture/Meshes/SM_PL_Lantern3.SM_PL_Lantern3"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Carpet(TEXT("/Game/MagicianLabatory/Source/Props/Carpet/SM_Carpet.SM_Carpet"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Carpet2(TEXT("/Game/MagicianLabatory/Source/Props/Carpet2/SM_Carpet2.SM_Carpet2"));
    CookedProps={Tree.Object,Lantern.Object,Carpet.Object,Carpet2.Object};
#if !UE_BUILD_SHIPPING
    bPreview=FParse::Param(FCommandLine::Get(),TEXT("SuitePreview"));
#endif
}

bool AHotelSuite::AtHotel(const APawn* P) const
{
    return P && FVector::Dist2D(P->GetActorLocation(),GetActorLocation()) < 3650.;
}

void AHotelSuite::Enter(APawn* P)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (!P || !PC || !P->InputEnabled()) return;
    const auto* S=UProgressionSubsystem::Get(this);
    if (!bPreview && (!S || !S->HasClaimedGrant(SibeliusWaterfront::GoldenKeyGrant)))
    {
        ASibeliusHUD::Toast(this,TEXT("The suite opens with Isla's golden key from the pier."),4.f,FLinearColor::White);
        return;
    }
    Before=P->GetActorTransform();
    Facing=PC->GetControlRotation();
    Guest=P;
    bDinnerAnswer=S && (S->HasClaimedGrant(TEXT("Luna.Tide")) || S->HasClaimedGrant(TEXT("Luna.Lamp")));
    bTide=S && S->HasClaimedGrant(TEXT("Luna.Tide"));
#if !UE_BUILD_SHIPPING
    if (bPreview && FParse::Param(FCommandLine::Get(),TEXT("SuiteTide"))) bTide=true;
#endif
    if (!bBuilt) { Build(); bBuilt=true; }
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    if (auto* Move=P->GetMovementComponent()) Move->StopMovementImmediately();
    P->SetActorLocationAndRotation(GetActorLocation()+FVector(-270,0,101),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    PC->SetControlRotation(FRotator(3,0,0));
    if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1,0,1.35f,FLinearColor::Black);
    auto Play=[&](const TCHAR* Path,float Level)->UAudioComponent*
    {
        auto* Wave=LoadObject<USoundBase>(nullptr,Path);
        auto* AC=Wave ? UGameplayStatics::CreateSound2D(this,Wave) : nullptr;
        if (AC) AC->FadeIn(2.5f,Level);
        return AC;
    };
    Music=Play(TEXT("/Game/Luna/LastTable.LastTable"),.34f);
    bMusic=true;
    if (bTide) Sea=Play(TEXT("/Game/SibeliusSuite/HarborTide.HarborTide"),.38f);
    WelcomeIsla();
    Since=GetWorld()->GetTimeSeconds();
    HintUntil=Since+7;
    UE_LOG(LogTemp,Display,TEXT("Suite: entered at %s tide=%d preview=%d music=%d sea=%d"),*GetActorLocation().ToString(),bTide,bPreview,IsValid(Music),IsValid(Sea));
}

void AHotelSuite::StopMusic()
{
    if (IsValid(Music)) Music->FadeOut(.7f,0.f);
    if (IsValid(Sea)) Sea->FadeOut(.7f,0.f);
    Music=nullptr;
    Sea=nullptr;
}

void AHotelSuite::Leave()
{
    CloseEvening(true);
    auto* P=Guest.Get();
    auto* PC=GetWorld()->GetFirstPlayerController();
    if (P && PC && PC->GetPawn()==P)
    {
        if (auto* Move=P->GetMovementComponent()) Move->StopMovementImmediately();
        P->SetActorTransform(Before,false,nullptr,ETeleportType::TeleportPhysics);
        PC->SetControlRotation(Facing);
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(1,0,.7f,FLinearColor::Black);
    }
    if (PreviewCamera.IsValid())
    {
        if (PC && P) { PC->SetViewTarget(P); P->SetActorHiddenInGame(false); }
        PreviewCamera->Destroy();
    }
    StopMusic();
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    Guest.Reset();
    UE_LOG(LogTemp,Display,TEXT("Suite: returned to hotel"));
}
void AHotelSuite::EndPlay(EEndPlayReason::Type Reason)
{
    CloseEvening(true);
    StopMusic();
    Super::EndPlay(Reason);
}

void AHotelSuite::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=GetWorld()->GetFirstPlayerController();
    APawn* P=PC ? PC->GetPawn() : nullptr;
    if (bBuilt && !IsHidden() && (!Guest.IsValid() || P!=Guest.Get())) Leave();
    if (!P) return;
    const double Now=GetWorld()->GetTimeSeconds();
    const bool Key=PC->WasInputKeyJustPressed(EKeys::K) && (P->InputEnabled() || EveningCamera) && !PC->bShowMouseCursor;
    if (!IsInside())
    {
        if (bPreview && !bStarted && Now>1.5) { bStarted=true; Enter(P); }
        else if (Key && (bPreview || AtHotel(P))) Enter(P);
        return;
    }
    const double T=Now-Since;
    const FVector Local=P->GetActorLocation()-GetActorLocation();
    if (Key) UE_LOG(LogTemp,Display,TEXT("Suite: leaving from %s"),*Local.ToString());
    if (Key || Local.Z < -90 || Local.Z > 760 || FMath::Abs(Local.Y)>820 || Local.X>1190 || Local.X< -700) { Leave(); return; }
    if (PC->WasInputKeyJustPressed(EKeys::L) && IsValid(Music))
    {
        bMusic=!bMusic;
        UE_LOG(LogTemp,Display,TEXT("Suite: piano %d"),bMusic);
        MixPiano();
        HintUntil=Now+2.;
    }
    UpdateEvening(Dt);
    if (Candles) Candles->SetIntensity(8.f+FMath::Sin(T*8.)+.4f*FMath::Cos(T*17.));
    if (Orrery) Orrery->SetRelativeRotation(FRotator(0,T*3.,0));
    for (int32 I=0;I<Embers.Num();++I)
    {
        const double A=I*2.399+T*(.034+.011*(I%4));
        Embers[I]->SetRelativeLocation(FVector(800+FMath::Cos(A)*(280+I%8*56),FMath::Sin(A)*(400+I%9*52),
            173+123*FMath::Sin(T*.29+I*7.9)+I%5*17));
    }
#if !UE_BUILD_SHIPPING
    if (bPreview && FParse::Param(FCommandLine::Get(),TEXT("SuiteFilm")))
    {
        // Four six-second camera moves for an offscreen tour of the live room.
        if (!PreviewCamera.IsValid())
        {
            PreviewCamera=GetWorld()->SpawnActor<ACameraActor>();
            if (!PreviewCamera.IsValid()) return;
            P->SetActorHiddenInGame(true);
            P->SetActorLocation(GetActorLocation()+FVector(-494,202,101),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetViewTarget(PreviewCamera.Get());
        }
        struct FShot { FVector From,To; double YawA,YawB,PitchA,PitchB,Fov; };
        const FShot Shots[]={
            {{-479,-39,128},{-156,0,171},4,0,6,4,96},
            {{114,83,137},{-345,131,164},-106,-48,0,1,86},
            {{-343,-193,129},{-282,128,152},51,22,4,3,89},
            {{295,4,165},{929,0,181},0,2,4,4,82}
        };
        const double Time=FMath::Clamp(T-2.5,0.,24.);
        const int32 Index=FMath::Min(3,int32(Time/6));
        const double Alpha=FMath::InterpEaseInOut(0.,1.,(Time-Index*6)/6.,1.35f);
        const auto& Shot=Shots[Index];
        PreviewCamera->SetActorLocationAndRotation(GetActorLocation()+FMath::Lerp(Shot.From,Shot.To,Alpha),
            FRotator(FMath::Lerp(Shot.PitchA,Shot.PitchB,Alpha),FMath::Lerp(Shot.YawA,Shot.YawB,Alpha),0));
        PreviewCamera->GetCameraComponent()->SetFieldOfView(Shot.Fov);
        if (TourIndex!=Index)
        {
            TourIndex=Index;
            if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
            UE_LOG(LogTemp,Display,TEXT("Suite: shot %d"),Index);
        }
        return;
    }
    if (bPreview && FParse::Param(FCommandLine::Get(),TEXT("SuiteTour")))
    {
        const double Marks[][5]={{-270,0,101,0,3},{-350,210,101,-40,-5},{232,18,101,-128,-4},{-334,-318,101,45,0},
            {252,-340,101,129,-3},{360,0,101,0,6},{728,0,101,3,5},{906,-259,101,26,0},
            {816,230,101,-158,3},{-90,16,101,1,46},{-130,65,101,178,-4},{0,0,101,0,0}};
        const int32 N=FMath::Min(11,int32(T/2.5));
        if (N!=TourIndex)
        {
            TourIndex=N;
            const auto& M=Marks[N];
            P->SetActorLocationAndRotation(GetActorLocation()+FVector(M[0],M[1],M[2]),FRotator(0,M[3],0),false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(FRotator(M[4],M[3],0));
            UE_LOG(LogTemp,Display,TEXT("Suite: mark %d"),N);
        }
    }
#endif
}

bool AHotelSuite::Draw(AHUD* HUD,float W,float H) const
{
    if (!IsInside()) return false;
    if (DrawEvening(HUD,W,H)) return true;
    const double Now=GetWorld()->GetTimeSeconds();
    const auto P=Guest->GetActorLocation()-GetActorLocation();
    if (Now < HintUntil || P.X < -440)
    {
        const float S=FMath::Min(W/1280.f,H/720.f);
        auto Text=[&](const FString& Line,float Y,float Size,FLinearColor Col){
            float Width,Height;
            HUD->GetTextSize(Line,Width,Height,nullptr,S*Size);
            HUD->DrawText(Line,Col,(W-Width)*.5f,Y,nullptr,S*Size);
        };
        HUD->DrawRect(FLinearColor(.006,.012,.022,.82),W/2-230*S,H-84*S,460*S,68*S);
        Text(TEXT("S I B E L I U S     /     S K Y   S U I T E"),H-75*S,1.28f,{1,.76f,.41f});
        Text(bMusic?TEXT("[L]  Mute music       [K]  Return to the hotel"):TEXT("[L]  Unmute music       [K]  Return to the hotel"),H-48*S,1.23f,{.93f,.92f,.85f});
    }
    return true;
}

void AHotelSuite::Build()
{
    // Centimetres, with the balcony to the east. The shell is assembled once per Grok visit.
    TMap<FString,UMaterialInterface*> Mats;
    TMap<FString,UInstancedStaticMeshComponent*> Batches;
    TMap<FString,UStaticMesh*> Models;
    auto Model=[&](FString Path){
        auto*& M=Models.FindOrAdd(Path);
        if (!M) M=LoadObject<UStaticMesh>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
        return M;
    };
    auto* Cube=Model(TEXT("/Engine/BasicShapes/Cube"));
    auto* Round=Model(TEXT("/Engine/BasicShapes/Cylinder"));
    auto* Ball=Model(TEXT("/Engine/BasicShapes/Sphere"));
    const auto G=TEXT("Gold"), N=TEXT("Midnight"), W=TEXT("Porcelain"), A=TEXT("Topaz"), B=TEXT("Pearl"), I=TEXT("Inlay"), V=TEXT("Teal"), F=TEXT("Stone");
    auto Material=[&](const FString& Style){
        auto*& Mat=Mats.FindOrAdd(Style);
        if (!Mat) Mat=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/SibeliusSuite/M_%s.M_%s"),*Style,*Style));
        return Mat;
    };
    auto DrawMesh=[&](UStaticMesh* M,FVector Pos,FVector Scale,FRotator R,const TCHAR* Style,USceneComponent* Parent=nullptr)->UStaticMeshComponent*
    {
        if (!M) return nullptr;
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(Parent?Parent:RootComponent.Get());
        C->SetStaticMesh(M);
        C->SetCanEverAffectNavigation(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (Style) C->SetMaterial(0,Material(Style));
        C->SetRelativeTransform(FTransform(R,Pos,Scale));
        C->RegisterComponent();
        return C;
    };
    auto Shape=[&](UStaticMesh* M,FVector P,FVector D,const TCHAR* Style,FRotator R=FRotator::ZeroRotator)
    {
        const FString Id=M->GetName()+Style;
        auto*& Set=Batches.FindOrAdd(Id);
        if (!Set)
        {
            Set=NewObject<UInstancedStaticMeshComponent>(this);
            Set->SetupAttachment(RootComponent);
            Set->SetStaticMesh(M);
            Set->SetMaterial(0,Material(Style));
            Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Set->SetCanEverAffectNavigation(false);
            Set->SetCastShadow(false);
        }
        Set->AddInstance(FTransform(R,P,D*.01));
    };
    auto Wall=[&](FVector P,FVector D,double Yaw=0.)
    {
        auto* C=NewObject<UBoxComponent>(this);
        C->SetupAttachment(RootComponent);
        C->SetBoxExtent(D*.5);
        C->SetRelativeLocationAndRotation(P,FRotator(0,Yaw,0));
        C->SetCollisionProfileName(TEXT("BlockAll"));
        C->SetCanEverAffectNavigation(false);
        C->RegisterComponent();
    };
    auto Box=[&](FVector P,FVector D,const TCHAR* M,double Yaw=0.){Shape(Cube,P,D,M,FRotator(0,Yaw,0));};
    auto Disc=[&](FVector P,double D,double Z,const TCHAR* M){Shape(Round,P,{D,D,Z},M);};
    auto Gem=[&](FVector P,double D,const TCHAR* M){Shape(Ball,P,{D,D,D},M);};
    auto Bar=[&](FVector P,FVector Q,double D,const TCHAR* M){
        Shape(Round,(P+Q)*.5,{D,D,(Q-P).Size()+.17},M,FRotationMatrix::MakeFromZ(Q-P).Rotator());
    };
    auto Circle=[&](FVector Center,FVector U,FVector Z,double Dia,const TCHAR* M,double Arc=2*PI,int Steps=64)
    {
        FVector Prev=Center+U;
        for (int J=1;J<=Steps;J++)
        {
            double Angle=Arc*J/Steps;
            FVector Next=Center+U*FMath::Cos(Angle)+Z*FMath::Sin(Angle);
            Bar(Prev,Next,Dia,M); Prev=Next;
        }
    };
    auto Prop=[&](const TCHAR* Path,FVector Floor,double Height,double Yaw=0.,const TCHAR* Style=nullptr,FVector Stretch=FVector::OneVector)
    {
        auto* M=Model(Path);
        if (!M){UE_LOG(LogTemp,Warning,TEXT("Suite: missing %s"),Path);return;}
        const auto Bounds=M->GetBoundingBox();
        const auto Size=Bounds.GetSize();
        const FRotator R(0,Yaw,0);
        const FVector Scale=Stretch*(Height/FMath::Max(.1,Size.Z));
        const FVector Pivot=Bounds.GetCenter()-FVector(0,0,Size.Z*.5);
        DrawMesh(M,Floor-R.RotateVector(Pivot*Scale),Scale,R,Style);
    };
    const FLinearColor Warm(1,.47f,.19f), Cool(.24f,.59f,1), Honey(1,.73f,.42f);
    auto Light=[&](FVector P,float Power,float Radius,FLinearColor Tint,float Source=25.f)
    {
        auto* L=NewObject<UPointLightComponent>(this);
        L->SetupAttachment(RootComponent);
        L->SetRelativeLocation(P);
        L->SetIntensityUnits(ELightUnits::Candelas);
        L->SetIntensity(Power);
        L->SetLightColor(Tint);
        L->SetSourceRadius(Source);
        L->SetSpecularScale(.28f);
        L->SetAttenuationRadius(Radius);
        L->SetCastShadows(false);
        L->RegisterComponent();
        return L;
    };
    // A view local to the room. Leave the lower map's sky and lights alone.
    auto* Sky=DrawMesh(Ball,{0,0,0},FVector(158),FRotator::ZeroRotator,TEXT("Orbit"));
    Sky->SetCastShadow(false);
    PrivateSky=Sky->CreateDynamicMaterialInstance(0);
    Sunrise=Light({465,-44,314},0,1090,FLinearColor(1,.64f,.35f),135);
    Box({-40,0,-18},{1060,1400,36},F);
    Box({759,0,-18},{545,1400,36},F);
    Wall({230,0,-21},{1600,1400,42});
    Box({-40,0,511},{1060,1400,30},N);
    Wall({-40,0,511},{1060,1400,30});
    Box({-567,0,245},{24,1400,510},N);
    Wall({-567,0,245},{24,1400,510});
    for (double S:{-1.,1.})
    {
        Box({-40,688*S,246},{1060,24,510},N);
        Wall({-40,688*S,246},{1060,24,510});
        for (double H:{10.,27.,390.,459.,490.})
        {
            Box({-40,S*672,H},{1040,9,5},G);
            Box({-551,S*338,H},{9,676,5},G);
        }
        Box({-40,S*667,464},{1040,5,2},I);
        Box({-547,S*338,464},{5,676,2},I);
        for (int K=-2;K<=2;++K)
        {
            const double X=K*201.-36;
            Box({X,674*S,205},{178,6,332},V);
            for(double J:{-1.,1.})
            {
                Box({X+J*89,669*S,205},{3,6,336},G);
                Box({X,669*S,205+J*166},{180,6,3},G);
            }
            // Inlaid lancets in the bed and salon walls.
            for (int J=0;J<3;J++)
            {
                const double R=69-J*12;
                Circle({X,669*S,250},{R,0,0},{0,0,97.-J*14},J==0?2.:1.2,G,PI,24);
                for (double D:{-1.,1.}) Box({X+D*R,669*S,155},{1.5,2,191},G);
            }
            Bar({X,666*S,173},{X,666*S,289},2,I);
            Gem({X,666*S,203},9,A);
        }
        for(double Y:{187.,395.,594.})
        {
            Box({-550,S*Y,212},{11,166,341},V);
            for(double D:{-1.,1.})
            {
                Box({-542,S*Y+D*81,212},{5,3,341},G);
                Box({-542,S*Y,212+D*170},{5,166,3},G);
            }
            Circle({-539,Y*S,212},{0,52,0},{0,0,123},2,G);
            Bar({-535,Y*S,130},{-535,Y*S,290},2,I);
        }
        Box({-540,S*44,146},{22,86,292},N);
        Box({-527,S*84,146},{8,6,292},G);
        Box({-527,S*4,146},{6,2,292},I);
        Gem({-524,S*14,119},9,G);
        Box({-41,649*S,2},{1015,3,2},G);
        Box({-40,630*S,493},{1000,4,4},I);
    }
    for(double R:{88.,97.,113.}) Circle({-534,0,290},{0,R,0},{0,0,R},R==97?4:7,R==97?I:G,PI,32);
    // The same circular compass is set into the stone and the coffer overhead.
    for(double H:{1.,492.})
    {
        const bool Ceiling=H>200;
        FVector C(-26,0,H);
        for(double R:{92.,101.,164.,182.,194.}) Circle(C,{R,0,0},{0,R,0},Ceiling?4:1.7,Ceiling && R==182?I:G);
        for(int K=0;K<32;++K)
        {
            const double T=K*PI/16;
            FVector U(FMath::Cos(T),FMath::Sin(T),0),J(-U.Y,U.X,0);
            const double R=K%4==0?159.:K%2==0?125.:86.;
            for(double D:{-1.,1.}) Bar(C+U*41+J*D*8,C+U*R,Ceiling?2.6:1.3,G);
            Disc(C+U*174, K%4==0?6:3,1.6,K%4==0?I:G);
        }
    }
    // Room-height Ionic piers and three arches overlooking the terrace.
    for(double Y:{-654.,-236.,236.,654.})
    {
        Prop(TEXT("/Game/Olympus/Column/SM/SM_Column_SM_Column_body"),{460,Y,14},364,0,nullptr,{.61,.61,1});
        Wall({460,Y,220},{74,76,440});
        for(double H:{9.,23.,365.,379.,401.,426.}) Disc({460,Y,H},H==379?104:87,13,G);
        Disc({460,Y,447},74,111,N);
        Disc({460,Y,410},89,3,I);
        Light({414,Y,70},11,320,Honey,17);
    }
    for(double Y:{-445.,0.,445.})
    {
        double Span=Y==0?236:209;
        for (int K=0;K<=9;K++)
        {
            const double R=Span-34+K*4;
            Circle({458,Y,268},{0,R,0},{0,0,158.+4*K},K==0||K==9?10.:5.,K==2?I:K>2&&K<8?N:G,PI,42);
        }
        for(int K=0;K<23;K++)
        {
            const double T=(K+.5)*PI/23;
            double YY=Y+Span*FMath::Cos(T),H=268+194*FMath::Sin(T);
            Box({458,YY,(500+H)*.5},{32,Span*PI/23*FMath::Sin(T)+1.,500-H},N);
            Gem({437,Y+(Span-19)*FMath::Cos(T),268+173*FMath::Sin(T)},K%3==2?8:4,G);
        }
        Shape(Ball,{440,Y,427},{21,21,51},G);
        Gem({428,Y,417},14,B);
    }

    // Bed alcove, pleated curtains and paired lamps.
    Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Bed_A1"),{-40,-509,0},125,0);
    // A brass and lacquer footboard picks up the pattern in the walls.
    Box({-40,-366,38},{226,11,58},N);
    for (double H:{11.,64.}) Box({-40,-365,H},{230,14,4},G);
    for(int J=-2;J<=2;J++)
    {
        const double X=-40+42*J;
        Circle({X,-359,38},{18,0,0},{0,0,18},1.2,G,2*PI,24);
        Gem({X,-358,38},4,I);
    }
    Wall({-40,-507,36},{258,296,72});
    Prop(TEXT("/Game/MagicianLabatory/Source/Props/Carpet2/SM_Carpet2"),{-40,-407,1.6},4.1,90);
    for(double S:{-1.,1.})
    {
        double X=-40+S*204;
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_BedTable_A1/SM_BedTable_A1"),{X,-601,0},66,90);
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Lamp_C1"),{X,-599,66},49);
        Light({X,-572,110},18,255,Warm,10);
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Curtains_A1"),{X,-505,2},361,90,V,{.48,1,1});
        for(double Y:{-644.,-349.})
        {
            Disc({X,Y,187},9,374,G);
            for(double H:{14.,108.,341.,365.}) Disc({X,Y,H},16,11,G);
            Gem({X,Y,388},19,A);
        }
        Box({X,-497,373},{15,314,13},G);
        Box({-40,-497+148*S,373},{411,14,13},G);
        Box({-40,-497+148*S,365},{405,5,2},I);
    }
    Light({-34,-342,292},75,542,Honey,88);
    // Lounge. Two cups and a model boat from the waterfront.
    Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Sofa_A1/SM_Sofa_A3"),{-35,566,1},96,180);
    Wall({-35,563,36},{285,133,72});
    Prop(TEXT("/Game/MagicianLabatory/Source/Props/Carpet/SM_Carpet"),{-32,402,1},4.4,90);
    for(double S:{-1.,1.})
    {
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Chair_B1"),{-34+S*215,337,1},100,S>0?65:-65);
        Wall({-34+S*215,337,41},{85,85,82});
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Lamp_A1"),{-35+S*235,580,0},187);
        Light({-35+S*235,553,151},28,325,Warm);
    }
    Disc({-36,376,24},46,48,G);
    Disc({-36,376,49},133,5,G);
    Disc({-36,376,52},130,3,F);
    Wall({-36,376,26},{103,103,52});
    for(double S:{-1.,1.})
    {
        Disc({-36+S*39,369,54},22,1,W);
        Prop(TEXT("/Game/RestaurantScene/Meshes/SM_CoffeMug"),{-36+S*39,369,54},12,S*68);
    }
    Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Ship_A1"),{-36,398,54},31);
    Light({-32,387,220},59,404,Honey);
    for(double S:{-1.,1.})
    {
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_HousePlant_A1"),{-456,S*540,0},224,113*S);
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_HousePlant_A1"),{327,S*570,0},187,25*S);
        Light({-392,S*521,70},12,295,Honey);
        Light({315,S*544,70},11,296,Cool);
        Light({-396,S*174,209},34,366,Warm);
        Prop(TEXT("/Game/ElvenArchitecture/Meshes/SM_PL_Lantern3"),{-438,S*181,176},77);
        Bar({-438,S*181,253},{-438,S*181,493},2,G);
        Gem({-438,S*181,219},24,A);
    }
    // The window lamp from Luna, or a blue globe with the harbor playing below the floor.
    Disc({405,-330,49},38,98,N);
    Disc({405,-330,98},72,5,G);
    if (!bTide)
    {
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Lamp_C1"),{405,-330,101},63);
        WindowLight=Light({396,-309,142},23,246,Warm);
        LampGlow=DrawMesh(Ball,{405,-330,143},FVector(.27),FRotator::ZeroRotator,A);
    }
    else
    {
        Prop(TEXT("/Game/HouseFurniture/Meshes/SM_Globe_A1"),{405,-330,101},56);
        Light({396,-306,141},34,213,Cool);
    }
    Wall({405,-330,65},{55,55,130});
    // Rotating brass orrery. Individual prisms carry little points of fire.
    Orrery=NewObject<USceneComponent>(this);
    Orrery->SetupAttachment(RootComponent);
    Orrery->SetRelativeLocation({-26,0,365});
    Orrery->RegisterComponent();
    Bar({-26,0,365},{-26,0,497},5,G);
    Prop(TEXT("/Game/Olympus/Chandellier/SM/SM_Chandellier_SM_Chandellier_body"),{-26,0,322},118);
    for(int J=0;J<24;++J)
    {
        const double T=J*PI/12;
        FVector Offset(104*FMath::Cos(T),104*FMath::Sin(T),17*FMath::Sin(T*3.));
        DrawMesh(Ball,Offset,{.076,.076,.215},FRotator::ZeroRotator,J%3==0?B:A,Orrery)->SetCastShadow(false);
        DrawMesh(Round,Offset+FVector(0,0,(122-Offset.Z)/2),{.008,.008,(122-Offset.Z)*.01},FRotator::ZeroRotator,G,Orrery)->SetCastShadow(false);
    }
    Circle({-26,0,485},{105,0,0},{0,105,0},5,G);
    ChandelierLight=Light({-26,0,311},179,730,Honey,55);
    Light({310,0,246},86,596,Cool,81);
    // Open balcony with a continuous physical guard. Brass lozenges between balusters.
    auto Rail=[&](FVector From,FVector To,int Count)
    {
        auto Axis=To-From;
        const double Len=Axis.Size();
        const double Yaw=Axis.Rotation().Yaw;
        const FVector Center=(From+To)*.5;
        Wall(Center+FVector(0,0,192),{Len+15,25,384},Yaw);
        Box(Center+FVector(0,0,8),{Len,25,16},N,Yaw);
        for(double H:{17.,89.,99.}) Box(Center+FVector(0,0,H),{Len,14,H==99?7.:3.},G,Yaw);
        Box(Center+FVector(0,0,94),{Len,10,3},I,Yaw);
        const FVector Span=Axis/Count;
        for(int K=0;K<=Count;K++)
        {
            const FVector P=From+Span*K;
            Disc(P+FVector(0,0,55),K%3?4:10,90,G);
            if (K%3==0)
            {
                Disc(P+FVector(0,0,103),17,5,G);
                Gem(P+FVector(0,0,111),13,A);
            }
            if (K==Count) break;
            for(double D:{.07,.93})
            {
                Bar(P+Span*D+FVector(0,0,53),P+Span*.5+FVector(0,0,86),2.4,G);
                Bar(P+Span*D+FVector(0,0,53),P+Span*.5+FVector(0,0,19),2.4,G);
            }
            Gem(P+Span*.5+FVector(0,0,53),8,B);
        }
    };
    Rail({1010,-666,0},{1010,666,0},24);
    for(double S:{-1.,1.})
    {
        Rail({461,S*666,0},{1010,S*666,0},9);
        const FVector Pot(863,530*S,0);
        Disc(Pot+FVector(0,0,28),134,56,N);
        Disc(Pot+FVector(0,0,55),146,8,G);
        Wall(Pot+FVector(0,0,45),{128,128,90});
        Prop(TEXT("/Game/ElvenArchitecture/Meshes/SM_PL_GoldenTree"),Pot+FVector(0,0,44),389,52*S);
        Light(Pot+FVector(-40,-75*S,96),71,412,Warm,33);
        for(int K=0;K<3;K++)
        {
            FVector Pos(553+K*61,(561+13*K)*S,0);
            Prop(TEXT("/Game/HouseFurniture/Meshes/SM_HousePlant_A1"),Pos,118+K*19,65*K);
        }
        Light({656,507*S,47},11,287,Cool);
        Prop(TEXT("/Game/ElvenArchitecture/Meshes/SM_PL_Lantern3"),{985,302*S,5},127,27*S);
        Light({955,302*S,78},12,203,Warm);
        // Satellite spires give the outlook depth over the rim of the terrace.
        Prop(TEXT("/Game/ElvenArchitecture/Meshes/SM_big_ElvenCompPart_Tower1"),{3860,2780*S,-3440},S>0?3420:3560,128*S);
        Light({3450,2380*S,-314},615,1450,Honey,88);
        // Gilded observatories below the terrace.
        const double Heights[]={-365,15,-118,135,369};
        FVector LastBase=FVector::ZeroVector;
        for(int J=0;J<5;++J)
        {
            const double X=5210+200*(J%3);
            const double Y=S*(960+J*690+86*FMath::Sin(J+S));
            const double H=-370+Heights[J]+S*94;
            const double R=126+32*(J%3);
            const FVector Base(X,Y,-1070+S*90);
            if(J)
            {
                const FVector Side=Base-LastBase;
                // A suspended promenade over the lower district, and its arch of lamps.
                for(int L=0;L<=20;++L)
                {
                    double U=L/20.;
                    const FVector Top=LastBase+U*Side;
                    const FVector Foot=Top-FVector(0,0,115.+1190.*(U-.5)*(U-.5));
                    Bar(Top,Top+Side/20.,65,N);
                    Bar(Top+FVector(0,0,29),Top+Side/20.+FVector(0,0,29),11,I);
                    if (L%2==0) Bar(Top,Foot,14,G);
                    if (L<20) Bar(Foot,LastBase+(U+.05)*Side-FVector(0,0,115.+1190.*(U-.45)*(U-.45)),21,I);
                }
            }
            LastBase=Base;
            for(int Step=0;Step<4;Step++)
            {
                const double Z=-1315-265*Step;
                Disc({X,Y,Z-240},R*(2.65+Step*.57),482,N);
                Disc({X,Y,Z},R*(2.68+Step*.57),14,I);
            }
            Disc({X,Y,H-1190},2.*R,2380,N);
            for(int K=0;K<7;++K)
            {
                const double Z=H-188*K;
                Disc({X,Y,Z},2.28*R,23,G);
                Disc({X,Y,Z-17},2.16*R,9,I);
                for(int Q=0;Q<10;++Q)
                {
                    const double Angle=1.7+Q*.32;
                    if((K+J*Q+J+Q*3)%7)
                        Box({X+R*FMath::Cos(Angle),Y+R*FMath::Sin(Angle),Z-104},{8,18,72},(Q+K)%6?I:B,FMath::RadiansToDegrees(Angle));
                }
            }
            Shape(Ball,{X,Y,H},{2.*R,2.*R,2.43*R},V);
            for(int K=0;K<5;++K)
                Disc({X,Y,H+R*.225*K},2*R*FMath::Sqrt(1.-K*K*.034),7,G);
            Disc({X,Y,H+1.6*R},10,1.3*R,G);
            for(int Pillar=0;Pillar<9;Pillar++)
            {
                const double Rad=1.55+Pillar*.4;
                FVector Start(X+(R+9)*FMath::Cos(Rad),Y+(R+9)*FMath::Sin(Rad),H);
                Bar(Start,Start-FVector(0,0,1210),12,G);
                Bar(Start,{X,Y,H+1.67*R},6,G);
            }
            Gem({X,Y,H+2.2*R},26,A);
        }
    }
    Disc({681,312,42},15,84,G);
    Disc({681,312,85},91,5,G);
    Disc({681,312,88},88,2,N);
    Wall({681,312,45},{70,70,90});
    Prop(TEXT("/Game/RestaurantScene/Meshes/SM_Winebottle_2"),{681,327,89},34);
    for(double S:{-1.,1.})
    {
        FVector P(681+S*22,303,89);
        Disc(P,7,1,G);
        Disc(P+FVector(0,0,6),1,12,G);
        Shape(Ball,P+FVector(0,0,15),{10,10,12},G);
    }
    for(int K=0;K<3;K++)
    {
        const double H=12.+7*K;
        Disc({666.+K*9,282,89+H*.5},7,H,W);
        Shape(Ball,{666.+K*9,282,91+H},{2,2,5},A);
    }
    Candles=Light({679,277,128},8,153,Warm,4);
    Light({749,0,362},141,804,Cool,136);
    for(int K=0;K<50;K++)
    {
        auto* Spark=DrawMesh(Ball,FVector::ZeroVector,FVector(.009+.004*(K%3)),FRotator::ZeroRotator,K%4?A:B);
        Spark->SetCastShadow(false);
        Embers.Add(Spark);
    }
    for(auto& Pair:Batches) Pair.Value->RegisterComponent();
}

