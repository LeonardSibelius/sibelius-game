#include "EclipseClub.h"
#include "EclipseMix.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "ForestEvening.h"
#include "DancerAgentComponent.h"
#include "ForestHouseEntrance.h"
#include "ForestSignpost.h"
#include "TravelTransitionSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace Eclipse
{
    static constexpr const TCHAR* Files[] = {
        TEXT("low-tide-lantern"), TEXT("cobalt-hallway"), TEXT("ember-lounge"),
        TEXT("slow-burn-signal"), TEXT("driftwood-telegraph"), TEXT("FirstLight")};
    static constexpr const TCHAR* Tracks[] = {
        TEXT("Low Tide Lantern"), TEXT("Cobalt Hallway"), TEXT("Ember Lounge"),
        TEXT("Slow Burn Signal"), TEXT("Driftwood Telegraph"), TEXT("First Light")};
    static_assert(UE_ARRAY_COUNT(Files)==FEclipseMix::Count && UE_ARRAY_COUNT(Tracks)==FEclipseMix::Count);
    const FName ReturnTag(TEXT("FromEclipse"));
    const FName Club(TEXT("L_Eclipse"));
    const FTransform Site(FRotator(0,-123.43,0),FVector(5049,29549,-1250));
    const FVector Door = Site.TransformPosition(FVector(1520,0,142));
    bool InClub(const UWorld* World)
    {
        return World && FName(*UWorld::RemovePIEPrefix(World->GetMapName())) == Club;
    }
    FTransform ReturnSpot()
    {
        return FTransform(FRotator(0,56.57,0),Site.TransformPosition(FVector(1310,0,107)));
    }
    static FActorSpawnParameters Transient()
    {
        FActorSpawnParameters P;
        P.ObjectFlags |= RF_Transient;
        P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        return P;
    }
    constexpr int32 Length=32;
    constexpr float Beat=.5f;
    static bool IsK(int32 Index) { return TEXT("KLKLKKLLKLKLLKLKKLLKKLKLLKLKKLKL")[Index%Length]=='K'; }
}

AEclipseDoor::AEclipseDoor()
{
    auto* Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Door"));
    RootComponent=Trigger;
    Trigger->SetBoxExtent(FVector(35,230,141));
    Trigger->SetCollisionProfileName(TEXT("NoCollision"));
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
}
FText AEclipseDoor::GetInteractionPrompt_Implementation() const
{
    if(bBooth)
    {
        auto* Club=GetWorld()->GetSubsystem<UEclipseClubSubsystem>();
        return Club && Club->BoothOpen()? FText::GetEmpty(): NSLOCTEXT("Eclipse","Deck","[E] DJ booth");
    }
    return Eclipse::InClub(GetWorld()) ? NSLOCTEXT("Eclipse","Exit","[E] Return to the forest path")
                                        : NSLOCTEXT("Eclipse","Enter","[E] Enter Eclipse");
}
void AEclipseDoor::Interact_Implementation(AActor* Interactor)
{
    if(bBooth)
    {
        if(auto* Club=GetWorld()->GetSubsystem<UEclipseClubSubsystem>()) Club->ToggleBooth();
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("CLUB: door used on %s"),*GetWorld()->GetMapName());
    if(Eclipse::InClub(GetWorld())) UTravelTransitionSubsystem::Travel(this,AForestHouseEntrance::ForestLevel,Eclipse::ReturnTag);
    else UTravelTransitionSubsystem::Travel(this,Eclipse::Club);
}

TStatId UEclipseClubSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UEclipseClubSubsystem,STATGROUP_Tickables);
}

void UEclipseClubSubsystem::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if(!World.IsGameWorld()) return;
    bInside=Eclipse::InClub(&World);
    bOutside=AForestHouseEntrance::IsForest(&World);
    if(!World.GetGameInstance()) return;
    Radio=World.GetGameInstance()->GetSubsystem<UEclipseRadio>();
    if(!Radio) { bInside=bOutside=false; return; }
    if(!bInside && !bOutside) Radio->Stop();
    if(bInside) Stage(World);
    if(bOutside)
    {
        Grove(World);
        World.SpawnActor<AForestEvening>(AForestEvening::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Eclipse::Transient());
    }
}

void UEclipseClubSubsystem::Grove(UWorld& World)
{
    bool bOK=false;
    ULevelStreamingDynamic* Stream=ULevelStreamingDynamic::LoadLevelInstance(&World,TEXT("/Game/Maps/Eclipse/L_EclipseGrove"),
        Eclipse::Site.GetLocation(),Eclipse::Site.Rotator(),bOK);
    if(!bOK || !Stream)
    {
        UE_LOG(LogTemp,Error,TEXT("CLUB: forest pavilion missing"));
        Radio->Stop();
        bOutside=false;
        return;
    }
    Stream->bShouldBlockOnLoad=true;
    // Clear only vegetation rooted in the pavilion footprint, on this run of the game.
    // Road spline, terrain, original forest file and all other destinations stay intact.
    int32 Removed=0;
    const FBox Area=FBox::BuildAABB(Eclipse::Site.TransformPosition(FVector(2250,0,0)),FVector(3700,3700,3000));
    for(TActorIterator<AActor> It(&World);It;++It)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Comps(*It);
        for(auto* C:Comps)
        {
            if(!C || !C->Bounds.GetBox().Intersect(Area)) continue;
            TArray<int32> ToClear;
            for(int32 I:C->GetInstancesOverlappingBox(Area,true))
            {
                FTransform T;
                if(!C->GetInstanceTransform(I,T,true)) continue;
                const FVector V=Eclipse::Site.InverseTransformPosition(T.GetLocation());
                if((V.X>870 && V.X<4500 && FMath::Abs(V.Y)<1750) ||
                    (V.X>260 && V.X<=870 && FMath::Abs(V.Y)<815)) ToClear.Add(I);
            }
            if(ToClear.Num() && C->RemoveInstances(ToClear)) Removed+=ToClear.Num();
        }
    }
    const auto P=Eclipse::Transient();
    World.SpawnActor<AEclipseDoor>(AEclipseDoor::StaticClass(),Eclipse::Door,Eclipse::Site.Rotator(),P);
    const FVector Turn=Eclipse::Site.TransformPosition(FVector(252,-585,-127));
    if(auto* Post=World.SpawnActor<AForestSignpost>(AForestSignpost::StaticClass(),Turn,FRotator::ZeroRotator,P))
    {
        Post->AddArm(FText::FromString(TEXT("ECLIPSE")), Eclipse::Door);
        Post->AddArm(FText::FromString(TEXT("CROWN ARENA")),FVector(6900,28490,-1270));
    }
    if(auto* Post=World.SpawnActor<AForestSignpost>(AForestSignpost::StaticClass(),FVector(542,32660,-1350),FRotator::ZeroRotator,P))
        Post->AddArm(FText::FromString(TEXT("ECLIPSE  55 m")),Turn);
    UE_LOG(LogTemp,Display,TEXT("CLUB: grove clearing %d instances, entry %s"),Removed,*Eclipse::Door.ToString());
}

void UEclipseClubSubsystem::Stage(UWorld& World)
{
    const auto P=Eclipse::Transient();
    World.SpawnActor<AEclipseDoor>(AEclipseDoor::StaticClass(),FVector(-1453,0,142),FRotator::ZeroRotator,P);
    if(auto* Console=World.SpawnActor<AEclipseDoor>(AEclipseDoor::StaticClass(),FVector(944,0,200),FRotator::ZeroRotator,P))
        Console->bBooth=true;
    struct FRole {const TCHAR* Path; FVector At; double Facing;};
    const FRole Roles[] = {
        {TEXT("/Game/MetaHumans/MHC_IslaRowan/BP_MHC_IslaRowan.BP_MHC_IslaRowan_C"),FVector(40,0,6),180},
        {TEXT("/Game/MetaHumans/MHC_Elise/BP_MHC_Elise.BP_MHC_Elise_C"),FVector(338,-348,6),162},
        {TEXT("/Game/MetaHumans/MHC_Aisling/BP_MHC_Aisling.BP_MHC_Aisling_C"),FVector(338,348,6),198},
        {TEXT("/Game/MetaHumans/MHC_NyraSolmere/BP_MHC_NyraSolmere.BP_MHC_NyraSolmere_C"),FVector(1260,0,286),180}
    };
    for(const FRole& Role:Roles)
    {
        UClass* Class=LoadClass<AActor>(nullptr,Role.Path);
        AActor* Player=Class ? World.SpawnActor<AActor>(Class,Role.At,FRotator::ZeroRotator,P) : nullptr;
        if(!Player) continue;
        Player->SetActorEnableCollision(false);
        TInlineComponentArray<USkeletalMeshComponent*> Meshes(Player);
        USkeletalMeshComponent* Body=Meshes.Num()?Meshes[0]:nullptr;
        for(auto* M:Meshes) if(M && M->GetName().Contains(TEXT("Body"))) {Body=M;break;}
        if(!Body) continue;
        Player->SetActorRotation(FRotator(0,Role.Facing-90-Body->GetRelativeRotation().Yaw,0));
        CastMeshes.Add(Body);
    }
    // One instance per effect, shared across all its mesh sections.
    TMap<FString,UMaterialInstanceDynamic*> Effects;
    for(TActorIterator<AActor> It(&World);It;++It)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
        for(auto* Part:Parts)
        {
            for(int32 Slot=0;Slot<Part->GetNumMaterials();++Slot)
            {
                auto* Base=Part->GetMaterial(Slot);
                if(!Base || !Base->GetPathName().StartsWith(TEXT("/Game/Maps/Eclipse/M_"))) continue;
                const FString Name=Base->GetName();
                if(Name!=TEXT("M_Video") && Name!=TEXT("M_Floor") && Name!=TEXT("M_Pulse")
                    && Name!=TEXT("M_Beam") && Name!=TEXT("M_PinkBeam")) continue;
                auto*& FX=Effects.FindOrAdd(Name);
                if(!FX)
                {
                    const FString Path=FString::Printf(TEXT("/Game/Maps/Eclipse/Deck/%s.%s"),*Name,*Name);
                    if(auto* Parent=LoadObject<UMaterialInterface>(nullptr,*Path))
                    {
                        FX=UMaterialInstanceDynamic::Create(Parent,this);
                        Lights.Add(FX);
                    }
                }
                if(FX) Part->SetMaterial(Slot,FX);
            }
        }
        if(!It->ActorHasTag(TEXT("ClubBeam"))) continue;
        Beams.Add(*It);
        FVector Head=It->GetActorLocation();
        Head.Z=808;
        Heads.Add(Head);
    }
    UE_LOG(LogTemp,Display,TEXT("DJ: %d clock materials"),Lights.Num());
    SetDance(31); // House opens the show.
    UE_LOG(LogTemp,Display,TEXT("CLUB: %d performers %d beams %d dances"),CastMeshes.Num(),Beams.Num(),Dances);
}

void UEclipseClubSubsystem::SetDance(int32 Desired)
{
    const auto& Library=GetDefault<UDancerAgentComponent>()->Dances;
    Dances=Library.Num();
    if(!Dances) return;
    CurrentDance=(Desired+Dances)%Dances;
    if(!Library[CurrentDance]) return;
    Title=UDancerAgentComponent::DanceDisplayName(Library[CurrentDance]);
    for(int32 I=0;I<CastMeshes.Num();++I)
    {
        if(auto* M=CastMeshes[I].Get())
        {
            UAnimSequence* Clip=Library[I==3 ? 24%Dances : CurrentDance];
            if(!Clip) continue;
            M->PlayAnimation(Clip,true);
            M->AnimationData.AnimToPlay=Clip;
            const float Duration=Clip->GetPlayLength();
            // Fit whole phrases to the nearest count without changing their character.
            M->SetPlayRate(FMath::Clamp(Duration/FMath::Max(.5f,FMath::RoundToFloat(Duration*2.f)*.5f),.91f,1.09f));
        }
    }
    SyncDancers(true);
    UE_LOG(LogTemp,Display,TEXT("CLUB: dance %d %s"),CurrentDance+1,*Title);
}

void UEclipseRadio::Stop()
{
    if(IsValid(Player)) Player->Stop();
    Player=nullptr;
    Mix.Reset();
}

void UEclipseRadio::Deinitialize()
{
    Stop();
    Super::Deinitialize();
}

static bool LoadEclipseMusic(FEclipseMix& State)
{
    TArray<uint8> Bytes;
    for(int32 I=0; I<FEclipseMix::Count; ++I)
    {
        const FString Path=FPaths::ProjectContentDir()/TEXT("Data/EclipseDJ")/(FString(Eclipse::Files[I])+TEXT(".wav"));
        // Exactly the canonical stereo PCM header produced by mix.py (48 kHz / 16 bit).
        if(!FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num()!=44+4*FEclipseMix::Loop ||
            FMemory::Memcmp(Bytes.GetData(),"RIFF",4) ||
            FMemory::Memcmp(Bytes.GetData()+8,"WAVEfmt \x10\0\0\0\1\0\2\0\x80\xbb\0\0\0\xee\2\0\4\0\x10\0data",32))
        {
            UE_LOG(LogTemp,Warning,TEXT("DJ: missing or invalid %s, using original score"),*Path);
            return false;
        }
        State.Masters[I].resize(2*FEclipseMix::Loop);
        FMemory::Memcpy(State.Masters[I].data(),Bytes.GetData()+44,Bytes.Num()-44);
    }
    return true;
}

void UEclipseClubSubsystem::Music(float Volume)
{
    bStarted=true;
    if(!Radio->Mix && !IsValid(Radio->Player))
    {
        auto State=MakeShared<FEclipseMix,ESPMode::ThreadSafe>();
        if(LoadEclipseMusic(*State))
        {
            Radio->Mix=State;
            auto* Wave=NewObject<USoundWaveProcedural>(Radio);
            Wave->SetSampleRate(FEclipseMix::Rate);
            Wave->NumChannels=2;
            Wave->Duration=INDEFINITELY_LOOPING_DURATION;
            Wave->SoundGroup=SOUNDGROUP_Music;
            Wave->bLooping=false;
            Wave->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
            Wave->OnSoundWaveProceduralUnderflow.BindLambda([State](USoundWaveProcedural* W,int32 Samples)
            {
                TArray<int16,TInlineAllocator<4096>> Block;
                const int32 Frames=(Samples+1)/2;
                Block.SetNumUninitialized(2*Frames);
                State->Render(Block.GetData(),Frames);
                W->QueueAudio(reinterpret_cast<const uint8*>(Block.GetData()),Block.Num()*sizeof(int16));
            });
            Radio->Player=UGameplayStatics::SpawnSound2D(this,Wave,Volume,1,0,nullptr,true,true);
        }
        else if(auto* Score=LoadObject<USoundWave>(nullptr,TEXT("/Game/Maps/Eclipse/FirstLight.FirstLight")))
            Radio->Player=UGameplayStatics::SpawnSound2D(this,Score,Volume,1,0,nullptr,true,true);
    }
    if(IsValid(Radio->Player))
    {
        Radio->Player->SetLowPassFilterEnabled(bOutside);
        Radio->Player->SetVolumeMultiplier(Volume);
    }
    UE_LOG(LogTemp,Display,TEXT("DJ: %s audio %d at %.3fs"),bInside?TEXT("club"):TEXT("grove"),
        int32(IsValid(Radio->Player)),Radio->Mix?double(Radio->Mix->Frames.load())/FEclipseMix::Rate:0.);
}

void UEclipseClubSubsystem::SyncDancers(bool Reset)
{
    for(auto& Body:CastMeshes)
    {
        USkeletalMeshComponent* M=Body.Get();
        if(!M) continue;
        auto* Clip=Cast<UAnimSequence>(M->AnimationData.AnimToPlay);
        if(!Clip || Clip->GetPlayLength()<=0) continue;
        const float Period=Clip->GetPlayLength();
        const float Phase=FMath::Fmod(Clock*M->GetPlayRate(),Period);
        const float Error=FMath::Abs(M->GetPosition()-Phase);
        if(Reset || FMath::Min(Error,Period-Error)>.09f) M->SetPosition(Phase,false);
    }
}

void UEclipseClubSubsystem::ToggleBooth()
{
    if(!bInside || Next>=0 || !Radio || !Radio->Mix) return;
    bMenu=!bMenu;
    Selection=Radio->Mix->Live.load();
    UE_LOG(LogTemp,Display,TEXT("DJ: booth %s"),bMenu?TEXT("open"):TEXT("closed"));
}

void UEclipseClubSubsystem::DeckInput(APlayerController* PC)
{
    if(PC->WasInputKeyJustPressed(EKeys::B)) ToggleBooth();
    if(!bMenu) return;
    if(PC->WasInputKeyJustPressed(EKeys::Up)) Selection=(Selection+FEclipseMix::Count-1)%FEclipseMix::Count;
    if(PC->WasInputKeyJustPressed(EKeys::Down)) Selection=(Selection+1)%FEclipseMix::Count;
    if(PC->WasInputKeyJustPressed(EKeys::BackSpace)) bMenu=false;
    if(PC->WasInputKeyJustPressed(EKeys::Enter))
    {
        Radio->Mix->Request.store(Selection);
        UE_LOG(LogTemp,Display,TEXT("DJ: requested %s"),Eclipse::Tracks[Selection]);
        bMenu=false;
    }
}

void UEclipseClubSubsystem::Tick(float DeltaTime)
{
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!Radio || !PC || !PC->GetPawn() || UGameplayStatics::IsGamePaused(this)) return;
    const float V=bOutside ? FMath::Clamp(1.f-float(FVector::Dist(PC->GetPawn()->GetActorLocation(),Eclipse::Door))/3400.f,0.f,1.f):1.f;
    if(bOutside && V<=.02f)
    {
        if(bStarted || Radio->Mix || Radio->Player) Radio->Stop();
        bStarted=false;
        return;
    }
    const float Gain=bOutside?.56f*V*FMath::Sqrt(V):.75f;
    if(!bStarted) Music(Gain);
    FEclipseMix* State=Radio->Mix.Get();
    Clock+=DeltaTime;
    if(State)
    {
        // Simulate the same bar boundaries in no-audio mode. Never advance a real
        // stream here, even if the device is paused or temporarily starved.
        if(!Radio->Player) State->Render(nullptr,FMath::RoundToInt(DeltaTime*FEclipseMix::Rate));
        const float Time=float(double(State->Frames.load())/FEclipseMix::Rate);
        const float Delta=Time-Clock;
        Clock=FMath::Abs(Delta)>.10f?Time:Clock+Delta*.20f;
        const int32 Live=State->Live.load(), Blend=State->Blend.load();
        if(Live!=LastLive || Blend!=LastBlend)
        {
            LastLive=Live;
            LastBlend=Blend;
            UE_LOG(LogTemp,Display,TEXT("DJ: %.3f live %s mix %d"),Time,Eclipse::Tracks[Live],Blend);
        }
    }
    if(bOutside)
    {
        if(IsValid(Radio->Player))
        {
            Radio->Player->SetVolumeMultiplier(Gain);
            Radio->Player->SetLowPassFilterFrequency(110.f+640.f*V*V);
        }
        if(FMath::Abs(V-LastDistanceGain)>.20f)
        {
            UE_LOG(LogTemp,Display,TEXT("DJ: outdoor gain %.3f filter %.0fHz"),Gain,110.f+640.f*V*V);
            LastDistanceGain=V;
        }
        return;
    }

    for(auto& FX:Lights) if(FX) FX->SetScalarParameterValue(TEXT("MixTime"),Clock);
    const int32 Bar=FMath::FloorToInt(Clock/2.f);
    if(Bar!=BarIndex)
    {
        SyncDancers(BarIndex<0);
        BarIndex=Bar;
    }
    DeckInput(PC);
    if(!bMenu)
    {
        if(PC->WasInputKeyJustPressed(EKeys::PageDown)) SetDance(CurrentDance+1);
        if(PC->WasInputKeyJustPressed(EKeys::PageUp)) SetDance(CurrentDance-1);
        if(PC->WasInputKeyJustPressed(EKeys::H)) bPanel=!bPanel;
        PlayBeat(PC);
    }

    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye,Look);
    for(int32 I=0; I<Beams.Num(); ++I)
    {
        AActor* Shaft=Beams[I].Get();
        if(!Shaft) continue;
        const FVector From=Heads[I];
        const float Phase=Clock*UE_PI*.25f+float(From.Y)*.002f;
        const FVector Down(130+420*FMath::Cos(Phase)-From.X, .73*From.Y+383*FMath::Sin(Phase*2)-From.Y,-790);
        const FVector Width=FVector::CrossProduct(Down,Eye-From).GetSafeNormal();
        Shaft->SetActorTransform(FTransform(FRotationMatrix::MakeFromYX(Down,Width).Rotator(),
            From+.5*Down,FVector(2.05+.42*FMath::Square(1.f-FMath::Fmod(Clock,.5f)*2.f),Down.Size()/100.,1)));
    }
}

void UEclipseClubSubsystem::PlayBeat(APlayerController* PC)
{
    using namespace Eclipse;
    const bool K=PC->WasInputKeyJustPressed(EKeys::K);
    const bool L=PC->WasInputKeyJustPressed(EKeys::L);
    if(Next<0)
    {
        if(K)
        {
            bPanel=true;
            FirstBeat=FMath::CeilToFloat(Clock/2.f)*2.f+2.f;
            Points=Chain=Next=0;
            Feedback=TEXT("Match K or L at the gold line");
            FeedbackUntil=FirstBeat;
            UE_LOG(LogTemp,Display,TEXT("CLUB: round starts %.2f"),FirstBeat);
        }
        return;
    }
    const float Gap=Clock-(FirstBeat+Next*Beat);
    if(Gap<-.19f || (Gap<.19f && !K && !L)) return;
    if(FMath::Abs(Gap)<=.19f && K!=L && IsK(Next)==K)
    {
        const bool Perfect=FMath::Abs(Gap)<.083f;
        Points+=Perfect?100:60;
        ++Chain;
        Feedback=Perfect?TEXT("Perfect"):TEXT("Good");
    }
    else
    {
        Chain=0;
        Feedback=TEXT("Miss");
    }
    FeedbackUntil=Clock+.36f;
    if(++Next>=Length)
    {
        Best=FMath::Max(Points,Best);
        Next=-1;
        UE_LOG(LogTemp,Display,TEXT("CLUB: score %d"),Points);
    }
}

void UEclipseClubSubsystem::DrawClub(AHUD* HUD,float W,float H) const
{
    using namespace Eclipse;
    if(!bPanel && !bMenu) return;
    const float S=FMath::Clamp(FMath::Min(W/1440.f,H/810.f),.36f,2.25f);
    const FLinearColor Gold(1,.69f,.27f), White(1,.94f,.87f), Dark(.008f,.005f,.025f,.86f);
    auto Label=[&](const FString& Text,float X,float Y,float Size,FLinearColor Tint)
    {
        float Width=0,Height=0;
        HUD->GetTextSize(Text,Width,Height,nullptr,Size*S);
        HUD->DrawText(Text,Tint,X-Width/2,Y-Height/2,nullptr,Size*S);
    };
    const float Mid=W*.5f;
    const float Y=H-51*S;
const FEclipseMix* State=Radio?Radio->Mix.Get():nullptr;
    const int32 Live=State?State->Live.load():5;
    const int32 Incoming=State?State->Blend.load():-1;
    const int32 Pending=State?State->Pending.load():-1;
    const FLinearColor Ice(.17f,.88f,1.f), Rose(1.f,.13f,.36f);
    if(bMenu && State)
    {
        const float X=W-460*S, Top=H*.5f-218*S;
        auto Box=[&](float A,float B,float Width,float Height,FLinearColor Tint)
        { HUD->DrawRect(Tint,X+A*S,Top+B*S,Width*S,Height*S); };
        auto TextAt=[&](const FString& Text,float A,float B,float Size,FLinearColor Tint)
        { HUD->DrawText(Text,Tint,X+A*S,Top+B*S,nullptr,Size*S); };
        Box(0,0,420,436,FLinearColor(.005f,.004f,.019f,.95f));
        Box(0,0,260,3,Rose);
        Box(260,0,160,3,Ice);
        TextAt(TEXT("E C L I P S E    /    DJ BOOTH"),23,18,1.35f,Gold);
        TextAt(TEXT("120 BPM"),327,20,1.14f,Ice);
        TextAt(TEXT("DEEP HOUSE"),23,51,2.22f,White);
        for(int32 I=0;I<14;++I)
        {
            const float Height=4+22*FMath::Square(.5f+.5f*FMath::Cos(Clock*12.56637f-I*.65f));
            Box(290+8*I,78-Height,5,Height,I<9?Rose:Ice);
        }
        for(int32 I=0;I<FEclipseMix::Count;++I)
        {
            const float Row=100+I*44;
            if(I==Selection)
            {
                Box(14,Row,392,41,FLinearColor(.19f,.024f,.10f,.88f));
                Box(14,Row,4,41,Rose);
            }
            TextAt(FString::Printf(TEXT("%02d"),I+1),28,Row+11,1.25f,I==Selection?Gold:Ice);
            TextAt(Tracks[I],68,Row+9,1.52f,White);
            if(I==Incoming || I==Pending || I==Live)
                TextAt(I==Incoming?TEXT("MIXING"):I==Pending?TEXT("CUED"):TEXT("LIVE"),331,Row+12,1.09f,Gold);
        }
        Box(22,375,376,2,FLinearColor(.1f,.07f,.15f));
        Box(22,375,376*FMath::Clamp((Clock-float(State->Start.load())/FEclipseMix::Rate)/64.f,0.f,1.f),2,Ice);
        Label(TEXT("Up / Down   Select     Enter   Cue     B   Close"),X+210*S,Top+405*S,1.14f,White);
        return;
    }
    if(Next<0)
    {
        HUD->DrawRect(Dark,Mid-433*S,Y-35*S,866*S,70*S);
        const FString Song=Incoming>=0 ? FString::Printf(TEXT("%s   >   %s"),Tracks[Live],Tracks[Incoming])
            : Pending>=0 ? FString::Printf(TEXT("%s     /     Cued   %s"),Tracks[Live],Tracks[Pending]) : FString(Tracks[Live]);
        const FString Details=FirstBeat>0 ? FString::Printf(TEXT("Score %d     Best %d"),Points,Best)
            : FString::Printf(TEXT("Dance %02d    %s"),CurrentDance+1,*Title);
        Label(Song+TEXT("       /       ")+Details,Mid,Y-14*S,1.32f,Gold);
        const FString Menu=State?TEXT("B   DJ booth       "):TEXT("");
        Label(Menu+TEXT("PgUp / PgDn   Dance       K   Play the beat       H   Hide       Home   Forest"),Mid,Y+13*S,1.17f,White);
        if(Incoming>=0) HUD->DrawRect(Ice,Mid-433*S,Y-35*S,866*S*State->Progress.load(),2*S);
        return;
    }

    HUD->DrawRect(Dark,Mid-338*S,Y-63*S,676*S,95*S);
    Label(FString::Printf(TEXT("%04d     /     %d in a row     /     %s"),Points,Chain,Clock<FeedbackUntil ? *Feedback:TEXT("Eclipse")),Mid,Y-41*S,1.36f,Gold);
    const float Target=Mid-205*S;
    HUD->DrawRect(Gold,Target-2*S,Y-21*S,4*S,44*S);
    for(int32 I=Next;I<Length;++I)
    {
        const float Seconds=FirstBeat+I*Beat-Clock;
        if(Seconds>2.42f) break;
        const float X=Target+Seconds*208*S;
        const bool Left=IsK(I);
        HUD->DrawRect(Left?FLinearColor(.018f,.35f,.67f):FLinearColor(.75f,.024f,.19f),X-17*S,Y-17*S,34*S,34*S);
        Label(Left ? TEXT("K"):TEXT("L"),X,Y,1.65f,White);
    }
}


