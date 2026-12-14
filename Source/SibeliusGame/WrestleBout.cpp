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
#include "CrownArena.h"
#include "SibeliusGame.h"            // LogSibeliusGame
#include "SibeliusGameCharacter.h"
#include "WrestleAnimInstance.h"
#include "SibeliusHUD.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/SkeletalMesh.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

namespace WrestleBoutDetail
{
	constexpr float CrouchCm = 22.0f;       // his view drops this far into a wrestler's stance
	constexpr float SquaredGap = 150.0f;    // feet to feet, squared up
	constexpr float LockGap = 105.0f;       // feet to feet, locked up (her step corrects the rest)
	constexpr float SlideCm = 55.0f;        // how far the pair travels as one wins
	constexpr float CloseFor = 0.8f;        // seconds for her to step in and take hold
	constexpr double EyesAheadCm = 10.0;    // his eyes from the head bone (the top of the neck): forward
	constexpr double EyesUpCm = 6.0;        // and up
	constexpr double PalmGap = 2.2;         // wrist bone to the grip's middle, each: palm on palm
	// His body for the bout: a real MetaHuman (the Refuser's), on the skeleton the pack plays on.
	const TCHAR* const HisBodyPath = TEXT("/Game/MetaHumans/MH_Refuser/Body/SKM_MH_Refuser_BodyMesh.SKM_MH_Refuser_BodyMesh");
	// And what he wears with it: the body has no skin under the shirt and shorts.
	const TCHAR* const HisOutfitPath = TEXT("/Game/MetaHumans/MH_Refuser/Clothing/MH_Refuser_Outfits.MH_Refuser_Outfits");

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
	if (Crown::Inside(GetWorld())) return;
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
	// Direct play starts at the same mark as the capture, with real input.
	static const bool bDirectPlay = FParse::Param(FCommandLine::Get(), TEXT("WrestlePlay"));
	if ((bLabBout || bDirectPlay) && !bLabBoutDone && Phase == EPhase::Match && PhaseAge > 4.0f)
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
	if (Who == 0 || Who == 1)
	{
		BeginFace(W[Who].Actor);
	}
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
		// REAL ARMS (Walt, 2026-12-01): the stand-in arms give way to a MetaHuman body, which can also
		// play the pack's moves with her. Without it the stand-in arms stay, crouched, and reach.
		SavedArmsMesh = Arms->GetSkeletalMeshAsset();
		USkeletalMesh* Real = LoadObject<USkeletalMesh>(nullptr, HisBodyPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		bRealBody = Real != nullptr;
		if (bRealBody)
		{
			Arms->SetSkeletalMeshAsset(Real);
		}
		Arms->SetAnimInstanceClass(UWrestleAnimInstance::StaticClass());
		Arms->SetRelativeLocation(SavedArmsAt - FVector(0.0, 0.0, bRealBody ? 0.0 : CrouchCm));
		// The game keeps his first-person body hidden (hidden in game); in a bout he sees his hands.
		bSavedArmsVisible = Arms->GetVisibleFlag();
		bSavedArmsHidden = Arms->bHiddenInGame;
		Arms->SetVisibility(true, true);
		Arms->SetHiddenInGame(false, true);
		// Dressed: the outfit follows his body's pose bone for bone.
		USkeletalMesh* Outfit = bRealBody ? LoadObject<USkeletalMesh>(nullptr, HisOutfitPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (Outfit)
		{
			if (!HisOutfit || HisOutfit->GetOwner() != Me)
			{
				HisOutfit = NewObject<USkeletalMeshComponent>(Me, TEXT("WrestleOutfit"));
				HisOutfit->FirstPersonPrimitiveType = Arms->FirstPersonPrimitiveType;
				HisOutfit->SetOnlyOwnerSee(Arms->bOnlyOwnerSee);
				HisOutfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				HisOutfit->SetupAttachment(Arms);
				HisOutfit->RegisterComponent();
			}
			HisOutfit->SetSkeletalMeshAsset(Outfit);
			HisOutfit->SetLeaderPoseComponent(Arms);
			HisOutfit->SetVisibility(true);
			HisOutfit->SetHiddenInGame(false);
		}
		HimInActor = Arms->GetComponentTransform().GetRelativeTransform(Me->GetActorTransform());
	}
	// His body is placed by the bout, not by walking: no collision, no movement, and his body's
	// facing kept apart from where he looks.
	bSavedUseYaw = Me->bUseControllerRotationYaw;
	Me->bUseControllerRotationYaw = false;
	bSavedCollision = Me->GetActorEnableCollision();
	Me->SetActorEnableCollision(false);
	Me->GetCharacterMovement()->DisableMovement();
	BoutLook = BoutLine.Rotation();
	Takedowns = 0;
	SetCorner({},INDEX_NONE);
	ActiveMove=INDEX_NONE;
	bSelfHidden = false;
	SelfBlockAge = 1.0f;
	ThreeSign = 0.f;
	GloryAge = 10.f;
	if (NightSky.IsValid())
	{
		RimLit(Me);   // his arms in the lock-up keep their backlight
	}
	// The cut into first person dips through black: her hair resets for some frames as the bout
	// starts (grey, then bald), and a hard cut showed it.
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Cam->SetManualCameraFade(1.f, FLinearColor::Black, false);
		BoutDipAge = 0.f;
		BoutDipFrames = 0;
	}
	Difficulty = 1;
	GConfig->GetInt(TEXT("SibeliusWrestle"), TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
	int32 LabLevel = -1;
	if (bLabBout && FParse::Value(FCommandLine::Get(), TEXT("WrestleLevel="), LabLevel))
	{
		Difficulty = LabLevel;   // -WrestleLevel=0|1|2
	}
	Difficulty = FMath::Clamp(Difficulty, 0, 2);
	CountText.Reset();
	if (UCameraComponent* Cam = Me->GetFirstPersonCameraComponent())
	{
		bSavedFirstPersonScale = Cam->bEnableFirstPersonScale;
		bSavedFirstPersonFov = Cam->bEnableFirstPersonFieldOfView;
		Cam->bEnableFirstPersonScale = false;
		Cam->bEnableFirstPersonFieldOfView = false;
		// HIS EYES WHERE EYES ARE (Walt, 2026-12-05: "right after the player throws the agent ... the
		// player's arms go out into the arena and float there unattached"). The camera sat at the
		// head bone, inside his neck: looking down after a throw it saw the inside of his own
		// shoulders and his arms with nothing joining them. In a bout it moves to his eyes, in front
		// of the neck, so looking down shows his chest and shoulders from outside.
		SavedCamAt = Cam->GetRelativeLocation();
		USkeletalMeshComponent* Body = Me->GetFirstPersonMesh();
		const USkeletalMesh* Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		if (bRealBody && Asset && Cam->GetAttachSocketName() == FName(TEXT("head")))
		{
			const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
			FTransform HeadRef = FTransform::Identity;
			for (int32 Bone = Ref.FindBoneIndex(TEXT("head")); Bone != INDEX_NONE; Bone = Ref.GetParentIndex(Bone))
			{
				HeadRef = HeadRef * Ref.GetRefBonePose()[Bone];
			}
			// In the mesh's own space the face looks along +Y and up is +Z.
			Cam->SetRelativeLocation(HeadRef.InverseTransformPosition(HeadRef.GetLocation() + FVector(0.0, EyesAheadCm, EyesUpCm)));
			HisFaceAxis = HeadRef.GetRotation().Inverse().RotateVector(FVector(0.0, 1.0, 0.0)).GetSafeNormal();   // the face, in the head bone's axes
		}
		// The near clip: nothing nearer the eye than this is drawn, and in a throw his own arms and
		// shoulders pass a few centimetres from his eyes, so at the default 10 cm they were sliced
		// open. In a bout it comes in to 2 cm.
		SavedNearClip = GNearClippingPlane;
		GNearClippingPlane = 2.0f;
		// And far less motion blur: a fast throw smeared his arm into a loose streak.
		bSavedBlurOverride = Cam->PostProcessSettings.bOverride_MotionBlurAmount;
		SavedBlur = Cam->PostProcessSettings.MotionBlurAmount;
		Cam->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Cam->PostProcessSettings.MotionBlurAmount = NightSky.IsValid() ? 0.f : 0.15f;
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
		PlayHim(Idle, true);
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
	PlayHim(Clip(TEXT("Wrestling_Paired"), TEXT("Wrestling_Paired_TestOfStrength_Loop_Vic")), true);
	CountText.Reset();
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
	TickFace(Dt);
	if (BoutDipAge >= 0.f)
	{
		// Her pose jumps from mid-match to standing in one frame, which resets her hair, and it
		// takes some frames (more on a fast machine) to come back: hold black for both a time and
		// a count of frames.
		BoutDipAge += Dt;
		++BoutDipFrames;
		if (BoutDipAge >= .4f && BoutDipFrames >= 14)
		{
			BoutDipAge = -1.f;
			if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
			{
				Cam->StartCameraFade(1.f, 0.f, .4f, FLinearColor::Black, false, false);
			}
		}
	}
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
	// -WrestleLeave: the lab steps out after half a minute, to prove he gets his own body back.
	static const bool bLabLeaves = FParse::Param(FCommandLine::Get(), TEXT("WrestleLeave"));
	if (bLabBout && bLabLeaves && BoutClock > 30.0f)
	{
		EndPlayerBout();
		UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout over: body %s, hidden %d, movement %d, collision %d, look ignored %d"),
			Me->GetFirstPersonMesh() && Me->GetFirstPersonMesh()->GetSkeletalMeshAsset() ? *Me->GetFirstPersonMesh()->GetSkeletalMeshAsset()->GetName() : TEXT("-"),
			Me->GetFirstPersonMesh() ? (int32)Me->GetFirstPersonMesh()->bHiddenInGame : -1,
			(int32)Me->GetCharacterMovement()->MovementMode.GetValue(), (int32)Me->GetActorEnableCollision(), (int32)PC->IsLookInputIgnored());
		return;
	}
	const FString Name = W[Foe].Name.ToUpper();

	// HIS EFFORT: the mouse pushed forward, W, the left stick, the right trigger.
	float Effort = 0.0f;
	// The lab leans in, then eases off; with -WrestleLose it never pushes, so she wins.
	static const bool bLabLoses = FParse::Param(FCommandLine::Get(), TEXT("WrestleLose"));
	// -WrestleKick: under her pin the lab taps fast to kick out (with -WrestleLose, she pins it).
	static const bool bLabKicks = FParse::Param(FCommandLine::Get(), TEXT("WrestleKick"));
	// The same taps hold her down under his pin; -WrestleLax does nothing under his pin, so she escapes.
	static const bool bLabLax = FParse::Param(FCommandLine::Get(), TEXT("WrestleLax"));
	const bool bInPin = Hold == EHold::Moves && (BoutNow.bKickable || BoutNow.bHolding);
	const bool bLabTaps = bLabKicks && bInPin && FMath::Fmod(BoutClock, 0.3f) < 0.15f;
	const bool bLabIdle = bLabLax && Hold == EHold::Moves && BoutNow.bHolding;
	const bool bLabLeans = bLabTaps || (!bLabLoses && !bLabIdle && FMath::Fmod(BoutClock, 9.0f) < 6.0f);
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

	// DIFFICULTY (Walt, 2026-12-01, step 3): 1 easy, 2 normal, 3 hard, as at the chess and Go tables;
	// remembered between sessions.
	for (int32 Level = 0; Level < 3; ++Level)
	{
		static const FKey LevelKeys[] = { EKeys::One, EKeys::Two, EKeys::Three };
		if (PC->WasInputKeyJustPressed(LevelKeys[Level]) && Level != Difficulty)
		{
			Difficulty = Level;
			GConfig->SetInt(TEXT("SibeliusWrestle"), TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
			UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: difficulty %d."), Difficulty);
		}
	}

	// Select before a lock-up or queue a move for the next one during a pin.
	const int32 Pick=PlayerChoice==INDEX_NONE?PlayerDraw:PlayerChoice;
	const int32 Direction=(PC->WasInputKeyJustPressed(EKeys::Right)?1:0)-(PC->WasInputKeyJustPressed(EKeys::Left)?1:0);
	if(Direction) PlayerChoice=(Pick+Direction+KitSize())%KitSize();
	if(PC->WasInputKeyJustPressed(EKeys::Down)) PlayerChoice=INDEX_NONE;
	// THE HOLD.
	switch (Hold)
	{
	case EHold::Squared:
		BoutGap = FMath::FInterpTo(BoutGap, SquaredGap, Dt, 3.0f);
		FoeFix = FMath::VInterpTo(FoeFix, FVector::ZeroVector, Dt, 3.0f);
		Balance = FMath::FInterpTo(Balance, 0.0f, Dt, 1.5f);
		BoutPrompt = FString::Printf(TEXT("%s squares up to you:   push (hold W or the left mouse button) to lock up      %s      leave [E]"), *Name, *LevelChoice());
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
			FoeSurge = 0.4f;
			FoeNextSurge = Rng.FRandRange(1.8f, 3.6f);
			Jolt = 1.0f;
			Rumble(PC, 0.85f, 0.35f);
		}
		FoeSurge = FMath::FInterpConstantTo(FoeSurge, 0.0f, Dt, 0.8f);
		FoeStamina = FMath::Max(0.5f, FoeStamina - Dt * 0.05f);
		FoeForce = (FoeStamina * (0.48f + 0.12f * FMath::Sin(BoutClock * 1.7f)) + FoeSurge) * Tough();
		// Quick (Walt, 2026-12-01: "can the lock-up be won in less than ten seconds please?"): held
		// steadily, about five seconds; not pushing, she wins in about three.
		Balance = FMath::Clamp(Balance + (HisPush - FoeForce) * 0.9f * Dt, -1.0f, 1.0f);

		NextRumble -= Dt;
		if (NextRumble <= 0.0f)
		{
			NextRumble = 0.3f;
			Rumble(PC, FMath::Clamp(0.15f + 0.5f * FMath::Abs(HisPush - FoeForce), 0.0f, 1.0f), 0.3f);
		}
		BoutPrompt = Balance > 0.5f ? TEXT("She's giving way - KEEP PUSHING      leave [E]")
			: Balance < -0.5f ? TEXT("She's driving you back - PUSH!      leave [E]")
			: TEXT("PUSH: hold W or the left mouse button      leave [E]");

		if ((Balance >= 1.0f || Balance <= -1.0f) && bRealBody)
		{
			// STEP 2: the winner throws the other and covers; the referee counts.
			const bool bHeWins = Balance > 0.0f;
			Jolt = bHeWins ? 0.5f : 2.0f;
			Rumble(PC, 1.0f, bHeWins ? 0.3f : 0.6f);
			const bool bLabThrows=bLabBout && FParse::Param(FCommandLine::Get(), TEXT("WrestleThrow"));
			ActiveMove=bLabThrows?31:DrawKitMove(true);
			const bool bEmbrace=ActiveMove==36;
			UE_LOG(LogSibeliusGame,Display,TEXT("[Wrestle] bout: %s wins with %s"),bHeWins?TEXT("player"):TEXT("agent"),*KitName(ActiveMove));
			PlanTakedown(bHeWins, bEmbrace);
		}
		else if (Balance >= 1.0f || Balance <= -1.0f)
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

	case EHold::Moves:
	{
		// UNDER HER PIN (step 3): he fights out, or she counts him down. Each fresh shove is a burst
		// (tap fast); held, it climbs slowly; she bears down on it all the while. Too late once
		// the "3" shows.
		const bool bCanKick = (BoutNow.bKickable || BoutNow.bHolding) && !(bBoutSaid && BoutNow.Say == TEXT("3"));
		if (bCanKick && BoutNow.bHolding)
		{
			// UNDER HIS PIN: she bucks (a burst every second or so) and squirms; his push holds her
			// down, each fresh shove a little more. Her bar full: she kicks out.
			const bool bShoving = Effort > 0.5f;
			if (bShoving && !bWasShoving)
			{
				KickOut -= 0.08f;
				Rumble(PC, 0.4f, 0.1f);
			}
			bWasShoving = bShoving;
			FoeNextSurge -= Dt;
			if (FoeNextSurge <= 0.0f)
			{
				KickOut += 0.08f * Tough();
				FoeNextSurge = Rng.FRandRange(0.8f, 1.4f);
				Jolt = FMath::Max(Jolt, 0.8f);
				Rumble(PC, 0.7f, 0.2f);
			}
			KickOut = FMath::Clamp(KickOut + (HerEscapeRate * Tough() - HisPush * 0.35f) * Dt, 0.0f, 1.0f);
			if (KickOut >= 1.0f)
			{
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: she %s (%s) after %.1f s, rate %.2f."), BoutNow.bEmbrace ? TEXT("slips his embrace") : TEXT("kicks out"),
					*BoutNow.Say, BoutClock, HerEscapeRate);
				Jolt = 1.5f;
				Rumble(PC, 1.0f, 0.4f);
				if (BoutNow.bEmbrace)
				{
					BreakFreeNow(false);
				}
				else
				{
					KickOutNow(false);
				}
				break;
			}
			const int32 Bars = FMath::RoundToInt(KickOut * 16.0f);
			const FString Bar = FString::ChrN(Bars, TEXT('|')) + FString::ChrN(16 - Bars, TEXT('.'));
			BoutPrompt = BoutNow.bEmbrace
				? FString::Printf(TEXT("%s: \"%s\"      hold her: keep pushing, shove when she squirms   [%s]      leave [E]"), *W[Foe].Name, *EmbraceLine, *Bar)
				: FString::Printf(TEXT("%s   HOLD HER DOWN!  keep pushing, shove when she bucks   she's breaking free [%s]      leave [E]"), *CountText, *Bar);
		}
		else if (bCanKick)
		{
			const bool bShoving = Effort > 0.5f;
			if (bShoving && !bWasShoving)
			{
				KickOut += 0.06f / Tough();
				Jolt = FMath::Max(Jolt, 0.6f);
				Rumble(PC, 0.55f, 0.12f);
			}
			bWasShoving = bShoving;
			KickOut = FMath::Clamp(KickOut + (HisPush * 0.30f - 0.15f * Tough()) * Dt, 0.0f, 1.0f);
			if (KickOut >= 1.0f)
			{
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: he %s (%s) after %.1f s."), BoutNow.bEmbrace ? TEXT("breaks her embrace") : TEXT("kicks out"),
					*BoutNow.Say, BoutClock);
				Jolt = 1.5f;
				Rumble(PC, 1.0f, 0.4f);
				if (BoutNow.bEmbrace)
				{
					BreakFreeNow(true);
				}
				else
				{
					KickOutNow(true);
				}
				break;
			}
			const int32 Bars = FMath::RoundToInt(KickOut * 16.0f);
			const FString Bar = FString::ChrN(Bars, TEXT('|')) + FString::ChrN(16 - Bars, TEXT('.'));
			BoutPrompt = BoutNow.bEmbrace
				? FString::Printf(TEXT("%s: \"%s\"      break free: tap W or the mouse button fast   [%s]   ...or don't      leave [E]"), *W[Foe].Name, *EmbraceLine, *Bar)
				: FString::Printf(TEXT("%s   KICK OUT!  tap W or the mouse button fast   [%s]      leave [E]"), *CountText, *Bar);
		}
		if(BoutNow.Kit.Lead)
		{
			CueReaction(BoutNow.bHeAttacks?Hers:Me->GetFirstPersonMesh(),HoldAge,BoutNow.Kit.Delay);
		}
		// The takedown plays out; the count shows as each tap lands.
		if (!bBoutSaid && !BoutNow.Say.IsEmpty() && HoldAge >= BoutStepLen * 0.8f)
		{
			bBoutSaid = true;
			CountText = BoutNow.Say;
			EclipseCount(BoutNow.Say, BoutNow.bHolding);
			if (Sign)
			{
				Sign->SetText(FText::FromString(CountText));
			}
			Rumble(PC, 0.6f, 0.2f);
		}
		if (!bCanKick)
		{
			BoutPrompt = CountText.IsEmpty() ? FString(TEXT("leave [E]")) : CountText + TEXT("      leave [E]");
		}
		if (HoldAge >= BoutStepLen)
		{
			if (BoutNow.bKickable && BoutNow.Say == TEXT("3"))
			{
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: she pins him for three (kick-out %.2f)."), KickOut);
			}
			if (BoutNow.bHolding && BoutNow.Say == TEXT("3"))
			{
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: he pins her for three on takedown %d (her escape %.2f)."), Takedowns, KickOut);
				Takedowns = 0;   // the fall is his; the next one starts her fresh
			}
			BeginBoutStep();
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
	// The prompt (her words in the embrace, the kick-out bar, the count) goes to the screen every
	// tick, not only while his eyes rest on a wrestler: the interactor shows it only then, and in
	// the embrace or a pin his view is turned away (Walt, 2026-12-01: "i don't see the ... dialog").
	if (ASibeliusHUD* Hud = Cast<ASibeliusHUD>(PC->GetHUD()))
	{
		if(Hold!=EHold::Moves && !Crown::Inside(GetWorld()))
			BoutPrompt=TEXT("[Left/Right] ")+KitName(PlayerChoice==INDEX_NONE?PlayerDraw:PlayerChoice)+TEXT("   ")+BoutPrompt;
		if (!BoutPrompt.IsEmpty())
		{
			if (NightSky.IsValid())
			{
				Hud->HoldCinematic(.15f);
				Hud->ShowTablePanel(FString(), BoutPrompt, .15f);
			}
			else
			{
				Hud->ShowInteractPrompt(BoutPrompt);
			}
			if (bLog && BoutNow.bEmbrace && FMath::Fmod(BoutClock, 1.0f) < Dt)
			{
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] on screen: %s"), *BoutPrompt);
			}
		}
	}
	const bool bLocked = Hold == EHold::Closing || Hold == EHold::Struggle;

	// WHERE THEY STAND: the pair slides along the line with whoever is winning. (In the moves each
	// step places them once and the clips carry them.)
	const bool bMoves = Hold == EHold::Moves;
	if (!bMoves)
	{
		const FVector PairMid = BoutCentre + BoutLine * (static_cast<double>(Balance) * SlideCm);
		const FVector MyFeet = FVector(PairMid.X, PairMid.Y, MatZ) - BoutLine * (0.5 * BoutGap);
		const FVector HerFeet = PairMid + BoutLine * (0.5 * BoutGap) + FoeFix;
		PutHim(RootAt(HisClip, 0.0).Inverse() * FeetFacing(MyFeet, BoutLine));
		PutBody(Foe, RootAt(Play[Foe].Anim, 0.0).Inverse() * FeetFacing(HerFeet, -BoutLine));
	}
	TickGround(Foe, Dt);
	Play[Foe].Age += Dt;

	// HIS VIEW: on her, a little down; rocked by the strain, kicked by her surges, pushed up and
	// back as she wins.
	Jolt = FMath::FInterpTo(Jolt, 0.0f, Dt, 4.0f);
	const float Strain = bLocked ? FMath::Abs(HisPush - FoeForce) : 0.0f;
	FRotator Look = BoutLine.Rotation();
	Look.Pitch = (NightSky.IsValid() ? -6.f : -10.f) - 3.0f * Balance + 3.5f * Jolt;
	Look.Yaw += FMath::Sin(BoutClock * 3.1f) * 0.7f * Strain;
	Look.Roll = bLocked ? FMath::Sin(BoutClock * 5.3f) * (0.5f + 2.0f * Strain) : 0.0f;
	if (bMoves)
	{
		// In a throw or a pin his eyes go mostly where his head faces, leaning toward her, eased and
		// level: dramatic, not dizzying. Straight at her, the view swung down through his own chest
		// whenever his body was between them (Walt, 2026-12-05, after a throw).
		const FVector ToHer = (Hers->GetBoneLocation(TEXT("head")) - Cam->GetComponentLocation()).GetSafeNormal();
		FVector Face = FVector::ZeroVector;
		if (USkeletalMeshComponent* Body = Me->GetFirstPersonMesh())
		{
			if (bRealBody && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE)
			{
				Face = Body->GetBoneQuaternion(TEXT("head")).RotateVector(HisFaceAxis).GetSafeNormal();
			}
		}
		FRotator OnHer = (Face.IsNearlyZero() ? ToHer : (Face * 0.65 + ToHer * 0.35).GetSafeNormal()).Rotation();
		if (NightSky.IsValid() && BoutNow.bHolding && !BoutNow.bEmbrace)
		{
			// In the cover the head turns into his own shoulder. Follow her
			// face instead, from the same eye position, through the count.
			OnHer = (Hers->GetBoneLocation(TEXT("head")) + FVector(0.,0.,6.) - Cam->GetComponentLocation()).Rotation();
		}
		OnHer.Roll = 0.0f;
		Look = FMath::RInterpTo(BoutLook, OnHer, Dt, 4.0f);
		Look.Pitch = FMath::Clamp(static_cast<float>(Look.Pitch), -70.0f, 60.0f);
		// In the embrace he looks the way the two of them face, down a little: holding her, over
		// her shoulder; held, down at her arms round his waist.
		FVector Facing = Hers->GetBoneLocation(TEXT("pelvis")) - Me->GetFirstPersonMesh()->GetBoneLocation(TEXT("pelvis"));
		Facing.Z = 0.0;
		if (BoutNow.bEmbrace && !Facing.IsNearlyZero())
		{
			FRotator Ahead = (BoutNow.bHeAttacks ? Facing : -Facing).Rotation();
			// Turned toward the side her head is on: holding her, over her shoulder at her face as she
			// looks back; held, round toward her cheek beside his. Not steeper than -25: below that
			// he sees the inside of his own shoulders.
			const FVector ToHerHead = Hers->GetBoneLocation(TEXT("head")) + FVector(0.0, 0.0, 6.0) - Cam->GetComponentLocation();
			if (BoutNow.bHeAttacks)
			{
				// Holding her: down past her shoulder, at his arm round her bare waist. Not steeper than
				// -25: below that he sees the inside of his own shoulders.
				const float Side = FVector::CrossProduct(Ahead.Vector(), ToHerHead).Z >= 0.0 ? 1.0f : -1.0f;
				Ahead.Yaw += Side * 25.0f;
				Ahead.Pitch = -25.0f;
			}
			else
			{
				// Held: round to her face, a couple of feet away, looking right at him (her look-at is
				// on in the embrace) while she says her word.
				Ahead = ToHerHead.Rotation();
				Ahead.Roll = 0.0f;
				Ahead.Pitch = FMath::Clamp(static_cast<float>(Ahead.Pitch), -30.0f, 30.0f);
			}
			Look = FMath::RInterpTo(BoutLook, Ahead, Dt, 3.0f);
		}
	}
	BoutLook = Look;
	float SkyLift = 0.0f;
	if (NightSky.IsValid() && Glory != 0.f)
	{
		// The three: his eyes go from her to the eclipse as it breaks into the diamond ring (his) or
		// bleeds red (hers), and come back to her as she gets up (2026-12-11). Laid over the look,
		// never fed back.
		const float Lift = FMath::SmoothStep(0.25f, 1.1f, GloryAge) * (1.0f - FMath::SmoothStep(3.0f, 4.2f, GloryAge));
		SkyLift = Lift;
		if (Lift > 0.0f)
		{
			FRotator Sky = FQuat::Slerp(Look.Quaternion(), EclipseDir().Rotation().Quaternion(), Lift).Rotator();
			Sky.Roll = 0.0f;
			Look = Sky;
		}
	}
	BoutSkyLift = SkyLift;   // the lens pulls focus to the sky with it
	// Held in her embrace his view turns back to her face, and from his eyes his own shirt collar
	// filled it: there, his own body is hidden from him (only from him) until she lets go.
	bool bHideSelf = bMoves && ((BoutNow.bEmbrace && !BoutNow.bHeAttacks)
		|| (NightSky.IsValid() && BoutNow.bHolding && !BoutNow.bEmbrace));
	if (NightSky.IsValid() && bMoves && !bHideSelf)
	{
		// In a throw or getting up, bent over, his own shirt and knees filled the lens (2026-12-11).
		// Hidden from his eyes only while some of him (chest, hips, thighs, calves, upper arms) is in the
		// view; held hidden half a
		// second, and shown again only once the view is well clear, so it never flickers.
		float Nearest = 180.0f;
		if (USkeletalMeshComponent* Body = Me->GetFirstPersonMesh())
		{
			const FVector Eye = Cam->GetComponentLocation();
			const FVector View = Look.Vector();
			for (const TCHAR* Bone : {TEXT("spine_03"), TEXT("pelvis"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("upperarm_l"), TEXT("upperarm_r")})
			{
				if (Body->GetBoneIndex(Bone) == INDEX_NONE)
				{
					continue;
				}
				const FVector To = Body->GetBoneLocation(Bone) - Eye;
				if (To.SizeSquared() < FMath::Square(130.0))
				{
					const double Cos = FVector::DotProduct(View, To.GetSafeNormal());
					Nearest = FMath::Min(Nearest, static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.0, 1.0)))));
				}
			}
		}
		SelfBlockAge = (Nearest < (bSelfHidden ? 62.0f : 50.0f)) ? 0.0f : SelfBlockAge + Dt;
		bHideSelf = SelfBlockAge < 0.5f;
	}
	if (SkyLift > 0.02f)
	{
		bHideSelf = true;   // looking up, his own shoulder rose into the eclipse
	}
	if (bHideSelf != bSelfHidden)
	{
		bSelfHidden = bHideSelf;
		if (USkeletalMeshComponent* Body = Me->GetFirstPersonMesh())
		{
			Body->SetVisibility(!bHideSelf);
		}
		if (HisOutfit)
		{
			HisOutfit->SetVisibility(!bHideSelf);
		}
	}
	if (bMoves && (BoutNow.bKickable || BoutNow.bHolding))
	{
		// In a pin each shove (or her bucking under him) jolts his view.
		Look.Pitch += 4.0f * Jolt;
		Look.Roll += FMath::Sin(BoutClock * 9.0f) * 3.0f * Jolt;
	}
	PC->SetControlRotation(Look);

	// HANDS. His come forward to the grip (or up to guard); hers meet his, palm to palm, her
	// right to his left. The grip itself is pushed towards whoever is losing.
	const FVector Up = FVector::UpVector;
	const FVector Right = FVector::CrossProduct(Up, BoutLine);
	const FVector Head = Cam->GetComponentLocation();
	// Within his reach: with his eyes now 10 cm ahead of and 6 above his head bone, the old 48/22 put the
	// grip beyond his arms - his hands stopped 8-11 cm short and the palms never met (2026-12-05).
	const FVector Grip = Head + BoutLine * (bLocked ? 38.0 + 6.0 * Balance : 32.0) - Up * (bLocked ? 28.0 : 30.0);
	if (UWrestleAnimInstance* Mine = PlayerOf(Me->GetFirstPersonMesh()))
	{
		// With his real body the clip carries his arms except in the grip itself; the stand-in
		// arms (no clip) always reach, to the grip or up to guard.
		const float Hands = bMoves ? 0.0f : (bLocked || !bRealBody) ? 1.0f : 0.0f;
		// Wrist to wrist PalmGap apart: palm on palm (was 12 cm, Walt: "the fingers are not interlocked").
		Mine->SetReach(0, Grip - Right * 17.0 - BoutLine * PalmGap, Hands);
		Mine->SetReach(1, Grip + Right * 17.0 - BoutLine * PalmGap, Hands);
		Mine->SetGrip(0, bLocked ? Hands : 0.0f);
		Mine->SetGrip(1, bLocked ? Hands : 0.0f);
		// Fingers up, palms to her, index fingers toward the middle (Walt: "should be pointed up").
		Mine->SetHandAim(0, Up, Right, Hands);
		Mine->SetHandAim(1, Up, -Right, Hands);
		Mine->SetLook(FVector::ZeroVector, 0.0f);
	}
	if (UWrestleAnimInstance* Theirs = PlayerOf(Hers))
	{
		// In the embrace she looks at him too: back over her shoulder, or into his face from behind.
		Theirs->SetLook(Head, (bMoves && !BoutNow.bEmbrace) ? 0.0f : 1.0f);
		// Hers meet his palm to palm, fingers up, a finger's width along so the fingers fall between.
		const float Held = bLocked ? 1.0f : 0.0f;
		// Interlaced: her knuckles brought to his and her fingers into his gaps, measured each frame
		// from both hands and corrected a little at a time.
		for (int32 HerSide = 0; HerSide < 2; ++HerSide)
		{
			const FVector Error = bLocked ? InterlaceShift(Me->GetFirstPersonMesh(), 1 - HerSide, Hers, HerSide) : -HerFit[HerSide];
			HerFit[HerSide] = (HerFit[HerSide] + Error * FMath::Min(1.0f, Dt * 4.0f)).GetClampedToMaxSize(12.0);
		}
		Theirs->SetReach(1, Grip - Right * 17.0 + BoutLine * PalmGap + HerFit[1], Held);
		Theirs->SetReach(0, Grip + Right * 17.0 + BoutLine * PalmGap + HerFit[0], Held);
		Theirs->SetHandAim(1, Up, Right, Held);
		Theirs->SetHandAim(0, Up, -Right, Held);
		Theirs->SetGrip(0, Held);
		Theirs->SetGrip(1, Held);
		// Each hand's fingers stop on the back of the hand they hold: her right holds his left.
		AimGripAt(Theirs, 1, Me->GetFirstPersonMesh(), 0, bLocked);
		AimGripAt(Theirs, 0, Me->GetFirstPersonMesh(), 1, bLocked);
		if (UWrestleAnimInstance* MineToo = PlayerOf(Me->GetFirstPersonMesh()))
		{
			AimGripAt(MineToo, 0, Hers, 1, bLocked);
			AimGripAt(MineToo, 1, Hers, 0, bLocked);
		}
		if (bLog && bLocked && FMath::Fmod(BoutClock, 0.5f) < Dt)
		{
			FString W1, W2;
			const float P1 = FingerPokeCm(Hers, 1, Me->GetFirstPersonMesh(), 0, &W1);
			const float P2 = FingerPokeCm(Me->GetFirstPersonMesh(), 0, Hers, 1, &W2);
			FVector QA, NA, QB, NB;
			const bool bPalms = HandBack(Me->GetFirstPersonMesh(), 0, QA, NA) && HandBack(Hers, 1, QB, NB);
			UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] poke cm: her R in his L %.1f at %s | his L in her R %.1f at %s | backs %.1f cm apart, facing %.2f"),
				P1, *W1, P2, *W2, bPalms ? FVector::Dist(QA, QB) : -1.0, bPalms ? FVector::DotProduct(NA, NB) : 0.0);
			// Where her right hand is against his left: knuckle to knuckle in his hand's frame, and her
			// wrist against where it was sent.
			FGripHand HisL, HerR;
			if (ReadGripHand(Me->GetFirstPersonMesh(), 0, HisL) && ReadGripHand(Hers, 1, HerR))
			{
				const FVector D = HerR.Knuckle - HisL.Knuckle;
				const FVector HerWant = Grip - Right * 17.0 + BoutLine * PalmGap + HerFit[1];   // (logged as sent)
				UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] grip cm: her knuckle from his: up %.1f, across %.1f, out of his back %.1f | her wrist off its target %.1f | fit %.1f | his wrist off his %.1f"),
					FVector::DotProduct(D, HisL.Along), FVector::DotProduct(D, HisL.Across), FVector::DotProduct(D, HisL.Back),
					FVector::Dist(HerR.Wrist, HerWant), HerFit[1].Size(),
					FVector::Dist(HisL.Wrist, Grip - Right * 17.0 - BoutLine * PalmGap));
			}
		}
		// She shifts her feet a little so her own arms are about the right length for the grip.
		if (bLocked && Theirs->HasClipHands())
		{
			FVector Miss = (Grip + BoutLine * PalmGap) - 0.5 * (Theirs->GetClipHand(0) + Theirs->GetClipHand(1));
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
			if (SavedArmsMesh)
			{
				Arms->SetSkeletalMeshAsset(SavedArmsMesh);
			}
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
		Me->bUseControllerRotationYaw = bSavedUseYaw;
		Me->SetActorEnableCollision(bSavedCollision);
		Me->SetActorRotation(FRotator(0.0, Me->GetActorRotation().Yaw, 0.0));
		Me->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		if (UCameraComponent* Cam = Me->GetFirstPersonCameraComponent())
		{
			Cam->bEnableFirstPersonScale = bSavedFirstPersonScale;
			Cam->bEnableFirstPersonFieldOfView = bSavedFirstPersonFov;
			Cam->SetRelativeLocation(SavedCamAt);
			GNearClippingPlane = SavedNearClip;
			if (HisOutfit)
			{
				HisOutfit->SetVisibility(false);
				HisOutfit->SetHiddenInGame(true);
			}
			Cam->PostProcessSettings.bOverride_MotionBlurAmount = bSavedBlurOverride;
			Cam->PostProcessSettings.MotionBlurAmount = SavedBlur;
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
	EndEclipseSlow();
	EndFace();
	if (BoutDipAge >= 0.f)
	{
		BoutDipAge = -1.f;
		if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Cam->StopCameraFade();
		}
	}
	BoutSteps.Reset();
	Foe = -1;
	BoutPrompt.Reset();
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: he steps out; the match starts again."));
	Phase = EPhase::Match;
	StartMatch();
}

// ---- STEP 2: TAKEDOWNS -------------------------------------------------------------------------

void AWrestlingMat::PlayHim(UAnimSequence* Anim, bool bLoop)
{
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = WrestleBoutDetail::Him(GetWorld(), PC);
	USkeletalMeshComponent* Arms = Me ? Me->GetFirstPersonMesh() : nullptr;
	if (!Arms || !bRealBody || !Anim)
	{
		HisClip = nullptr;   // the stand-in arms cannot play the pack: they stand in their own pose
		return;
	}
	HisClip = Anim;
	Arms->SetAnimation(Anim);   // his body's player is the wrestling player: the single-node calls reach it
	Arms->Play(bLoop);
	// Take the new pose now, not next frame: he has just been moved to where this clip starts, and
	// for a frame the old pose there put his eyes (the camera) somewhere else entirely.
	Arms->TickAnimation(0.0f, false);
	Arms->RefreshBoneTransforms();
}

FTransform AWrestlingMat::HisFeet() const
{
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = WrestleBoutDetail::Him(GetWorld(), PC);
	USkeletalMeshComponent* Arms = Me ? Me->GetFirstPersonMesh() : nullptr;
	return Arms ? Arms->GetBoneTransform(0) : FTransform::Identity;   // his root bone, in the world
}

void AWrestlingMat::PutHim(const FTransform& BodyWorld)
{
	APlayerController* PC = nullptr;
	ASibeliusGameCharacter* Me = WrestleBoutDetail::Him(GetWorld(), PC);
	if (!Me)
	{
		return;
	}
	// His body hangs off his actor (capsule, then mesh, then the first-person body): move the actor
	// so that body lands where it should. Upright: only the yaw is taken.
	const FTransform Actor = HimInActor.Inverse() * BodyWorld;
	Me->SetActorLocationAndRotation(Actor.GetLocation(), FRotator(0.0, Actor.Rotator().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
}

void AWrestlingMat::PlanTakedown(bool bHeWins, bool bEmbrace)
{
	const FString Name = W[Foe].Name.ToUpper();
	auto Paired = [this](const TCHAR* Move, const TCHAR* Half)
	{
		return Clip(TEXT("Wrestling_Paired"), FString::Printf(TEXT("Wrestling_Paired_%s_%s"), Move, Half));
	};
	auto Pin = [this](const TCHAR* Part, const TCHAR* Who)
	{
		return Clip(TEXT("Wrestling_Pin"), FString::Printf(TEXT("Wrestling_Pin_%s_%s"), Part, Who));
	};
	// The winner is the attacker throughout: he throws and covers, or she does.
	auto Mine = [&](const TCHAR* Part) { return Pin(Part, bHeWins ? TEXT("Attacker") : TEXT("Victim")); };
	auto Hers = [&](const TCHAR* Part) { return Pin(Part, bHeWins ? TEXT("Victim") : TEXT("Attacker")); };
	auto Ref = [this](const TCHAR* Part) { return Clip(TEXT("Wrestling_Pin"), FString::Printf(TEXT("Wrestling_Pin_Referee_%s"), Part)); };
	const int32 ThrowRow = PairingRowOf(TEXT("HipThrow"));
	const int32 PinRow = PairingRowOf(TEXT("Pin"));
	// Step 3: every pin is fought out (see the count below); his takedowns tire her (counted as his
	// cover begins, BeginBoutStep).
	auto Add =[this, bHeWins](UAnimSequence* MyClip, UAnimSequence* HerClip, UAnimSequence* RefClip, int32 Row, bool bAnchorMe, const FString& Say)
	{
		FBoutStep S;
		S.Mine = MyClip;
		S.Hers = HerClip;
		S.Ref = RefClip;
		S.Row = Row;
		S.bAnchorMe = bAnchorMe;
		S.bHeAttacks = bHeWins;
		S.Say = Say;
		BoutSteps.Add(S);
	};
	BoutSteps.Reset();
	auto Half = [bHeWins](bool bMine) { return (bMine == bHeWins) ? TEXT("Att") : TEXT("Vic"); };
	if (bEmbrace)
	{
		// THE EMBRACE: the winner slips behind and wraps the other up, arms round the waist (the
		// pack's back control), anchored on the one holding. Held through three loops, it drags down
		// into the cover; the one held fights to break free (BreakFreeNow).
		const int32 EmbraceRow = PairingRowOf(TEXT("BackControl"));
		Add(Paired(TEXT("BackControl_Start"), Half(true)), Paired(TEXT("BackControl_Start"), Half(false)), nullptr, EmbraceRow, bHeWins, FString());
		BoutSteps.Last().bEmbrace = true;
		for (int32 Loop = 0; Loop < 3; ++Loop)
		{
			Add(Paired(TEXT("BackControl_Loop"), Half(true)), Paired(TEXT("BackControl_Loop"), Half(false)), nullptr, EmbraceRow, bHeWins, FString());
			FBoutStep& S = BoutSteps.Last();
			S.bEmbrace = true;
			S.bKickable = !bHeWins;
			S.bHolding = bHeWins;
			S.bFresh = Loop == 0;
		}
		Add(Paired(TEXT("BackControl_DragDown"), Half(true)), Paired(TEXT("BackControl_DragDown"), Half(false)), nullptr, EmbraceRow, bHeWins, FString());
		// A word in the ear: playful, never more.
		static const TCHAR* HerHolding[] = { TEXT("Got you now."), TEXT("Stay a while."), TEXT("You're warmer than I expected."), TEXT("Where do you think you're going?") };
		static const TCHAR* HerHeld[] = { TEXT("Bold. I like bold."), TEXT("Is that all you've got?"), TEXT("Mm. Not bad, human."), TEXT("You'll have to hold tighter than that.") };
		EmbraceLine = bHeWins ? HerHeld[Rng.RandRange(0, UE_ARRAY_COUNT(HerHeld) - 1)] : HerHolding[Rng.RandRange(0, UE_ARRAY_COUNT(HerHolding) - 1)];
	}
	else
	{
		TArray<FKitBeat> Seq=KitSequence(ActiveMove,bHeWins?BoutLine:-BoutLine);
		if(Seq.IsEmpty())
		{
			Add(Paired(TEXT("HipThrow"), Half(true)), Paired(TEXT("HipThrow"), Half(false)), nullptr, ThrowRow, bHeWins, FString());
		}
		for(const FKitBeat& S:Seq)
		{
			Add(bHeWins?S.Lead:S.Other,bHeWins?S.Other:S.Lead,nullptr,INDEX_NONE,bHeWins,FString());
			BoutSteps.Last().Kit=S;
		}
	}
	const int32 PinFirst = BoutSteps.Num();
	// The cover, anchored on the one who is down, as the match does it; the referee comes in.
	Add(Mine(TEXT("Start")), Hers(TEXT("Start")), Ref(TEXT("Start")), PinRow, !bHeWins, FString());
	BoutSteps.Last().bFresh = true;
	Add(Mine(TEXT("Loop01")), Hers(TEXT("Loop01")), Ref(TEXT("Tap01")), PinRow, !bHeWins, TEXT("1"));
	Add(Mine(TEXT("Loop02")), Hers(TEXT("Loop02")), Ref(TEXT("Tap01")), PinRow, !bHeWins, TEXT("2"));
	// Either pin, the count goes all the way unless the one underneath fights out (KickOutNow cuts
	// the queue): he taps to kick out of hers; she bucks out of his unless he holds her down.
	Add(Mine(TEXT("Loop01")), Hers(TEXT("Loop01")), Ref(TEXT("Tap02")), PinRow, !bHeWins, TEXT("3"));
	Add(Mine(TEXT("End")), Hers(TEXT("End")), Ref(TEXT("End")), PinRow, !bHeWins,
		bHeWins ? FString::Printf(TEXT("YOU BEAT %s!"), *Name) : FString::Printf(TEXT("%s PINS YOU!"), *Name));
	for (int32 i = PinFirst; i <= PinFirst + 3 && i < BoutSteps.Num(); ++i)
	{
		// the cover, "1", "2" and the "3" until it shows
		BoutSteps[i].bKickable = !bHeWins;
		BoutSteps[i].bHolding = bHeWins;
	}
	// Up again: whoever was down gets up; the other waits.
	UAnimSequence* Rise = Clip(TEXT("Wrestling_LayOnBack"), TEXT("Wrestling_LayOnBack_GetUp02"));
	UAnimSequence* Wait = Clip(TEXT("Wrestling_Idle"), TEXT("Wrestling_Idle01"));
	Add(bHeWins ? Wait : Rise, bHeWins ? Rise : Wait, nullptr, INDEX_NONE, true, FString());

	Hold = EHold::Moves;
	CountText.Reset();
	BeginBoutStep();
	if (bEmbrace)
	{
		CountText = bHeWins ? FString::Printf(TEXT("YOU WRAP %s UP"), *Name) : FString::Printf(TEXT("%s WRAPS YOU UP"), *Name);
		if (Sign)
		{
			Sign->SetText(FText::FromString(CountText));
		}
	}
}

void AWrestlingMat::BreakFreeNow(bool bHeIsHeld)
{
	// The one held broke the embrace: the pack's release, then they square up again.
	const TCHAR* Held = TEXT("Wrestling_Paired_BackControl_End_Vic");
	const TCHAR* Holder = TEXT("Wrestling_Paired_BackControl_End_Att");
	BoutSteps.Reset();
	FBoutStep Out;
	Out.Mine = Clip(TEXT("Wrestling_Paired"), bHeIsHeld ? Held : Holder);
	Out.Hers = Clip(TEXT("Wrestling_Paired"), bHeIsHeld ? Holder : Held);
	Out.Row = PairingRowOf(TEXT("BackControl"));
	Out.bAnchorMe = !bHeIsHeld;   // anchored on the one holding, as the embrace was
	Out.bHeAttacks = !bHeIsHeld;
	Out.Say = bHeIsHeld ? FString(TEXT("YOU BREAK FREE!")) : FString::Printf(TEXT("%s SLIPS FREE!"), *W[Foe].Name.ToUpper());
	BoutSteps.Add(Out);
	KickOut = 0.0f;
	BeginBoutStep();
	CountText = Out.Say;
	EclipseCount(Out.Say, false);
	if (Sign)
	{
		Sign->SetText(FText::FromString(CountText));
	}
}

void AWrestlingMat::KickOutNow(bool bHeIsUnder)
{
	// The one underneath fought out: the rest of the count is dropped; the kick-out from where they
	// lie, then whoever was down gets up.
	UAnimSequence* Under = Clip(TEXT("Wrestling_Pin"), TEXT("Wrestling_Pin_Failure_Victim"));
	UAnimSequence* Over = Clip(TEXT("Wrestling_Pin"), TEXT("Wrestling_Pin_Failure_Attacker"));
	UAnimSequence* Rise = Clip(TEXT("Wrestling_LayOnBack"), TEXT("Wrestling_LayOnBack_GetUp02"));
	UAnimSequence* Wait = Clip(TEXT("Wrestling_Idle"), TEXT("Wrestling_Idle01"));
	BoutSteps.Reset();
	FBoutStep Out;
	Out.Mine = bHeIsUnder ? Under : Over;
	Out.Hers = bHeIsUnder ? Over : Under;
	Out.Ref = Clip(TEXT("Wrestling_Pin"), TEXT("Wrestling_Pin_Referee_End"));
	Out.Row = PairingRowOf(TEXT("Pin"));
	Out.bAnchorMe = bHeIsUnder;   // anchored on the one who is down, as the pin was
	Out.bHeAttacks = !bHeIsUnder;
	Out.Say = bHeIsUnder ? FString(TEXT("YOU KICK OUT!")) : FString::Printf(TEXT("%s KICKS OUT!"), *W[Foe].Name.ToUpper());
	BoutSteps.Add(Out);
	FBoutStep Up;
	Up.Mine = bHeIsUnder ? Rise : Wait;
	Up.Hers = bHeIsUnder ? Wait : Rise;
	Up.Row = INDEX_NONE;
	Up.bAnchorMe = true;
	Up.bHeAttacks = !bHeIsUnder;
	BoutSteps.Add(Up);
	KickOut = 0.0f;
	BeginBoutStep();
	CountText = Out.Say;   // at once, not as the step ends
	EclipseCount(Out.Say, false);
	if (Sign)
	{
		Sign->SetText(FText::FromString(CountText));
	}
}

void AWrestlingMat::BeginBoutStep()
{
	using namespace WrestleBoutDetail;
	HoldAge = 0.0f;
	bBoutSaid = false;
	USkeletalMeshComponent* Hers = MatchBody(Foe);
	if (BoutSteps.Num() == 0 || !Hers)
	{
		// Done: square up again where they stand.
		const FVector MyAt = HisFeet().GetLocation();
		const FVector HerAt = FeetNow(Foe).GetLocation();
		FVector Line = HerAt - MyAt;
		Line.Z = 0.0;
		if (!Line.IsNearlyZero())
		{
			BoutLine = Line.GetSafeNormal();
		}
		BoutCentre = MatTop() + (FVector(0.5 * (MyAt.X + HerAt.X), 0.5 * (MyAt.Y + HerAt.Y), MatZ)-MatTop()).GetClampedToMaxSize2D(140.);
		BoutGap = FMath::Clamp(static_cast<float>(Line.Size()), LockGap, SquaredGap);
		Balance = 0.0f;
		FoeFix = FVector::ZeroVector;
		if (UAnimSequence* Idle = Clip(TEXT("Wrestling_Idle"), TEXT("Wrestling_Idle01")))
		{
			PlayOn(Foe, Idle, true);
			PlayHim(Idle, true);
		}
		if (Sign)
		{
			Sign->SetText(FText::FromString(FString::Printf(TEXT("YOU  vs  %s"), *W[Foe].Name.ToUpper())));
		}
		Hold = EHold::Squared;
		UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout: up again, squared."));
		return;
	}
	BoutNow = BoutSteps[0];
	BoutSteps.RemoveAt(0);

	const FTransform MyFeet = HisFeet();
	const FTransform HerFeet = FeetNow(Foe);
	FTransform MyBody = RootAt(BoutNow.Mine, 0.0).Inverse() * MyFeet;
	FTransform HerBody = RootAt(BoutNow.Hers, 0.0).Inverse() * HerFeet;
	if (BoutNow.bFresh)
	{
		// A new fight: the meter starts empty. His cover counts as a takedown and tires her.
		KickOut = 0.0f;
		bWasShoving = false;
		FoeNextSurge = 1.0f;
		if (BoutNow.bHolding && !BoutNow.bEmbrace)
		{
			++Takedowns;
			// Fresh on his first takedown she is hard to hold (holding W alone loses her near "3").
			HerEscapeRate = FMath::Max(0.22f, 0.40f - 0.08f * static_cast<float>(Takedowns - 1));
		}
		else if (BoutNow.bHolding)
		{
			HerEscapeRate = FMath::Max(0.20f, 0.30f - 0.04f * static_cast<float>(Takedowns));
		}
		if (!BoutNow.bEmbrace)
		{
			CountText.Reset();   // the embrace's words give way to the count
		}
	}
	if (BoutNow.Row != INDEX_NONE)
	{
		// PairedBody(row, victim?, the other's body): the anchor's feet carry on, the other is
		// placed where the pack's demo stands her.
		if (BoutNow.bAnchorMe)
		{
			HerBody = PairedBody(BoutNow.Row, BoutNow.bHeAttacks, MyBody);
		}
		else
		{
			MyBody = PairedBody(BoutNow.Row, !BoutNow.bHeAttacks, HerBody);
		}
	}
	SetCorner(BoutNow.Kit,BoutNow.bHeAttacks?INDEX_NONE:Foe);
	if(BoutNow.Kit.Lead)
	{
		MyBody=BoutNow.bHeAttacks?BoutNow.Kit.LeadAt:BoutNow.Kit.OtherAt;
		HerBody=BoutNow.bHeAttacks?BoutNow.Kit.OtherAt:BoutNow.Kit.LeadAt;
	}
	PutHim(MyBody);
	PutBody(Foe, HerBody);
	PlayHim(BoutNow.Mine, false);
	if (BoutNow.Hers)
	{
		PlayOn(Foe, BoutNow.Hers, false);
	}
	// The referee kneels beside them, across from the line between the two bodies.
	if (BoutNow.Ref && RefBody)
	{
		const FVector Mid = 0.5 * (MyBody.GetLocation() + HerBody.GetLocation());
		FVector Across = FVector::CrossProduct(FVector::UpVector, HerBody.GetLocation() - MyBody.GetLocation());
		Across.Z = 0.0;
		Across = Across.IsNearlyZero() ? FVector::RightVector : Across.GetSafeNormal();
		const FVector RefAt = FVector(Mid.X, Mid.Y, MatZ) + Across * 120.0;
		PlayOn(2, BoutNow.Ref, false);
		PutBody(2, RootAt(BoutNow.Ref, 0.0).Inverse() * FeetFacing(RefAt, -Across));
	}
	BoutStepLen = FMath::Max(BoutNow.Mine ? BoutNow.Mine->GetPlayLength() : 0.0f, BoutNow.Hers ? BoutNow.Hers->GetPlayLength() : 0.0f);
	BoutStepLen = FMath::Max(BoutStepLen, 0.3f);
	if(BoutNow.Kit.Lead)
	{
		BoutStepLen=FMath::Max(BoutStepLen,float(BoutNow.Kit.Other->GetPlayLength())+BoutNow.Kit.Delay);
		if(BoutNow.Kit.Duration>0) BoutStepLen=BoutNow.Kit.Duration;
	}
	UE_LOG(LogSibeliusGame, Display, TEXT("[Wrestle] bout step: %s | %s | %s %s"),
		BoutNow.Mine ? *BoutNow.Mine->GetName() : TEXT("-"), BoutNow.Hers ? *BoutNow.Hers->GetName() : TEXT("-"),
		BoutNow.Ref ? *BoutNow.Ref->GetName() : TEXT("-"), *BoutNow.Say);
}
