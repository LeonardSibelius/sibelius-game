#include "WrestlingMat.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CrownMoves
{
	constexpr double TowerHeight=148.3; // demo floor and platform elevations are 236.6 and 384.9
	const TCHAR* const Names[]={
		TEXT("Power bomb"), TEXT("DDT"), TEXT("Frog splash"), TEXT("Spear tackle"),
		TEXT("Choke slam"), TEXT("Boston crab"), TEXT("Stunner"), TEXT("Suplex"),
		TEXT("Behind scoop slam"), TEXT("Headlock flip"), TEXT("Elbow drop"),
		TEXT("Front flip splash"), TEXT("Flying leg drop"), TEXT("Flying kick I"), TEXT("Flying kick II"),
		TEXT("Kick I"),TEXT("Kick II"),TEXT("Kick III"),TEXT("Kick IV"),TEXT("Leg drop"),
		TEXT("Low kick I"),TEXT("Low kick II"),TEXT("Low punch I"),TEXT("Low punch II"),TEXT("Low punch III"),
		TEXT("Punch I"),TEXT("Punch II"),TEXT("Punch III"),TEXT("Punch IV"),TEXT("Punch V"),TEXT("Punch VI"),
		TEXT("Hip throw"),TEXT("Low scoop slam"),TEXT("Underarm flip toss"),TEXT("Headscissors"),
		TEXT("Flip throw"),TEXT("Back control"),TEXT("Corner feint"),TEXT("Crab combination"),
		TEXT("Hold reversal"),TEXT("Crowd favourite"),TEXT("Showtime"),TEXT("Footwork"),TEXT("Victory jump")
	};
	struct FStrike { const TCHAR* Name; float Span; float Cue; };
	// Approximate reach in cm and first contact in seconds, sampled from the source assets.
	const FStrike Strikes[]={
		{TEXT("Kick01"),159,.46f},{TEXT("Kick02"),87,.41f},{TEXT("Kick03"),108,.41f},{TEXT("Kick04"),130,.43f},
		{TEXT("LegDrop01"),105,.65f},{TEXT("Low_Kick01"),137,.43f},{TEXT("Low_Kick02"),125,.43f},
		{TEXT("Low_Punch01"),99,.46f},{TEXT("Low_Punch02"),80,.37f},{TEXT("Low_Punch03"),102,.34f},
		{TEXT("Punch01"),123,.42f},{TEXT("Punch02"),97,.42f},{TEXT("Punch03"),89,.42f},
		{TEXT("Punch04"),151,.57f},{TEXT("Punch05"),151,.64f},{TEXT("Punch06"),98,.43f}
	};
	FTransform Pose(FVector P, FVector F)
	{
		return FTransform(FRotator(0,F.Rotation().Yaw-90,0),P);
	}
	FTransform Root(const UAnimSequence* A, bool bEnd)
	{
		FTransform T=FTransform::Identity;
		if(A) A->GetBoneTransform(T,FSkeletonPoseBoneIndex(0),FAnimExtractContext(bEnd?double(A->GetPlayLength()):0.),false);
		return T;
	}
}

int32 AWrestlingMat::KitSize() const { return UE_ARRAY_COUNT(CrownMoves::Names); }
FString AWrestlingMat::KitName(int32 Index) const
{
	return Index>=0 && Index<KitSize()?CrownMoves::Names[Index]:TEXT("Auto");
}

int32 AWrestlingMat::DrawKitMove(bool bPlayer)
{
	int32& Cursor=bPlayer?PlayerDraw:NextKit;
	const int32 Choice=bPlayer?PlayerChoice:WatchChoice;
	const int32 Draw=Choice==INDEX_NONE?Cursor:Choice;
	// Begin with the new headliners. Then mix the strikes and throws.
	if(Choice==INDEX_NONE) Cursor=(Cursor+1)%KitSize();
	ActiveMove=Draw;
	UE_LOG(LogTemp,Display,TEXT("Kit: %s %d %s"),bPlayer?TEXT("bout"):TEXT("match"),Draw,*KitName(Draw));
	return Draw;
}

TArray<AWrestlingMat::FKitBeat> AWrestlingMat::KitSequence(int32 Index,FVector KitAxis)
{
	using namespace CrownMoves;
	TArray<FKitBeat> Out;
	const FVector O=MatTop();
	const FVector F=KitAxis.GetSafeNormal2D(UE_SMALL_NUMBER,GetActorForwardVector());
	const FVector Side=FVector::CrossProduct(FVector::UpVector,F);
	auto Solo=[this](const FString& Code)->UAnimSequence*
	{
		FString Folder,Rest;
		Code.Split(TEXT("_"),&Folder,&Rest);
		return Clip(*(TEXT("Wrestling_")+Folder),TEXT("Wrestling_")+Code);
	};
	auto Pair=[&](const TCHAR* Key,bool Continue=false)
	{
		const int32 Row=PairingRowOf(Key);
		check(Row!=INDEX_NONE);
		const FString Prefix=FString(TEXT("Paired_"))+Key;
		FKitBeat Motion;
		Motion.Lead=Solo(Prefix+TEXT("_Att"));
		Motion.Other=Solo(Prefix+TEXT("_Vic"));
		Motion.LeadAt=Pose(O,F);
		if(Continue && Out.Num())
		{
			const FKitBeat& Prev=Out.Last();
			Motion.LeadAt=Root(Motion.Lead,false).Inverse()*Root(Prev.Lead,true)*Prev.LeadAt;
		}
		Motion.OtherAt=PairedBody(Row,true,Motion.LeadAt);
		if(!Continue)
		{
			// Frame the whole travel of the pair on the mat, including long run-ups.
			FBox Path(ForceInit);
			for(bool bEnd:{false,true})
			{
				Path+=(Root(Motion.Lead,bEnd)*Motion.LeadAt).GetLocation();
				Path+=(Root(Motion.Other,bEnd)*Motion.OtherAt).GetLocation();
			}
			FVector Offset=O-Path.GetCenter();
			Offset.Z=0;
			Motion.LeadAt.AddToTranslation(Offset);
			Motion.OtherAt.AddToTranslation(Offset);
		}
		Out.Add(Motion);
	};
	auto Single=[&](UAnimSequence* A,UAnimSequence* B,FVector At,FVector Dir,FVector There,FVector Look,float Delay=0.f)->FKitBeat&
	{
		FKitBeat& Step=Out.AddDefaulted_GetRef();
		Step.Lead=A;
		Step.Other=B;
		Step.LeadAt=Pose(At,Dir);
		Step.OtherAt=Pose(There,Look);
		Step.Delay=Delay;
		return Step;
	};
	auto Idle=[&](){return Clip(TEXT("Wrestling_Idle"),TEXT("Wrestling_Idle02"));};
	auto Back=[&](){return Solo(TEXT("LayOnBack_Idle"));};
	auto Drop=[&]()
	{
		Pair(TEXT("HipThrow"));
		FKitBeat& S=Out.Last();
		FVector Delta=O-(Root(S.Other,true)*S.OtherAt).GetLocation();
		Delta.Z=0;
		S.LeadAt.AddToTranslation(Delta);
		S.OtherAt.AddToTranslation(Delta);
	};
	auto Crab=[&](bool Full)
	{
		Drop();
		FKitBeat& Fall=Out.Last();
		const FTransform Target=Root(Fall.Other,true)*Fall.OtherAt;
		if(Full) Pair(TEXT("BostonCrab_FullSequence"));
		else Pair(TEXT("BostonCrab_Start"));
		FKitBeat& Grab=Out.Last();
		Grab.OtherAt=Root(Grab.Other,false).Inverse()*Target;
		Grab.LeadAt=PairedBody(PairingRowOf(TEXT("BostonCrab_Start")),false,Grab.OtherAt);
		if(!Full)
		{
			Pair(TEXT("BostonCrab_Loop"),true);
			Pair(TEXT("BostonCrab_End"),true);
		}
		// Both versions end face down. Recover before going into a new cover.
		FTransform Down=Root(Out.Last().Other,true)*Out.Last().OtherAt;
		for(int I=0;I<2;++I)
		{
			const FString Code=I==0?FString(TEXT("LayOnStomach_Idle")):
				FString::Printf(TEXT("LayOnStomach_HitReact%02d"),Full?2:1);
			auto& S=Single(I==0?Idle():Solo(TEXT("Attack_LegDrop01")),Solo(Code),
				Down.GetLocation()-Side*96,Side,O,F,I==0?0.f:.65f);
			S.OtherAt=Down;
			if(!I) S.Duration=.35f;
		}
		auto& Rise=Single(Idle(),Solo(FString::Printf(TEXT("LayOnStomach_GetUp%02d"),Rng.RandRange(1,3))),
			Down.GetLocation()-Side*120,Side,O,F);
		Rise.OtherAt=Down;
		Pair(TEXT("LowScoopSlam"));
	};
	const bool bDive=Index==2 || (Index>=10 && Index<=14) || Index==37;
	if(bDive)
	{
		Drop();
		const FVector Corner=O-F*265.;
		const FVector High=Corner+FVector(0,0,TowerHeight);
		const bool Kick=Index==13 || Index==14;
		const FVector Landing=(Kick || Index==37)?O:O-F*40;
		const FVector Facing=(Kick || Index==37)?-F:Side;
		auto Mark=[&](FKitBeat& S, bool Up=false)
		{
			S.Corner=Corner;
			S.bTower=true;
			S.bHigh=Up;
		};
		auto& Run=Single(Solo(TEXT("Walk_Fast_Forward")),Back(),O-F*20,-F,Landing,Facing);
		Run.Duration=.56f;
		Mark(Run);
		auto& Climb=Single(Solo(Index%2?TEXT("Turnbuckle_Climb"):TEXT("Turnbuckle_ClimbQuick")),Back(),Corner+F*106,-F,Landing,Facing);
		Mark(Climb);
		auto& BalanceStep=Single(Solo(TEXT("Turnbuckle_Idle")),Back(),High,F,Landing,Facing);
		BalanceStep.Duration=.65f;
		Mark(BalanceStep,true);
		if(Index==37)
		{
			Mark(Single(Solo(TEXT("Turnbuckle_JumpDown")),Back(),High,F,O,-F),true);
			Single(Solo(TEXT("Attack_LegDrop01")),Solo(TEXT("LayOnBack_HitReact04")),O-F*103,F,O,-F,.62f);
		}
		else
		{
			const TCHAR* Dive[]={TEXT("FrogSplash"),TEXT("ElbowDrop"),TEXT("FrontFlipSplash"),TEXT("LegDrop"),TEXT("Kick01"),TEXT("Kick02")};
			const int N=Index==2?0:Index-9;
			const float Contact[]={1.23f,1.08f,1.54f,1.04f,1.07f,1.f};
			const bool Standing=N>=4;
			if(Standing)
			{
				// The defender gets back up during the climb to meet the flying kick.
				Out[2].Other=Solo(TEXT("LayOnBack_GetUp03"));
				Out[3].Other=Idle();
			}
			auto* Reaction=Solo(Standing?FString::Printf(TEXT("HitReaction_%02d"),N):
				FString::Printf(TEXT("LayOnBack_HitReact%02d"),1+N));
			auto& Fly=Single(Solo(FString(TEXT("Turnbuckle_Attack_"))+Dive[N]),Reaction,High,F,
				O-F*(Standing?13.:40.),Standing?-F:Side,Contact[N]);
			Mark(Fly,true);
			if(Standing) Pair(TEXT("Underarm_FlipToss"));
		}
	}
	else if(Index>=15 && Index<=30)
	{
		const auto& Strike=Strikes[Index-15];
		const bool Ground=Index==19;
		if(Ground) Drop();
		auto* React=Solo(Ground?FString(TEXT("LayOnBack_HitReact02")):
			FString::Printf(TEXT("HitReaction_%02d"),1+(Index-15)%6));
		const FVector At=Ground?O:O+F*Strike.Span*.5;
		Single(Solo(FString(TEXT("Attack_"))+Strike.Name),React,At-F*Strike.Span,F,At,-F,Strike.Cue);
		if(!Ground)
		{
			const TCHAR* Finish[]={TEXT("HipThrow"),TEXT("LowScoopSlam"),TEXT("GrabHeadFlipThrow"),TEXT("Underarm_FlipToss")};
			Pair(Finish[Index%4]);
		}
	}
	else switch(Index)
	{
	case 0: Pair(TEXT("PowerBomb")); break;
	case 1: Pair(TEXT("HeadLock_Start")); Pair(TEXT("HeadLock_Loop"),true); Pair(TEXT("HeadLock_DDT"),true); break;
	case 3: Pair(TEXT("SpearTackle")); break;
	case 4: Pair(TEXT("ChokeHold_Start")); Pair(TEXT("ChokeHold_Loop"),true); Pair(TEXT("ChokeHold_Slam"),true); break;
	case 5: Crab(false); break;
	case 6: Pair(TEXT("Stunner")); break;
	case 7: Pair(TEXT("BackControl_Start")); Pair(TEXT("BackControl_Suplex"),true); break;
	case 8: Pair(TEXT("BehindScoopSlam")); break;
	case 9: Pair(TEXT("HeadLockFlipOver")); break;
	case 31: Pair(TEXT("HipThrow")); break;
	case 32: Pair(TEXT("LowScoopSlam")); break;
	case 33: Pair(TEXT("Underarm_FlipToss")); break;
	case 34: Pair(TEXT("LegsToHeadThrow")); break;
	case 35: Pair(TEXT("GrabHeadFlipThrow")); break;
	case 36: Pair(TEXT("BackControl_Start")); Pair(TEXT("BackControl_Loop"),true); Pair(TEXT("BackControl_DragDown"),true); break;
	case 38: Crab(true); break;
	case 39:
		Pair(TEXT("ChokeHold_Start")); Pair(TEXT("ChokeHold_End"),true);
		Pair(TEXT("HeadLock_Start")); Pair(TEXT("HeadLock_End"),true);
		Pair(TEXT("Stunner")); break;
	case 40:
		Single(Solo(TEXT("Jump_InPlace")),Solo(TEXT("Crowdwork_02")),O-F*117,F,O+F*117,-F);
		Pair(TEXT("TestOfStrength_Start")); Pair(TEXT("TestOfStrength_Loop"),true);
		Pair(TEXT("TestOfStrength_End"),true); Pair(TEXT("PowerBomb")); break;
	case 42:
	{
		// Circle to either side in mirrored steps, then close the gap.
		const TCHAR* StepsOut[]={TEXT("Back"),TEXT("BackLeft"),TEXT("BackRight"),TEXT("Left"),TEXT("Right")};
		const TCHAR* StepsIn[]={TEXT("Forward"),TEXT("ForwardRight"),TEXT("ForwardLeft"),TEXT("Right"),TEXT("Left")};
		const int N=Rng.RandRange(0,4);
		auto& Outward=Single(Solo(FString(TEXT("Walk_"))+StepsOut[N]),Solo(FString(TEXT("Walk_"))+StepsOut[N]),O-F*84,F,O+F*84,-F);
		const FVector L=(Root(Outward.Lead,true)*Outward.LeadAt).GetLocation();
		const FVector R=(Root(Outward.Other,true)*Outward.OtherAt).GetLocation();
		Single(Solo(FString(TEXT("Walk_"))+StepsIn[N]),Solo(FString(TEXT("Walk_"))+StepsIn[N]),L,F,R,-F);
		Pair(TEXT("SpearTackle"));
		break;
	}
	case 43:
	{
		Single(Solo(TEXT("Turn_Left90")),Solo(TEXT("Turn_Right90")),O-F*138,Side,O+F*138,Side);
		for(const TCHAR* Part:{TEXT("PreJump"),TEXT("Jump"),TEXT("Loop"),TEXT("PreLand"),TEXT("Land")})
		{
			auto& S=Single(Solo(FString(TEXT("Jump_InPlace_"))+Part),Idle(),O-F*138,F,O+F*138,-F);
			S.Duration=FCString::Strcmp(Part,TEXT("Loop"))==0?.14f:S.Lead?S.Lead->GetPlayLength():.3f;
		}
		Single(Solo(TEXT("Turn_180")),Idle(),O-F*138,F,O+F*138,-F);
		Pair(TEXT("Stunner"));
		break;
	}
	case 41:
		Pair(TEXT("BackControl_Start")); Pair(TEXT("BackControl_Loop"),true); Pair(TEXT("BackControl_End"),true);
		Pair(TEXT("SpearTackle")); break;
	}
	for(const auto& S:Out) if(!S.Lead || !S.Other) return {};
	return Out;
}

void AWrestlingMat::SetCorner(const FKitBeat& Motion,int32 HighSlot)
{
	RaisedSlot=Motion.bHigh?HighSlot:INDEX_NONE;
	bKitImpact=false;
	if(Motion.bTower && CornerParts.IsEmpty())
	{
		auto* Glow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Genesis/M_GenesisGlow.M_GenesisGlow"));
		auto* Box=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
		for(int I=0;I<5;++I)
		{
			auto* Part=NewObject<UStaticMeshComponent>(this);
			Part->SetupAttachment(SceneRoot);
			Part->SetStaticMesh(Box);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetCastShadow(false);
			const bool Rim=I==1 || I==3;
			if(auto* M=UMaterialInstanceDynamic::Create(Glow,this))
			{
				M->SetVectorParameterValue(TEXT("Color"),Rim?FLinearColor(1,.39f,.05f):FLinearColor(.015f,.034f,.107f));
				M->SetScalarParameterValue(TEXT("Intensity"),Rim?3.f:1.f);
				Part->SetMaterial(0,M);
			}
			Part->SetRelativeScale3D(FVector(I==0?.64:.94,I==0?.64:1.02,I==0?1.32:Rim?.035:.078));
			Part->RegisterComponent();
			CornerParts.Add(Part);
		}
	}
	const double Levels[]={66,129,134,139,144.4};
	for(int I=0;I<CornerParts.Num();++I)
	{
		if(auto* Part=CornerParts[I].Get())
		{
			Part->SetVisibility(Motion.bTower);
			if(Motion.bTower) Part->SetWorldLocationAndRotation(Motion.Corner+FVector(0,0,Levels[I]),(MatTop()-Motion.Corner).Rotation());
		}
	}
}

void AWrestlingMat::CueReaction(USkeletalMeshComponent* Body,float Age,float Delay)
{
	if(!Body || Delay<=0.f) return;
	if(Age<Delay) Body->SetPosition(0.f,false);
	else if(!bKitImpact)
	{
		bKitImpact=true;
		ImpactAge=0.f;
		Jolt=1.35f;
	}
}

void AWrestlingMat::AuditKit()
{
#if !UE_BUILD_SHIPPING
	if(bCheckedKit || !FParse::Param(FCommandLine::Get(),TEXT("AuditWrestlingKit"))) return;
	bCheckedKit=true;
	int32 Beats=0;
	TArray<FString> Assets;
	IFileManager::Get().FindFilesRecursive(Assets,*(FPaths::ProjectContentDir()/TEXT("Wrestler_Finishers_Volume2")),TEXT("Wrestling_*.uasset"),true,false);
	int32 Loaded=0,Attempted=0;
	for(const auto& Path:Assets)
	{
		if(!Path.Contains(TEXT("/Anim_Seq/")) && !Path.Contains(TEXT("/Animations/Wrestling_Attack/"))) continue;
		++Attempted;
		auto* A=Clip(*FPaths::GetCleanFilename(FPaths::GetPath(Path)),FPaths::GetBaseFilename(Path));
		if(A && A->GetPlayLength()>0.f && A->GetSkeleton()) ++Loaded;
	}
	UE_LOG(LogTemp,Display,TEXT("KitCheck: loaded %d of %d clips"),Loaded,Attempted);
	for(int I=0;I<KitSize();++I)
	{
		auto Seq=KitSequence(I,FVector::ForwardVector);
		UE_LOG(LogTemp,Display,TEXT("KitCheck: %d %s beats %d"),I,*KitName(I),Seq.Num());
		for(const auto& Motion:Seq)
		{
			++Beats;
			UE_LOG(LogTemp,Display,TEXT("KitAssets: %s %s"),*Motion.Lead->GetName(),*Motion.Other->GetName());
			ensure(!Motion.LeadAt.ContainsNaN() && !Motion.OtherAt.ContainsNaN());
		}
	}
	UE_LOG(LogTemp,Display,TEXT("KitCheck: %d moves %d beats"),KitSize(),Beats);
#endif
}
