// WrestleBout.cpp - HE WRESTLES HER HIMSELF (Walt, 2026-12-01).
//
// "I want the player to be drawn into the wrestling experience by actually wrestling the agent.
// I want the player to have the sensation of physically wrestling the agent." He chose to be in
// the ring as himself, in first person. This is step 1: the lock-up.
//
//   [X] on a wrestler    the match pauses; he and she square up in the middle of the mat, his
//                        view dropped into a wrestler's crouch, her eyes on him.
//   [X] again            she steps in and her hands lock onto his (UWrestleAnimInstance's reach,
//                        on her body and on his first-person arms).
//   push                 mouse forward, W, the left stick or the right trigger drives into her.
//                        She pushes back in waves, surges now and then, and tires. The two of
//                        them slide along the mat with whoever is winning; his view rocks with
//                        the strain and jolts when she surges; a pad rumbles.
//   +1 / -1              he breaks her grip and she staggers off, or she drives him back. [X]
//                        to lock up again; [E] leaves, and the match starts again.
//
// His arms: the character's first-person body (the template's, seen only by him) is switched
// to the wrestling player for the bout - with no clip it stands in its reference pose, and the
// reach brings both hands forward to the grip. Its first-person scale and field of view are
// switched off for the bout, so his hands are drawn where hers can actually meet them.

#include "WrestlingMat.h"
#include "SibeliusGame.h"            // LogSibeliusGame
#include "SibeliusGameCharacter.h"
#include "WrestleAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"

namespace WrestleBoutDetail
{
	constexpr float CrouchCm = 22.0f;       // his view drops this far into a wrestler's stance
	constexpr float SquaredGap = 150.0f;    // feet to feet, squared up
	constexpr float LockGap = 105.0f;       // feet to feet, locked up (her step corrects the rest)
	constexpr float SlideCm = 55.0f;        // how far the pair travels as one wins
	constexpr float CloseFor = 0.8f;        // seconds for her to step in and take hold

	FTransform RootAt(const UAnimSequence* Anim, double Time)
	{
		FTransform Out = FTransform::Identity;
		if (Anim)
		{
			const FAnimExtractContext Context(FMath::Clamp(Time, 0.0, static_cast<double>(Anim->GetPlayLength())));
			Anim->GetBoneTransform(Out, FSkeletonPoseBoneIndex(0), Context, false);
		}
		return Out;
	}

	// Feet whose forward - the skeleton's +Y - points along Dir.
	FTransform FeetFacing(const FVector& At, const FVector& Dir)
	{
		return FTransform(FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)) - 90.0, 0.0), At);
	}

	UWrestleAnimInstance* PlayerOf(USkeletalMeshComponent* Mesh)
	{
		return Mesh ? Cast<UWrestleAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	}

	ASibeliusGameCharacter* Him(const UWorld* World, APlayerController*& OutPC)
	{
		OutPC = World ? World->GetFirstPlayerController() : nullptr;
		return OutPC ? Cast<ASibeliusGameCharacter>(OutPC->GetPawn()) : nullptr;
	}

	void Rumble(APlayerController* PC, float Strength, float Seconds)
	{
		if (PC)
		{
			PC->PlayDynamicForceFeedback(Strength, Seconds, true, true, true, true);
		}
	}
}

void AWrestlingMat::BindWrestleKey()
{
	if (!bWrestleKeyBound)
	{
		APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (PC)
		{
			EnableInput(PC);
			if (InputComponent)
			{
				InputComponent->BindKey(EKeys::X, IE_Pressed, this, &AWrestlingMat::OnWrestleKey);
				bWrestleKeyBound = true;
			}
		}
		bLabKeys = FParse::Param(FCommandLine::Get(), TEXT("WrestleKeys"));
		bLabBout = bLabKeys || FParse::Param(FCommandLine::Get(), TEXT("WrestleMe"));
	}
	// The lab steps in by itself a few seconds into the match.
	if (bLabBout && !bLabBoutDone && Phase == EPhase::Match && PhaseAge > 4.0f)
	{
		bLabBoutDone = true;
		BeginPlayerBout(0);
	}
}

void AWrestlingMat::OnWrestleKey()
{
	if (bPlayerBout)
	{
		if (Hold == EHold::Squared || ((Hold == EHold::Won || Hold == EHold::Lost) && HoldAge > 0.8f))
		{
			StartLockUp();
		}
		return;
	}
	if (bScriptedMatch && Phase == EPhase::Match)
	{
		const int32 Who = AimedAt();
		if (Who == 0 || Who == 1)
		{
			BeginPlayerBout(Who);
		}
	}
}

void AWrestlingMat::BeginPlayerBout(int32 Who)
{
	using namespace WrestleBoutDetail;
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = Him(GetWorld(), PC);
	USkeletalMeshComponent* Hers = MatchBody(Who);
	if (!Me || !PC || !Hers)
	{
		UE_LOG(LogSibeliusGame, Warning, TEXT("[Wrestle] bout: no %s."), !Me ? TEXT("player character") : TEXT("wrestler"));
		return;
	}

	bPlayerBout = true;
	Foe = Who;
	Phase = EPhase::PlayerBout;
	PhaseAge = 0.0f;
	Steps.Reset();
	bStepLive = false;
	BoutClock = 0.0f;
	Balance = 0.0f;
	HisPush = 0.0f;
	FoeStamina = 1.0f;
	FoeSurge = 0.0f;
	FoeNextSurge = 2.0f;
	Jolt = 0.0f;
	FoeFix = FVector::ZeroVector;
	BoutGap = SquaredGap;

	// The line runs from where he stands towards her, through the middle of the mat.
	FVector Line = Hers->GetComponentLocation() - Me->GetActorLocation();
	Line.Z = 0.0;
	BoutLine = Line.IsNearlyZero() ? Me->GetActorForwardVector().GetSafeNormal2D() : Line.GetSafeNormal();
	BoutCentre = MatTop();

	// Him: no walking or free looking while he wrestles; the bout steers his view.
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	if (USkeletalMeshComponent* Arms = Me->GetFirstPersonMesh())
	{
		SavedArmsMode = static_cast<uint8>(Arms->GetAnimationMode());
		SavedArmsClass = Arms->GetAnimClass();
		SavedArmsAt = Arms->GetRelativeLocation();
		Arms->SetAnimInstanceClass(UWrestleAnimInstance::StaticClass());
		Arms->SetRelativeLocation(SavedArmsAt - FVector(0.0, 0.0, CrouchCm));
		// The game keeps his first-person body hidden (hidden in game); in a bout he sees his hands.
		bSavedArmsVisible = Arms->GetVisibleFlag();
		bSavedArmsHidden = Arms->bHiddenInGame;
		Arms->SetVisibility(true, true);
		Arms->SetHiddenInGame(false, true);
	}
	if (UCameraComponent* Cam = Me->GetFirstPersonCameraComponent())
	{
		bSavedFirstPersonScale = Cam->bEnableFirstPersonScale;
		bSavedFirstPersonFov = Cam->bEnableFirstPersonFieldOfView;
		Cam->bEnableFirstPersonScale = false;
		Cam->bEnableFirstPersonFieldOfView = false;
	}
	if (bLabBout)
	{
		PC->SetViewTarget(Me);
	}

	// The other wrestler steps aside to watch; the referee waits at her post.
	UAnimSequence* Idle = Clip(TEXT("Wrestling_Idle"), TEXT("Wrestling_Idle01"));
	const FVector Side = FVector::CrossProduct(FVector::UpVector, BoutLine);
	const int32 Other = 1 - Who;
	if (MatchBody(Other) && Idle)
	{
		PlayOn(Other, Idle, true);
		PutBody(Other, RootAt(Idle, 0.0).Inverse() * FeetFacing(BoutCentre + Side * 230.0, -Side));
	}
	// The referee stands upright to watch - the last frame of her count, as in the match's pauses
	// (Walt, 2026-12-01: she was "crouching like she wants to fight also").
	UAnimSequence* Upright = Clip(TEXT("Wrestling_Pin"), TEXT("Wrestling_Pin_Referee_End"));
	if (RefBody && Upright)
	{
		const double End = Upright->GetPlayLength();
		PlayOn(2, Upright, false);
		RefBody->SetPosition(static_cast<float>(End), false);
		Play[2].Age = Play[2].Length;
		PutBody(2, RootAt(Upright, End).Inverse() * RefPost);
	}
	if (Idle)
	{
		PlayOn(Who, Idle, true);
	}
	Hold = EHold::Squared;
	HoldAge = 0.0f;
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: he steps in against %s."), *W[Who].Name);
}

void AWrestlingMat::StartLockUp()
{
	if (UAnimSequence* Lock = Clip(TEXT("Wrestling_Paired"), TEXT("Wrestling_Paired_TestOfStrength_Loop_Att")))
	{
		PlayOn(Foe, Lock, true);
	}
	Hold = EHold::Closing;
	HoldAge = 0.0f;
	Balance = 0.0f;
	HisPush = 0.0f;
	FoeStamina = 1.0f;
	FoeSurge = 0.0f;
	FoeNextSurge = Rng.FRandRange(1.5f, 3.0f);
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: lock up."));
}

void AWrestlingMat::TickPlayerBout(float Dt)
{
	using namespace WrestleBoutDetail;
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = Him(GetWorld(), PC);
	USkeletalMeshComponent* Hers = MatchBody(Foe);
	UCameraComponent* Cam = Me ? Me->GetFirstPersonCameraComponent() : nullptr;
	if (!Me || !PC || !Hers || !Cam)
	{
		EndPlayerBout();
		return;
	}
	PhaseAge += Dt;
	HoldAge += Dt;
	BoutClock += Dt;
	const FString Name = W[Foe].Name.ToUpper();

	// HIS EFFORT: the mouse pushed forward, W, the left stick, the right trigger.
	float Effort = 0.0f;
	const bool bLabLeans = FMath::Fmod(BoutClock, 9.0f) < 6.0f;   // the lab leans in, then eases off
	if (bLabBout && bLabKeys && bLabLeans != bLabWDown)
	{
		// -WrestleKeys: the lab presses the real W key, so the same path as his hands is tested.
		bLabWDown = bLabLeans;
		PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::W,
			bLabLeans ? IE_Pressed : IE_Released, bLabLeans ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
	}
	if (bLabBout && !bLabKeys)
	{
		Effort = bLabLeans ? 0.85f : 0.1f;
	}
	else
	{
		double DX = 0.0, DY = 0.0;
		PC->GetInputMouseDelta(DX, DY);
		// By speed, not by the frame: a steady shove forward is full effort at any frame rate.
		Effort = FMath::Clamp(static_cast<float>(DY / FMath::Max(Dt, 0.001f)) * 0.004f, 0.0f, 1.0f);
		if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up) || PC->IsInputKeyDown(EKeys::LeftMouseButton))
		{
			Effort = FMath::Max(Effort, 0.8f);
		}
		Effort = FMath::Max(Effort, PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
		Effort = FMath::Max(Effort, PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis));
	}
	HisPush = FMath::FInterpTo(HisPush, Effort, Dt, Effort > HisPush ? 8.0f : 3.0f);

	// THE HOLD.
	switch (Hold)
	{
	case EHold::Squared:
		BoutGap = FMath::FInterpTo(BoutGap, SquaredGap, Dt, 3.0f);
		FoeFix = FMath::VInterpTo(FoeFix, FVector::ZeroVector, Dt, 3.0f);
		Balance = FMath::FInterpTo(Balance, 0.0f, Dt, 1.5f);
		BoutPrompt = FString::Printf(TEXT("%s squares up to you:   push (hold W or the left mouse button) to lock up      leave [E]"), *Name);
		// Leaning in starts it (Walt, 2026-12-01: "W and left mouse button do nothing"); the very
		// first lock-up of a bout starts by itself after a moment.
		if (HoldAge > 0.4f && (Effort > 0.5f || (BoutClock < 4.0f && HoldAge > 1.5f)))
		{
			StartLockUp();
		}
		break;

	case EHold::Closing:
		BoutGap = FMath::Lerp(SquaredGap, LockGap, FMath::SmoothStep(0.0f, 1.0f, HoldAge / CloseFor));
		BoutPrompt = TEXT("PUSH: hold W or the left mouse button      leave [E]");
		if (HoldAge >= CloseFor)
		{
			Hold = EHold::Struggle;
			HoldAge = 0.0f;
			Rumble(PC, 0.5f, 0.2f);
		}
		break;

	case EHold::Struggle:
	{
		// HER: a push that rises and falls, a surge every couple of seconds, and she tires.
		FoeNextSurge -= Dt;
		if (FoeNextSurge <= 0.0f)
		{
			FoeSurge = 0.5f;
			FoeNextSurge = Rng.FRandRange(1.8f, 3.6f);
			Jolt = 1.0f;
			Rumble(PC, 0.85f, 0.35f);
		}
		FoeSurge = FMath::FInterpConstantTo(FoeSurge, 0.0f, Dt, 0.8f);
		FoeStamina = FMath::Max(0.55f, FoeStamina - Dt * 0.025f);
		FoeForce = FoeStamina * (0.48f + 0.12f * FMath::Sin(BoutClock * 1.7f)) + FoeSurge;
		Balance = FMath::Clamp(Balance + (HisPush - FoeForce) * 0.45f * Dt, -1.0f, 1.0f);

		NextRumble -= Dt;
		if (NextRumble <= 0.0f)
		{
			NextRumble = 0.3f;
			Rumble(PC, FMath::Clamp(0.15f + 0.5f * FMath::Abs(HisPush - FoeForce), 0.0f, 1.0f), 0.3f);
		}
		BoutPrompt = Balance > 0.5f ? TEXT("She's giving way - KEEP PUSHING      leave [E]")
			: Balance < -0.5f ? TEXT("She's driving you back - PUSH!      leave [E]")
			: TEXT("PUSH: hold W or the left mouse button      leave [E]");

		if (Balance >= 1.0f || Balance <= -1.0f)
		{
			const bool bHeWins = Balance > 0.0f;
			Hold = bHeWins ? EHold::Won : EHold::Lost;
			HoldAge = 0.0f;
			UAnimSequence* End = Clip(TEXT("Wrestling_Paired"),
				bHeWins ? TEXT("Wrestling_Paired_TestOfStrength_End_Vic") : TEXT("Wrestling_Paired_TestOfStrength_End_Att"));
			if (End)
			{
				PlayOn(Foe, End, false);
			}
			Jolt = bHeWins ? 0.5f : 2.0f;
			Rumble(PC, 1.0f, bHeWins ? 0.3f : 0.6f);
			UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: %s after %.1f s."), bHeWins ? TEXT("he wins") : TEXT("she wins"), BoutClock);
		}
		break;
	}

	case EHold::Won:
	case EHold::Lost:
		BoutGap = FMath::FInterpTo(BoutGap, SquaredGap, Dt, 2.0f);
		BoutPrompt = Hold == EHold::Won
			? FString::Printf(TEXT("You broke %s's grip!   push to lock up again      leave [E]"), *Name)
			: FString::Printf(TEXT("%s drove you back!   push to lock up again      leave [E]"), *Name);
		if (HoldAge > 0.8f && Effort > 0.5f && HisPush < 0.3f)
		{
			StartLockUp();
		}
		else if (HoldAge > Play[Foe].Length + 0.3f)
		{
			if (UAnimSequence* Idle = Clip(TEXT("Wrestling_Idle"), TEXT("Wrestling_Idle01")))
			{
				PlayOn(Foe, Idle, true);
			}
			Hold = EHold::Squared;
			HoldAge = 0.0f;
		}
		break;
	}
	const bool bLocked = Hold == EHold::Closing || Hold == EHold::Struggle;

	// WHERE THEY STAND: the pair slides along the line with whoever is winning.
	const FVector PairMid = BoutCentre + BoutLine * (static_cast<double>(Balance) * SlideCm);
	const FVector MyFeet = PairMid - BoutLine * (0.5 * BoutGap);
	const FVector HerFeet = PairMid + BoutLine * (0.5 * BoutGap) + FoeFix;
	const double Half = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Me->SetActorLocation(FVector(MyFeet.X, MyFeet.Y, MatZ + Half + 1.0), false, nullptr, ETeleportType::TeleportPhysics);
	PutBody(Foe, RootAt(Play[Foe].Anim, 0.0).Inverse() * FeetFacing(HerFeet, -BoutLine));
	TickGround(Foe, Dt);
	Play[Foe].Age += Dt;

	// HIS VIEW: on her, a little down; rocked by the strain, kicked by her surges, pushed up and
	// back as she wins.
	Jolt = FMath::FInterpTo(Jolt, 0.0f, Dt, 4.0f);
	const float Strain = bLocked ? FMath::Abs(HisPush - FoeForce) : 0.0f;
	FRotator Look = BoutLine.Rotation();
	Look.Pitch = -10.0f - 3.0f * Balance + 3.5f * Jolt;
	Look.Yaw += FMath::Sin(BoutClock * 3.1f) * 0.7f * Strain;
	Look.Roll = bLocked ? FMath::Sin(BoutClock * 5.3f) * (0.5f + 2.0f * Strain) : 0.0f;
	PC->SetControlRotation(Look);

	// HANDS. His come forward to the grip (or up to guard); hers meet his, palm to palm, her
	// right to his left. The grip itself is pushed towards whoever is losing.
	const FVector Up = FVector::UpVector;
	const FVector Right = FVector::CrossProduct(Up, BoutLine);
	const FVector Head = Cam->GetComponentLocation();
	const FVector Grip = Head + BoutLine * (bLocked ? 48.0 + 6.0 * Balance : 32.0) - Up * (bLocked ? 22.0 : 30.0);
	if (UWrestleAnimInstance* Mine = PlayerOf(Me->GetFirstPersonMesh()))
	{
		Mine->SetReach(0, Grip - Right * 17.0 - BoutLine * 6.0, 1.0f);
		Mine->SetReach(1, Grip + Right * 17.0 - BoutLine * 6.0, 1.0f);
		// Fingers up, palms to her, index fingers toward the middle (Walt: "should be pointed up").
		Mine->SetHandAim(0, Up, Right, 1.0f);
		Mine->SetHandAim(1, Up, -Right, 1.0f);
		Mine->SetLook(FVector::ZeroVector, 0.0f);
	}
	if (UWrestleAnimInstance* Theirs = PlayerOf(Hers))
	{
		Theirs->SetLook(Head, 1.0f);
		Theirs->SetReach(1, Grip - Right * 17.0 + BoutLine * 6.0, bLocked ? 1.0f : 0.0f);
		Theirs->SetReach(0, Grip + Right * 17.0 + BoutLine * 6.0, bLocked ? 1.0f : 0.0f);
		// She shifts her feet a little so her own arms are about the right length for the grip.
		if (bLocked && Theirs->HasClipHands())
		{
			FVector Miss = (Grip + BoutLine * 6.0) - 0.5 * (Theirs->GetClipHand(0) + Theirs->GetClipHand(1));
			Miss.Z = 0.0;
			FoeFix = (FoeFix + Miss * FMath::Min(1.0f, Dt * 1.5f)).GetClampedToMaxSize(60.0);
		}
	}

	// What his [E] ray hits: the pickers ride on each body.
	for (int32 Who = 0; Who < 3; ++Who)
	{
		if (Pickers.IsValidIndex(Who) && Pickers[Who] && MatchBody(Who))
		{
			Pickers[Who]->SetWorldLocation(MatchBody(Who)->GetBoneLocation(TEXT("spine_03")));
		}
	}

	if (bLog && FMath::Fmod(BoutClock, 0.5f) < Dt)
	{
		UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: hold %d balance %+.2f push %.2f hers %.2f gap %.0f fix %.0f"),
			static_cast<int32>(Hold), Balance, HisPush, FoeForce, BoutGap, FoeFix.Size());
		// Where the hands are against where they were sent: his first-person ones, and hers.
		USkeletalMeshComponent* Arms = Me->GetFirstPersonMesh();
		const FVector HisL = Grip - Right * 17.0 - BoutLine * 6.0;
		const FVector HerR = Grip - Right * 17.0 + BoutLine * 6.0;
		UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout hands: his player %s, %s, hand_l %.0f cm off, %.0f cm from camera; her player %s, hand_r %.0f cm off; her shoulder to grip %.0f cm"),
			PlayerOf(Arms) ? TEXT("yes") : TEXT("NO"), Arms && Arms->IsVisible() ? TEXT("visible") : TEXT("HIDDEN"),
			Arms ? FVector::Dist(Arms->GetBoneLocation(TEXT("hand_l")), HisL) : -1.0,
			Arms ? FVector::Dist(Arms->GetBoneLocation(TEXT("hand_l")), Head) : -1.0,
			PlayerOf(Hers) ? TEXT("yes") : TEXT("NO"),
			FVector::Dist(Hers->GetBoneLocation(TEXT("hand_r")), HerR),
			FVector::Dist(Hers->GetBoneLocation(TEXT("upperarm_r")), HerR));
	}
}

void AWrestlingMat::EndPlayerBout()
{
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = WrestleBoutDetail::Him(GetWorld(), PC);
	if (Me)
	{
		if (USkeletalMeshComponent* Arms = Me->GetFirstPersonMesh())
		{
			Arms->SetRelativeLocation(SavedArmsAt);
			Arms->SetVisibility(bSavedArmsVisible, true);
			Arms->SetHiddenInGame(bSavedArmsHidden, true);
			if (SavedArmsMode == static_cast<uint8>(EAnimationMode::AnimationBlueprint) && SavedArmsClass)
			{
				Arms->SetAnimInstanceClass(SavedArmsClass);
			}
			else
			{
				Arms->SetAnimationMode(static_cast<EAnimationMode::Type>(SavedArmsMode));
			}
		}
		if (UCameraComponent* Cam = Me->GetFirstPersonCameraComponent())
		{
			Cam->bEnableFirstPersonScale = bSavedFirstPersonScale;
			Cam->bEnableFirstPersonFieldOfView = bSavedFirstPersonFov;
		}
	}
	if (PC)
	{
		PC->ResetIgnoreMoveInput();
		PC->ResetIgnoreLookInput();
		const FRotator Now = PC->GetControlRotation();
		PC->SetControlRotation(FRotator(Now.Pitch, Now.Yaw, 0.0));
	}
	bPlayerBout = false;
	Foe = -1;
	BoutPrompt.Reset();
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: he steps out; the match starts again."));
	Phase = EPhase::Match;
	StartMatch();
}
