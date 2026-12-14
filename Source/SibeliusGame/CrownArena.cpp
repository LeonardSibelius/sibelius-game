#include "CrownArena.h"
#include "ForestHouseEntrance.h"
#include "ForestSignpost.h"
#include "TravelTransitionSubsystem.h"
#include "WrestlingMat.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace Crown
{
	const FName Arrival(TEXT("FromCrown"));
	const FName Level(TEXT("L_CrownArena"));
	const FTransform Site(FRotator(0,89.2,0),FVector(14388,22865,-885));
	bool Inside(const UWorld* W)
	{
		return W && FName(*UWorld::RemovePIEPrefix(W->GetMapName())) == Level;
	}
	FTransform Outside()
	{
		return FTransform(FRotator(0,-90.8,0),Site.TransformPosition({1750,0,108}));
	}
	FString ForestHint(const FVector& Player)
	{
		if (Player.X<5500 && Player.Y>27500)
		{
			const FVector D=Player-FVector(5049,29549,-1250);
			if (D.Size2D()<1900 && FVector::DotProduct(D,FVector(-.551,-.835,0))>380)
				return TEXT("[E] Eclipse   /   Turn left at the road for Crown Arena");
			return TEXT("Eclipse on the left   /   Crown Arena beyond");
		}
		const FVector V=Site.InverseTransformPosition(Player);
		if (FMath::Abs(V.Y)<1250 && V.X>250 && V.X<2350)
			return TEXT("[E] Crown Arena   /   Turn right at the road for the house");
		if (Player.X<15000 && Player.Y>21650)
			return TEXT("Crown Arena on the right   /   Stay on the road for the house");
		return TEXT("Follow the path to the house. [E] at its door goes inside.");
	}
	FActorSpawnParameters Spawn()
	{
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return P;
	}
}

ACrownVenue::ACrownVenue()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("CrownRoot")));
}

void ACrownVenue::ClearSite()
{
	const FBox Area=FBox::BuildAABB(Crown::Site.TransformPosition({3400,0,0}),{3300,3600,3000});
	for(TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Comps(*It);
		for(auto* C:Comps)
		{
			if(!C || !C->Bounds.GetBox().Intersect(Area)) continue;
			TArray<int32> Cut;
			for(int I:C->GetInstancesOverlappingBox(Area,true))
			{
				FTransform T;
				if(!C->GetInstanceTransform(I,T,true)) continue;
				const FVector V=Crown::Site.InverseTransformPosition(T.GetLocation());
				if ((V-FVector(4350,0,0)).Size2D()<2520 ||
					(V.X>245 && V.X<2600 && FMath::Abs(V.Y)<(V.X<1450?760:1350))) Cut.Add(I);
			}
			if(Cut.Num()) C->RemoveInstances(Cut);
		}
	}
}

void ACrownVenue::BeginPlay()
{
	Super::BeginPlay();
	if(Crown::Inside(GetWorld()))
	{
		BuildStadium();
		return;
	}
	ClearSite();
	BuildEntrance();
	const FVector Entrance=Crown::Site.TransformPosition({2084,0,149});
	const FVector Corner=Crown::Site.TransformPosition({270,738,-153});
	auto Post=[this](FVector P){return GetWorld()->SpawnActor<AForestSignpost>(AForestSignpost::StaticClass(),P,FRotator::ZeroRotator,Crown::Spawn());};
	if(auto* P=Post(Corner))
	{
		P->AddArm(FText::FromString(TEXT("CROWN ARENA")),Entrance);
		P->AddArm(FText::FromString(TEXT("SIBELIUS HOUSE")),FVector(16600,22500,-1100));
	}
	if(auto* P=Post({9254,26042,-1126})) P->AddArm(FText::FromString(TEXT("CROWN ARENA  65 m")), Corner);
	UE_LOG(LogTemp,Display,TEXT("Arena: forest entrance %s"),*Entrance.ToString());
}

FText ACrownVenue::GetInteractionPrompt_Implementation() const
{
	return NSLOCTEXT("Crown","Enter","[E] Enter Crown Arena");
}
void ACrownVenue::Interact_Implementation(AActor* Interactor)
{
	if(AForestHouseEntrance::IsForest(GetWorld())) UTravelTransitionSubsystem::Travel(this,Crown::Level);
}

TStatId UCrownArenaSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCrownArenaSubsystem,STATGROUP_Tickables);
}

void UCrownArenaSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if(!World.IsGameWorld()) return;
	const auto P=Crown::Spawn();
	if(AForestHouseEntrance::IsForest(&World))
		World.SpawnActor<ACrownVenue>(ACrownVenue::StaticClass(),Crown::Site,P);
	if(!Crown::Inside(&World)) return;
	World.SpawnActor<ACrownVenue>(ACrownVenue::StaticClass(),FTransform::Identity,P);
	Ring=World.SpawnActor<AWrestlingMat>(AWrestlingMat::StaticClass(),FTransform::Identity,P);
	Rig=World.SpawnActor<ACameraActor>(ACameraActor::StaticClass(),FTransform::Identity,P);
	if(!Ring || !Rig) return;
	Ring->bChosen=true;
	Ring->StartSoon(.35f);
	Bell=LoadObject<USoundWave>(nullptr,TEXT("/Game/Maps/Crown/RingBell.RingBell"));
	Ovation=LoadObject<USoundWave>(nullptr,TEXT("/Game/Maps/Crown/Ovation.Ovation"));
	if(auto* Song=LoadObject<USoundWave>(nullptr,TEXT("/Game/Maps/Crown/TheCrown.TheCrown")))
		Music=UGameplayStatics::SpawnSound2D(&World,Song,.55f);
	if(Music) UE_LOG(LogTemp,Display,TEXT("Arena: music playing %d, bell and crowd loaded %d"),Music->IsPlaying(),Bell && Ovation);
	bArena=true;
}

void UCrownArenaSubsystem::Sound(USoundWave* S,float Gain)
{
	if(S) UGameplayStatics::PlaySound2D(this,S,Gain);
}

void UCrownArenaSubsystem::Ringside(APlayerController* PC)
{
	bInBout=false;
	PC->GetPawn()->SetActorLocationAndRotation({-920,0,101},FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
	PC->SetIgnoreLookInput(true);
	PC->SetIgnoreMoveInput(true);
	PC->SetViewTarget(Rig);
	if(Ring->Sign) Ring->Sign->SetVisibility(false);
	if(Music) Music->AdjustVolume(.5f,.55f);
	UE_LOG(LogTemp,Display,TEXT("Arena: ringside"));
}

void UCrownArenaSubsystem::Choose(int32 Direction)
{
	const int32 N=Ring->NumAgents();
	Featured=(Featured+Direction+N)%N;
	for (int I=0;I<3;++I) Ring->Lineup[I]=(Featured+I)%N;
	Ring->StartMatch();
	Sound(Bell,.31f);
	UE_LOG(LogTemp,Display,TEXT("Arena: selected %s"),*Ring->W[0].Name);
}

void UCrownArenaSubsystem::CameraMove(float Dt)
{
	const float Intro=1.f-FMath::SmoothStep(0.f,4.7f,Age);
	// Pull out at the beginning of the run, before the wrestler leaves the floor.
	const bool Launch=Ring->Current.Kit.bTower;
	const float Room=Launch?.55f:Ring->Current.Kit.Lead?.18f:0.f;
	Wide=FMath::FInterpTo(Wide,bWide?1.f:Room,Dt,Launch?5.f:3.f);
	const float Rise=FMath::Max(Intro,Wide);
	FVector Target(0,0,102);
	if(Ring->Phase==AWrestlingMat::EPhase::Match)
	{
		auto* A=Ring->MatchBody(0);
		auto* B=Ring->MatchBody(1);
		if(A && B)
		{
			Target=(A->GetBoneLocation(TEXT("pelvis"))+B->GetBoneLocation(TEXT("pelvis")))*.5;
			Target.Z=Launch?163.:FMath::Clamp(Target.Z+12.,51.,142.);
			Target=Target.GetClampedToMaxSize(320);
		}
	}
	Focus=FMath::VInterpTo(Focus,Target,Dt,5.f);
	const double Angle=.22*FMath::Sin(Age*.39)*(1.-Intro);
	const FVector Aim=Focus*(1.-Rise)+FVector(0,0,143+84.*Intro)*Rise;
	const FVector Eye=FVector(-FMath::Cos(Angle),-FMath::Sin(Angle),0)*(404.+627.*Rise)
		+FVector(Aim.X,Aim.Y,Aim.Z+18.+20.*Intro+354.*Wide*(1.-Intro)+72.*FMath::Sin(UE_PI*Intro));
	Rig->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
	auto* Lens=Rig->GetCameraComponent();
	Lens->SetFieldOfView(55.f+22.f*Rise);
	auto& PP=Lens->PostProcessSettings;
	PP.bOverride_DepthOfFieldFocalDistance=true;
	PP.DepthOfFieldFocalDistance=(Eye-Aim).Size();
	PP.bOverride_DepthOfFieldFstop=true;
	PP.DepthOfFieldFstop=1.5f+2.f*Rise;
	PP.bOverride_DepthOfFieldSensorWidth=true;
	PP.DepthOfFieldSensorWidth=64.f;
}

void UCrownArenaSubsystem::Leave()
{
	if(bLeaving || !bArena) return;
	bLeaving=true;
	if(Ring->bPlayerBout) Ring->EndPlayerBout();
	if(Music) Music->FadeOut(.25f,0);
	UE_LOG(LogTemp,Display,TEXT("Arena: returning to forest"));
	UTravelTransitionSubsystem::Travel(this,AForestHouseEntrance::ForestLevel,Crown::Arrival);
}

void UCrownArenaSubsystem::Tick(float Dt)
{
	auto* PC=GetWorld()->GetFirstPlayerController();
	if(!PC || !PC->GetPawn() || !IsValid(Ring) || !IsValid(Rig)) return;
	if(!bStarted)
	{
		bStarted=true;
		Ringside(PC);
		Sound(Bell,.45f);
		Sound(Ovation,.48f);
	}
	Age+=Dt;
	if(Ring->ImpactAge<LastImpact && Age-LastCheer>2.3f)
	{
		Sound(Ovation,.32f);
		LastCheer=Age;
	}
	LastImpact=Ring->ImpactAge;
	if(PC->WasInputKeyJustPressed(EKeys::H)) bPanel=!bPanel;
	if(bInBout)
	{
		if(Ring->GloryAge<LastGlory)
		{
			if(Ring->Glory>0)
			{
				++Mine;
				if(!Defeated.Contains(Featured))
				{
					Defeated.Add(Featured);
					CelebrateUntil=Age+4;
					UE_LOG(LogTemp,Display,TEXT("Arena: Crown progress %d/%d"),Defeated.Num(),Ring->NumAgents());
				}
			}
			else ++Theirs;
			Sound(Bell,.6f);
			Sound(Ovation,.75f);
			UE_LOG(LogTemp,Display,TEXT("Arena: score %d to %d"),Mine,Theirs);
		}
		LastGlory=Ring->GloryAge;
		if(Ring->bPlayerBout && PC->WasInputKeyJustPressed(EKeys::E)) Ring->EndPlayerBout();
		if(!Ring->bPlayerBout) Ringside(PC);
		else return;
	}
	if(PC->WasInputKeyJustPressed(EKeys::K))
	{
		bMoveMenu=!bMoveMenu;
		bPanel=true;
		Cursor=Ring->PlayerChoice<0?Ring->PlayerDraw:Ring->PlayerChoice;
	}
	if(!bPanel) bMoveMenu=false;
	if(bMoveMenu)
	{
		const int N=Ring->KitSize(), Rows=(N+3)/4;
		const int Jump=(PC->WasInputKeyJustPressed(EKeys::Right)?Rows:0)-(PC->WasInputKeyJustPressed(EKeys::Left)?Rows:0)
			+(PC->WasInputKeyJustPressed(EKeys::Down)?1:0)-(PC->WasInputKeyJustPressed(EKeys::Up)?1:0);
		Cursor=(Cursor+Jump+N)%N;
		const bool Reset=PC->WasInputKeyJustPressed(EKeys::BackSpace);
		const bool Enter=PC->WasInputKeyJustPressed(EKeys::Enter);
		const bool Fight=PC->WasInputKeyJustPressed(EKeys::X);
		if((Enter || Fight || Reset) && Ring->Phase==AWrestlingMat::EPhase::Match)
		{
			Ring->PlayerChoice=Ring->WatchChoice=Reset?INDEX_NONE:Cursor;
			bMoveMenu=false;
			if(Enter)
			{
				Ring->Steps.Reset();
				Ring->bStepLive=false;
				Ring->Exchange=0;
				Sound(Bell,.36f);
			}
		}
		if(!Fight || bMoveMenu) { CameraMove(Dt); return; }
	}
	if(PC->WasInputKeyJustPressed(EKeys::C)) bWide=!bWide;
	// Ringside preview. Choose the next move with the same selection used by X.
	const int32 Dir=(PC->WasInputKeyJustPressed(EKeys::Up)?1:0)-(PC->WasInputKeyJustPressed(EKeys::Down)?1:0);
	if(Dir)
	{
		const int32 Size=Ring->KitSize();
		const int32 Old=Ring->PlayerChoice<0?Ring->PlayerDraw:Ring->PlayerChoice;
		Ring->PlayerChoice=(Old+Dir+Size)%Size;
		Ring->WatchChoice=Ring->PlayerChoice;
	}
	if(PC->WasInputKeyJustPressed(EKeys::BackSpace))
		Ring->PlayerChoice=Ring->WatchChoice=INDEX_NONE;
	CameraMove(Dt);
	if(Ring->Phase!=AWrestlingMat::EPhase::Match) return;
	if(PC->WasInputKeyJustPressed(EKeys::Right)) Choose(1);
	else if(PC->WasInputKeyJustPressed(EKeys::Left)) Choose(-1);
	else if(PC->WasInputKeyJustPressed(EKeys::X))
	{
		PC->SetViewTarget(PC->GetPawn());
		PC->SetIgnoreLookInput(false);
		PC->SetIgnoreMoveInput(false);
		Ring->BeginPlayerBout(0);
		if(!Ring->bPlayerBout) { Ringside(PC); return; }

		bInBout=true;
		CelebrateUntil=0;
		Mine=Theirs=0;
		LastGlory=0;
		Sound(Bell,.58f);
		if(Music) Music->AdjustVolume(.4f,.23f);
		UE_LOG(LogTemp,Display,TEXT("Arena: player vs %s"),*Ring->W[0].Name);
	}
}

void UCrownArenaSubsystem::Draw(AHUD* HUD,float W,float H) const
{
	if(!bStarted || !bPanel || bLeaving || !Ring) return;
	const float S=FMath::Min(W/1440.f,H/810.f), M=.5f*W;
	const FLinearColor Gold(1,.67f,.22f), Ivory(1,.965f,.91f), Dark(.006f,.007f,.023f,.87f);
	auto Label=[&](const FString& Text,float X,float Y,float Size,FLinearColor Tint)
	{
		float Width=0,Height=0;
		HUD->GetTextSize(Text,Width,Height,nullptr,Size*S);
		HUD->DrawText(Text,Tint,X-Width/2,Y-Height/2,nullptr,Size*S);
	};
	if(bMoveMenu)
	{
		const int Size=Ring->KitSize(), Rows=(Size+3)/4;
		const float Top=H*.5f-297*S;
		HUD->DrawRect(Dark,M-587*S,Top,1174*S,594*S);
		HUD->DrawRect(Gold,M-587*S,Top,1174*S,3*S);
		Label(TEXT("C R O W N    /    M O V E S"),M,Top+42*S,1.85f,Gold);
		for(int I=0;I<Size;++I)
		{
			const float X=M+(I/Rows-1.5f)*280*S, Y=Top+(100+39*(I%Rows))*S;
			if(I==Cursor) HUD->DrawRect(Gold,X-134*S,Y-18*S,268*S,36*S);
			Label(Ring->KitName(I),X,Y,1.46f,I==Cursor?FLinearColor::Black:Ivory);
		}
		Label(TEXT("Arrows   Select       Enter   Watch       X   Wrestle       Backspace   Auto       K   Close"),M,Top+554*S,1.46f,Gold);
		return;
	}
	const int N=Ring->NumAgents();
	const bool Champion=Defeated.Num()==N;
	const bool Auto=Ring->PlayerChoice<0;
	const int Next=Auto?Ring->PlayerDraw:Ring->PlayerChoice;
	const FString Selected=(Auto?FString(TEXT("Auto   /   ")):FString())+Ring->KitName(Next);
	if(bInBout)
	{
		const bool Moving=Ring->Hold==AWrestlingMat::EHold::Moves;
		HUD->DrawRect(Dark,30*S,20*S,385*S,70*S);
		Label(Moving?Ring->KitName(Ring->ActiveMove).ToUpper():Selected,222*S,41*S,1.62f,Gold);
		Label(Moving?TEXT("Next    /    ")+Selected:FString(TEXT("Left / Right    Choose      Down    Auto")),222*S,70*S,1.25f,Ivory);
		if(Age<CelebrateUntil)
		{
			HUD->DrawRect(Dark,M-224*S,60*S,448*S,45*S);
			Label(Champion?FString(TEXT("C R O W N    C H A M P I O N")):
				FString::Printf(TEXT("PIN WON     /     %d OF %d"),Defeated.Num(),N),M,81*S,1.74f,Gold);
		}
		HUD->DrawRect(Dark,M-224*S,20*S,448*S,40*S);
		Label(FString::Printf(TEXT("YOU   %d    /    %d   %s     |     E   Ringside"),Mine,Theirs,*Ring->W[0].Name.ToUpper()),M,40*S,1.42f,Gold);
		return;
	}
	HUD->DrawRect(Dark,38*S,35*S,307*S,73*S);
	HUD->DrawRect(Gold,38*S,35*S,4*S,73*S);
	Label(TEXT("C R O W N    /    A R E N A"),192*S,56*S,1.26f,Gold);
	if(Ring->Phase==AWrestlingMat::EPhase::Match)
	{
		Label(Ring->W[0].Name.ToUpper()+TEXT("   vs   ")+Ring->W[1].Name.ToUpper(),192*S,84*S,1.85f,Ivory);
		const float Y=H-61*S;
		HUD->DrawRect(Dark,M-319*S,Y-83*S,638*S,45*S);
		Label(TEXT("K   Move list     |     Up / Down     ")+Selected,M,Y-61*S,1.37f,Ivory);
		if(Ring->ActiveMove>=0)
		{
			HUD->DrawRect(Dark,38*S,108*S,307*S,33*S);
			Label(Ring->KitName(Ring->ActiveMove).ToUpper(),192*S,124*S,1.26f,Gold);
		}
		const float X=W-191*S;
		HUD->DrawRect(Dark,X-154*S,35*S,308*S,73*S);
		Label(Champion?FString(TEXT("CROWN CHAMPION")):FString::Printf(TEXT("PIN ALL FIVE     /     %d OF %d"),Defeated.Num(),N),X,56*S,1.27f,Gold);
		for(int I=0;I<N;++I)
		{
			FString Name, Ignored;
			Ring->AgentInfo(I,Name,Ignored);
			const float At=X+(I-(N-1)*.5f)*55*S;
			Label(Name,At,83*S,1.22f,Defeated.Contains(I)?Gold:Ivory);
			if(Defeated.Contains(I)) HUD->DrawRect(Gold,At-20*S,97*S,40*S,3*S);
			if(I==Featured) HUD->DrawRect(FLinearColor(.1f,.65f,1),At-17*S,69*S,34*S,2*S);
		}
		HUD->DrawRect(Dark,M-519*S,Y-31*S,1038*S,62*S);
		HUD->DrawRect(Gold,M-181*S,Y-31*S,286*S,62*S);
		Label(TEXT("Left / Right     Opponent"),M-350*S,Y,1.47f,Ivory);
		Label(TEXT("X    WRESTLE  ")+Ring->W[0].Name.ToUpper(),M-38*S,Y,1.64f,FLinearColor(.02f,.01f,.03f));
		Label(TEXT("C   Camera      H   Hide      Home   Forest"),M+312*S,Y,1.4f,Ivory);
	}
	else Label(TEXT("RINGSIDE"),192*S,84*S,1.65f,Ivory);
}
