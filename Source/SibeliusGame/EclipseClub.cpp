#include "EclipseClub.h"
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
    return Eclipse::InClub(GetWorld()) ? NSLOCTEXT("Eclipse","Exit","[E] Return to the forest path")
                                        : NSLOCTEXT("Eclipse","Enter","[E] Enter Eclipse");
}
void AEclipseDoor::Interact_Implementation(AActor* Interactor)
{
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
    for(TActorIterator<AActor> It(&World);It;++It)
    {
        if(!It->ActorHasTag(TEXT("ClubBeam"))) continue;
        Beams.Add(*It);
        FVector Head=It->GetActorLocation();
        Head.Z=808;
        Heads.Add(Head);
    }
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
    UE_LOG(LogTemp,Display,TEXT("CLUB: dance %d %s"),CurrentDance+1,*Title);
}

void UEclipseClubSubsystem::Music(float Volume)
{
    bStarted=true;
    if(USoundWave* Track=LoadObject<USoundWave>(nullptr,TEXT("/Game/Maps/Eclipse/FirstLight.FirstLight")))
    {
        Audio=UGameplayStatics::SpawnSound2D(this,Track,Volume);
        if(bOutside && Audio.IsValid())
        {
            Audio->SetLowPassFilterEnabled(true);
            Audio->SetLowPassFilterFrequency(610);
        }
        UE_LOG(LogTemp,Display,TEXT("CLUB: track %.1f seconds loop %d audio %d"),Track->Duration,int32(Track->bLooping),int32(Audio.IsValid()));
    }
}

void UEclipseClubSubsystem::Tick(float DeltaTime)
{
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->GetPawn() || UGameplayStatics::IsGamePaused(this)) return;
    if(bOutside)
    {
        const float V=FMath::Clamp(1.f-float(FVector::Dist(PC->GetPawn()->GetActorLocation(),Eclipse::Door))/3400.f,0.f,1.f);
        if(!bStarted && V>.02f) Music(.01f);
        if(Audio.IsValid()) Audio->SetVolumeMultiplier(.32f*V*V);
        if(V==0 && bStarted)
        {
            if(Audio.IsValid()) Audio->Stop();
            Audio.Reset();
            bStarted=false;
        }
        return;
    }
    if(!bInside) return;
    if(!bStarted) Music(.75f);
    else Clock+=DeltaTime;
    if(PC->WasInputKeyJustPressed(EKeys::PageDown)) SetDance(CurrentDance+1);
    if(PC->WasInputKeyJustPressed(EKeys::PageUp)) SetDance(CurrentDance-1);
    if(PC->WasInputKeyJustPressed(EKeys::H)) bPanel=!bPanel;
    PlayBeat(PC);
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
            From+.5*Down,FVector(2.25,Down.Size()/100.,1)));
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
    if(!bPanel) return;
    const float S=FMath::Clamp(W/1440.f,.55f,2.25f);
    const FLinearColor Gold(1,.69f,.27f), White(1,.94f,.87f), Dark(.008f,.005f,.025f,.86f);
    auto Label=[&](const FString& Text,float X,float Y,float Size,FLinearColor Tint)
    {
        float Width=0,Height=0;
        HUD->GetTextSize(Text,Width,Height,nullptr,Size*S);
        HUD->DrawText(Text,Tint,X-Width/2,Y-Height/2,nullptr,Size*S);
    };
    const float Mid=W*.5f;
    const float Y=H-51*S;
    if(Next<0)
    {
        HUD->DrawRect(Dark,Mid-385*S,Y-33*S,770*S,66*S);
        const FString Heading=FirstBeat>0 ? FString::Printf(TEXT("Score %d / 3200    |    Best %d    |    %s"),Points,Best,*Title)
            : FString::Printf(TEXT("E C L I P S E     /     %02d of %02d     /     %s"),CurrentDance+1,Dances,*Title);
        Label(Heading,Mid,Y-13*S,1.33f,Gold);
        Label(TEXT("PgUp / PgDn   Dance      K   Play the beat      H   Hide      Home   Forest"),Mid,Y+13*S,1.22f,White);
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


