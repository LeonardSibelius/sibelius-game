// Copyright Epic Games, Inc. All Rights Reserved.

#include "SibeliusGameCharacter.h"
#include "CrownArena.h"
#include "EclipseClub.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InteractorComponent.h"
#include "CodeVisionComponent.h"
#include "RefactorComponent.h"
#include "InventoryComponent.h"
#include "BuildComponent.h"
#include "BranchPIEComponent.h"
#include "BattleFormComponent.h"
#include "SwarmBenchSubsystem.h"
#include "EngulfComponent.h"
#include "GenerateComponent.h"    // Ch6 Generate driver
#include "GrokEndingSubsystem.h"
#include "SibeliusHUD.h"
#include "BattleArrival.h"        // BattleWonGrant
#include "ProgressionSubsystem.h"          // SIB-39 dev-overlay toggle
#include "JournalWidget.h"        // SIB-41 journal panel
#include "GameMenuWidget.h"       // FUN-8 Tab game menu
#include "NpcCouncilSession.h"    // the council meeting, opened from that menu
#include "GenerateRequestWidget.h" // SIB-30 P1 typed-request panel
#include "Framework/Application/SlateApplication.h" // hand the keyboard back on close
#include "Blueprint/UserWidget.h" // CreateWidget
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"       // EKeys / EInputEvent (debug branch keys)
#include "Kismet/KismetSystemLibrary.h" // SIB-42: Q-to-quit
#include "Kismet/GameplayStatics.h"     // O-to-office: OpenLevel
#include "Engine/World.h"               // GetMapName for the wander-world check
#include "TravelTransitionSubsystem.h"  // O-to-office travels through the transition cover
#include "ForestCinema.h"
#include "ForestHouseEntrance.h"        // the forest every story returns to (Home)
#include "Waterfront.h"                 // the opening pier: no memo, no [O]
#include "CathedralDoor.h"                // the attic door's travel rule, for the [Go] button
#include "BranchSubsystem.h"
#include "ProgressionSubsystem.h"       // FUN-1: the power gates + sauce cheats
#include "MrsHallSubsystem.h"           // SPINE Move 2 moment 1: the opening ticket
#include "TimerManager.h"
#include "SauceShop.h"                  // FUN-3: re-apply bought upgrades on spawn
#include "SauceBowl.h"                  // temple ritual: C claims a filled pot in reach
#include "Spaceport.h"                  // ...and at the spaceport, C is the pre-flight
#include "CompilePortal.h"              // ...and at a portal, C goes through
#include "VirtualHome.h"                // powers lent in an agent's virtual home
#include "EngineUtils.h"                // TActorIterator (the pot scan)
#include "NavigationInvokerComponent.h" // forest roads: navmesh bubbles around agents
#include "HAL/IConsoleManager.h"        // the temple's shadows (TempleShadows)
#include "SibeliusGame.h"

/* THE ARCHAIC TEMPLE DRAWS ITS SHADOWS THE OLD WAY (2026-10-24). Walt, in L_Archaic_Temple:
   "there are a million little gray spots appearing and disappearing as if rain is drying
   immediately. It is everywhere, on the statues too". Not its dust, not its marble: tried one
   at a time in his Play session, Lumen reflections off changed nothing, and virtual shadow maps
   off - "spots are gone". Olympus is built of non-Nanite meshes under waving pines, and the
   engine says so while he stands there ("[VSM] Non-Nanite Marking Job Queue overflow").

   So while the temple is the world, r.Shadow.Virtual.Enable is 0 and its lights cast ordinary
   shadow maps; every other level keeps virtual shadows. Set from the player's BeginPlay, which
   runs whether he travels in or Play starts there, and put back when the temple's world is
   cleaned up, so the editor and the next level get what they had.

   WITH CONSOLE PRIORITY. SetByCode came first, and the engine ignored it in the editor: the
   test that found the cause had set the same variable from the console, and a console setting
   outranks code for the rest of the session ("was ignored as it is lower priority"). */
namespace TempleShadows
{
	static int32 SavedVirtualShadows = INDEX_NONE;   // r.Shadow.Virtual.Enable before the temple
	static FDelegateHandle CleanupHandle;

	static void Restore()
	{
		if (SavedVirtualShadows != INDEX_NONE)
		{
			if (IConsoleVariable* Virtual = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable")))
			{
				Virtual->Set(SavedVirtualShadows, ECVF_SetByConsole);
			}
			SavedVirtualShadows = INDEX_NONE;
		}
		if (CleanupHandle.IsValid())
		{
			FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
			CleanupHandle.Reset();
		}
	}

	static void ApplyFor(UWorld* World)
	{
		if (!World || !World->GetMapName().Contains(TEXT("L_Archaic_Temple")))
		{
			Restore();
			return;
		}
		IConsoleVariable* Virtual = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
		if (!Virtual || SavedVirtualShadows != INDEX_NONE)
		{
			return;   // no such setting, or already off for this visit
		}
		SavedVirtualShadows = Virtual->GetInt();
		Virtual->Set(0, ECVF_SetByConsole);
		const TWeakObjectPtr<UWorld> Temple = World;
		CleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda(
			[Temple](UWorld* Cleaned, bool /*bSessionEnded*/, bool /*bCleanupResources*/)
			{
				if (Cleaned == Temple.Get())
				{
					Restore();
				}
			});
		UE_LOG(LogSibeliusGame, Display, TEXT("[TempleShadows] virtual shadow maps off in the temple (were %d)."),
			SavedVirtualShadows);
	}
}

ASibeliusGameCharacter::ASibeliusGameCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	// Navigation invoker: the huge World Partition forests generate navmesh
	// only in bubbles around invokers (see DefaultEngine.ini) — the player
	// carries one so AI goals at the player's feet are always on the mesh.
	UNavigationInvokerComponent* NavInvoker =
		CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(4000.f, 6000.f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Interactor: camera line-trace + E-to-Interact (input bound below)
	InteractorComponent = CreateDefaultSubobject<UInteractorComponent>(TEXT("InteractorComponent"));

	// Code Vision: single source of truth for Ch1 reveal state (SIB-25, input bound below)
	CodeVisionComp = CreateDefaultSubobject<UCodeVisionComponent>(TEXT("CodeVisionComp"));

	// Refactor: Ch2 selection + trigger; lives on the pawn so there's no find-the-player race (SIB-26)
	RefactorComp = CreateDefaultSubobject<URefactorComponent>(TEXT("RefactorComp"));

	// Compile (Ch3): inventory is the single resource authority; build driver scans for proximate sites.
	// Both pawn-owned so neither has to find the player (SIB-27, generalizing the Ch1/R7 lesson).
	InventoryComp = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComp"));
	BuildComp = CreateDefaultSubobject<UBuildComponent>(TEXT("BuildComp"));

	// Ch4 Test-Drive (SIB-36): PIE consumer of UBranchSubsystem (debug keys + signals)
	BranchPIEComp = CreateDefaultSubobject<UBranchPIEComponent>(TEXT("BranchPIEComp"));

	// Ch6 Generate (SIB-30): typed-request budget + catalog + resolve-and-spawn.
	GenerateComp = CreateDefaultSubobject<UGenerateComponent>(TEXT("GenerateComp"));

	// Battle form: the avatar for the meadow fight. Costs nothing until entered - the
	// boom and camera are built on first use, and Greystone is a soft pointer, so an
	// office-only session never loads a 300 MB hero it is not going to show.
	BattleFormComp = CreateDefaultSubobject<UBattleFormComponent>(TEXT("BattleFormComp"));
	EngulfComp = CreateDefaultSubobject<UEngulfComponent>(TEXT("EngulfComp"));

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

void ASibeliusGameCharacter::BeginPlay()
{
	Super::BeginPlay();

	TempleShadows::ApplyFor(GetWorld());   // the Archaic Temple without virtual shadow maps
	AForestHouseEntrance::PlayerArrived(this);   // the forest's hints: the house, then the Home key

	// FUN-3: purchased upgrades land on the fresh components (which just spawned
	// with authored defaults, so this is exact — never a double apply).
	FSauceShop::ApplyPersistentPurchases(this);

	ScheduleOpeningTicket();

	/* SPINE moment 2+: she notices the first time you USE each power.
	   One subscription rather than six call sites. OnPowerVerbUsed is the gated-input
	   chokepoint (see FinaleAltar.h) — it fires only when a press actually did something,
	   so she never reacts to a power the gate refused. Reacting to something that did not
	   happen would be worse than saying nothing. */
	OnPowerVerbUsed.AddUObject(this, &ASibeliusGameCharacter::HandlePowerUsedForHall);

	/* WALKING IN IS THE WHOLE REQUIREMENT. Standing in the cafe at all is what moves Nyra
	   on to her second speech — no purchase, no trigger volume, no exit hook. Leaving the
	   deli reloads L_City, and she reads this grant when she gets there, so "waiting for
	   him outside" needs nothing more than a flag that was already true.

	   RemovePIEPrefix, or this is true in a packaged build and false in PIE, which is the
	   worst way round for finding out. */
	if (const UWorld* World = GetWorld())
	{
		if (FName(*UWorld::RemovePIEPrefix(World->GetMapName())) == CafeLevelName)
		{
			if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
			{
				Progression->ClaimOneTimeGrant(DeliVisitedGrant);
			}
		}
	}
}

void ASibeliusGameCharacter::HandlePowerUsedForHall(EPowerVerb Verb)
{
	// Stable token per verb. Local switch rather than a file-scope helper: generic names
	// at namespace scope collide across a unity blob (the ProceduralPcm.h lesson).
	const TCHAR* Token = nullptr;
	switch (Verb)
	{
	case EPowerVerb::CodeVision: Token = TEXT("CodeVision"); break;
	case EPowerVerb::Refactor:   Token = TEXT("Refactor");   break;
	case EPowerVerb::Compile:    Token = TEXT("Compile");    break;
	case EPowerVerb::TestDrive:  Token = TEXT("TestDrive");  break;
	case EPowerVerb::Deploy:     Token = TEXT("Deploy");     break;
	case EPowerVerb::Generate:   Token = TEXT("Generate");   break;
	default: return;
	}

	UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (!Progression)
	{
		return;
	}

	/* Once per power, per save, on the existing saved grant machinery. Its OWN key, not
	   the tutorial's: Tutorial.Vision is already claimed on any save where the player has
	   used Vision, so reusing it would mean she stayed silent forever on every existing
	   save. */
	if (!Progression->ClaimOneTimeGrant(FName(*FString::Printf(TEXT("Hall.FirstUse.%s"), Token))))
	{
		return;
	}

	/* CODE VISION'S MEMOIR HAS NEVER BEEN SEEN BY ANYBODY.
	   The unlock ceremony shows Walt's message to the matching employer, but it hangs off
	   UProgressionSubsystem::UnlockPower, which only broadcasts when a verb is NEWLY
	   unlocked — and Code Vision is already set in a fresh save's default UnlockedMask.
	   So SAIC 1988, the FIRST of the eight and the one about seeing what code could be,
	   has never fired in any build. It fires here instead, on the first use, which is when
	   the power becomes real to the player.

	   It also reads well against Mrs. Hall's reply below: his line to a former employer at
	   the bottom of the screen, her dismissal at the top. */
	APlayerController* PC = Cast<APlayerController>(GetController());
	ASibeliusHUD* Hud = PC ? Cast<ASibeliusHUD>(PC->GetHUD()) : nullptr;
	if (Hud && Verb == EPowerVerb::CodeVision)
	{
		Hud->ShowMemoir(PowerVerbMemoir(Verb));
	}

	// Silent (with a log line) for any verb whose line is not written yet — see
	// Content/Data/MrsHallStory.csv and the RequiredReasons list in GenerateSmokeTest.
	if (UMrsHallSubsystem* Hall = UMrsHallSubsystem::Get(this))
	{
		Hall->Say(FName(*FString::Printf(TEXT("Power.%s"), Token)));
	}

	/* THE FIRST CLUE, AND IT IS HERS.
	
	   Walt, asked whose voice should plant the battle: "hers." Right - a warning from the
	   antagonist is a threat, where the same information from an ally is a quest marker.
	   She is not telling him about the Architects. She is telling him they are above him.
	
	   ONCE, at the second power, so it lands after the game has a shape and long before
	   the cathedral machine means anything. The word has to be old by the time it matters:
	   she says "Architects" here, the meter under the reels says it later, and the door
	   says it last. None of those work if the first one is also the first time. */
	if (Progression->GetStateForRead().NumUnlocked() >= 2)
	{
		if (Progression->ClaimOneTimeGrant(TEXT("Hall.Architects")))
		{
			if (UMrsHallSubsystem* Hall = UMrsHallSubsystem::Get(this))
			{
				Hall->Say(TEXT("Ticket.Architects"));
			}
		}
	}
}

void ASibeliusGameCharacter::ScheduleOpeningTicket()
{
	/* MOMENT 1 (docs/SPINE.md Move 2): the job.
	   The player wakes in the living room already holding Code Vision and owning nothing
	   else. Before this, nobody wanted anything from him — which is why the game read as
	   a tour. Mrs. Hall hands him a ticket against the legacy system and forbids the one
	   thing that would help, and every room after has a reason to be entered. */

	UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (!Progression)
	{
		return;   // headless / no save — nothing to schedule
	}

	// A direct Grok visit, including the suite preview, must leave the assignment for the house.
	if (GetWorld() && UWorld::RemovePIEPrefix(GetWorld()->GetMapName()) == TEXT("L_Grok"))
	{
		return;
	}

	/* Not on the waterfront or in the forest (2026-12-13): the game begins there now, and her memo
	   about the legacy system landed on the pier while Isla was talking. It waits, unclaimed, for
	   the living room, where the job is. */
	if ((Eclipse::InClub(GetWorld()) || Crown::Inside(GetWorld())) || SibeliusWaterfront::IsWaterfront(GetWorld()) || AForestHouseEntrance::IsForest(GetWorld()))
	{
		return;
	}

	/* Only for a player who has not earned anything yet. A fresh state holds Code Vision
	   and nothing more, so NumUnlocked() > 1 means this is a save in progress: claim the
	   grant silently so a returning player is never handed "here is your first assignment"
	   halfway through the game. */
	if (Progression->GetStateForRead().NumUnlocked() > 1)
	{
		Progression->ClaimOneTimeGrant(TEXT("Hall.Ticket"));
		return;
	}

	if (!Progression->ClaimOneTimeGrant(TEXT("Hall.Ticket")))
	{
		return;   // already delivered on this save
	}

	// A beat before she speaks. The player needs a moment to find their feet and read the
	// objective line before the first thing that happens to them is their boss.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(OpeningTicketTimer, this,
			&ASibeliusGameCharacter::DeliverOpeningTicket, OpeningTicketDelay, /*bLoop=*/false);
	}
}

void ASibeliusGameCharacter::DeliverOpeningTicket()
{
	// Keep the first assignment and its voice-over until after a screening.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (Cast<AForestCinema>(PC->GetViewTarget()))
		{
			GetWorldTimerManager().SetTimer(OpeningTicketTimer, this,
				&ASibeliusGameCharacter::DeliverOpeningTicket, 2.f, false);
			return;
		}
	}
	if (UMrsHallSubsystem* Hall = UMrsHallSubsystem::Get(this))
	{
		Hall->Say(TEXT("Ticket"));
	}
}

void ASibeliusGameCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ASibeliusGameCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ASibeliusGameCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASibeliusGameCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASibeliusGameCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ASibeliusGameCharacter::LookInput);

		// Interacting (E) - mirrors how the other actions are wired
		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &ASibeliusGameCharacter::DoInteract);
		}

		// Code Vision (hold) - Started reveals, Completed restores. FUN-1: routes
		// through the character's power gate (Completed stays ungated — releasing
		// the key must always restore, whatever the unlock state).
		if (CodeVisionAction && CodeVisionComp)
		{
			EnhancedInputComponent->BindAction(CodeVisionAction, ETriggerEvent::Started, this, &ASibeliusGameCharacter::OnCodeVisionStarted);
			EnhancedInputComponent->BindAction(CodeVisionAction, ETriggerEvent::Completed, this, &ASibeliusGameCharacter::OnCodeVisionCompleted);
		}

		// Refactor (R) - Started toggles whatever refactorable is under the crosshair (FUN-1: gated)
		if (RefactorAction && RefactorComp)
		{
			EnhancedInputComponent->BindAction(RefactorAction, ETriggerEvent::Started, this, &ASibeliusGameCharacter::OnRefactorPressed);
		}

		// Build (B) - Started builds the proximate affordable site (FUN-1: gated on the Compile verb)
		if (BuildAction && BuildComp)
		{
			EnhancedInputComponent->BindAction(BuildAction, ETriggerEvent::Started, this, &ASibeliusGameCharacter::OnBuildPressed);
		}
	}
	else
	{
		UE_LOG(LogSibeliusGame, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}

	// Debug branch keys (raw BindKey works regardless of Enhanced Input). Number row,
	// not the F-row (F8 collided with the editor's Eject/Possess) and not gizmo keys
	// 1-5: 6 Enter · 7 Merge · 8 Discard (Ch4 branch ops) · 9 Clear deploy save (dev) ·
	// 0 Deploy (Ch5).
	// FUN-1: 6/7/8 gate on Test-Drive and 0 on Deploy; 9 (clear-deploy) stays an
	// ungated dev key.
	if (BranchPIEComp)
	{
		PlayerInputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ASibeliusGameCharacter::OnBranchEnterPressed);
		PlayerInputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ASibeliusGameCharacter::OnBranchMergePressed);
		PlayerInputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &ASibeliusGameCharacter::OnBranchDiscardPressed);
		PlayerInputComponent->BindKey(EKeys::Nine, IE_Pressed, BranchPIEComp.Get(), &UBranchPIEComponent::Debug_ClearDeploy);
		PlayerInputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &ASibeliusGameCharacter::OnDeployPressed);
	}

	// SIB-39 dev-overlay toggle: H (hide/help). V was taken by Code Vision; H is free
	// and off the F-row, gizmo keys 1-5, the 6-9/0 branch block, and F/E/V/R/B/WASD.
	PlayerInputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASibeliusGameCharacter::ToggleDevOverlay);

	// THE WAY HOME (Walt, 2026-12-10: "some universal key to get back to the forest from any future
	// sub-game"): Home, unused anywhere else, returns to the forest from any level but the forest.
	PlayerInputComponent->BindKey(EKeys::Home, IE_Pressed, this, &ASibeliusGameCharacter::OnHomePressed);

	// SIB-41 journal/story panel toggle: J.
	PlayerInputComponent->BindKey(EKeys::J, IE_Pressed, this, &ASibeliusGameCharacter::ToggleJournal);

	// FUN-8 game menu (STATUS/CONTROLS): M, plus Tab as a courtesy. M is primary
	// because Slate claims Tab for focus navigation and PIE eats it before raw
	// BindKey ever sees it (Walt: "i press tab and nothing happens") — Tab may
	// still work in a packaged build, so both stay bound.
	PlayerInputComponent->BindKey(EKeys::M, IE_Pressed, this, &ASibeliusGameCharacter::ToggleGameMenu);
	PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASibeliusGameCharacter::ToggleGameMenu);

	// SIB-30 P1 generate/ask panel toggle: G.
	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ASibeliusGameCharacter::ToggleGenerate);

	// SIB-42: Q to quit, double-press confirm. Packaged builds had NO exit
	// (Walt alt-tabbed to Task Manager like a hostage).
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ASibeliusGameCharacter::RequestQuit);

	// Wander-world return: O -> back to the office. Raw BindKey (no Input Action / IMC),
	// same as H/J/G/Q above. ReturnToOffice no-ops unless we're standing in a wander world,
	// so the binding is harmless in the office / other levels.
	PlayerInputComponent->BindKey(EKeys::O, IE_Pressed, this, &ASibeliusGameCharacter::ReturnToOffice);

	// [>] to the city, bound beside O because they are the same kind of key: a world to
	// travel to, live everywhere, harmless where it does not apply. PERIOD is the
	// binding and ">" is the label - the same physical key, and the keycap says both,
	// so the prompt can use the arrow that means onward while the press stays easy.
	PlayerInputComponent->BindKey(EKeys::Period, IE_Pressed, this, &ASibeliusGameCharacter::GoToCity);

	// New Game: N, double-press confirm (Q-quit pattern) — the player-facing
	// ResetProgression. (N is free here; the Carousel level's N lives on a
	// different pawn.)
	PlayerInputComponent->BindKey(EKeys::N, IE_Pressed, this, &ASibeliusGameCharacter::RequestNewGame);

	// The battle, on keys - see the header. 3/4/5 were free; 6-0 are the branch ops.
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ASibeliusGameCharacter::Debug_BattleToggle);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ASibeliusGameCharacter::Debug_SpawnLegion);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASibeliusGameCharacter::Debug_ClearLegion);
}


void ASibeliusGameCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void ASibeliusGameCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void ASibeliusGameCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ASibeliusGameCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void ASibeliusGameCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void ASibeliusGameCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void ASibeliusGameCharacter::DoInteract()
{
	if (Crown::Inside(GetWorld())) return;
	// Silent, unlike the powers above. E is the most-pressed key in the game and a
	// failed interact already does nothing visible in normal play — no prompt, no
	// interaction — so a toast on every stray press in a fight would be the noise.
	if (AreCameraPowersSuspended())
	{
		return;
	}

	if (InteractorComponent)
	{
		InteractorComponent->TryInteract();
	}
}

void ASibeliusGameCharacter::ToggleDevOverlay()
{
	if ((Eclipse::InClub(GetWorld()) || Crown::Inside(GetWorld()))) return;
	ASibeliusHUD::bOverlayVisible = !ASibeliusHUD::bOverlayVisible;
}

void ASibeliusGameCharacter::RequestQuit()
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Now - LastQuitPressTime <= 2.0f)
	{
		UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		return;
	}
	LastQuitPressTime = Now;

	// Unlike the New Game and power-refusal messages below, this one had NO HUD path at
	// all — so in a shipped build Q did nothing visible the first time, and quit the game
	// the second. The confirmation the double-press relies on was never on screen.
	ASibeliusHUD::Toast(this, TEXT("Press Q again to quit"), 2.0f, SibeliusToast::Prize);
}

void ASibeliusGameCharacter::RequestNewGame()
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Now - LastNewGamePressTime <= 3.0f)
	{
		LastNewGamePressTime = -100.0f;
		if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
		{
			Progression->ResetProgression();   // powers, sauce, claims, purchases + save file
		}
		if (BranchPIEComp)
		{
			BranchPIEComp->Debug_ClearDeploy();   // deployed world edits too — authored-clean
		}
		UTravelTransitionSubsystem::Travel(this, TEXT("L_Office_v02"));   // home, fresh
		return;
	}
	LastNewGamePressTime = Now;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ASibeliusHUD* HUD = Cast<ASibeliusHUD>(PC->GetHUD()))
		{
			HUD->ShowBanner(TEXT("NEW GAME — press N again to ERASE ALL PROGRESS"), 3.0f);
			return;
		}
	}
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(0xACE0F3, 3.0f, FColor::Orange, TEXT("NEW GAME - press N again to ERASE ALL PROGRESS"));
	}
}

bool ASibeliusGameCharacter::IsAwayFromOfficeLevelName(const FString& RawLevelName) const
{
	// UWorld::GetMapName() KEEPS the PIE streaming prefix in PIE ("UEDPIE_0_L_AI_Temple");
	// strip it so PIE and a packaged build compare equal. Away == anything but the office.
	return FName(*UWorld::RemovePIEPrefix(RawLevelName)) != OfficeLevelName;
}

bool ASibeliusGameCharacter::IsAwayFromOffice() const
{
	const UWorld* World = GetWorld();
	return World && IsAwayFromOfficeLevelName(World->GetMapName());
}

void ASibeliusGameCharacter::ReturnToOffice()
{
	// O acts in EVERY away-from-office level (forest, temple, cathedral, future worlds); in
	// the office it's a no-op, so a single press is safe to leave bound everywhere.
	// Not from the forest: the way in there is the house, Kaia's intro and all (Walt, 2026-12-10).
	if (IsAwayFromOffice() && !(Eclipse::InClub(GetWorld()) || Crown::Inside(GetWorld())) && !AForestHouseEntrance::IsForest(GetWorld()) && !SibeliusWaterfront::IsWaterfront(GetWorld()))
	{
		/* From Isla's keep it lands in the attic, by her portal (Walt, 2026-10-24: "can you
		   make the [O] return to office actually return to the attic?"). The attic's
		   PlayerStart wears the tag (place_home_portal.py); without it the default start. */
		const UWorld* World = GetWorld();
		const bool bFromIslasKeep = World && World->GetMapName().Contains(TEXT("L_IslaKeep"));
		UTravelTransitionSubsystem::Travel(this, OfficeLevelName,
			bFromIslasKeep ? FName(TEXT("AtticFromIsla")) : NAME_None);
	}
}

TArray<FName> ASibeliusGameCharacter::OpenTravelDestinations() const
{
	TArray<FName> Open;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Open;
	}
	const FName Here(*UWorld::RemovePIEPrefix(World->GetMapName()));
	if (Here != OfficeLevelName)
	{
		Open.Add(OfficeLevelName);   // what [O] does
	}
	if (IsCityOpen(this) && Here != CityLevelName)
	{
		Open.Add(CityLevelName);     // what [>] does
	}

	/* THE CATHEDRAL, BY THE ATTIC DOOR'S OWN RULES (Walt, 2026-09-23). A placed door can be
	   set to appear only after Generate is used, and nothing in code says whether this one
	   is — so the button takes the strict reading: only once he OWNS Generate. And never
	   while Test-Drive branches are open, which the door itself refuses ("Merge or discard
	   your branches before ascending"): travel would strand the snapshot stack. */
	static const FName CathedralLevelName(TEXT("L_Cathedral"));
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (Here != CathedralLevelName
		&& Progression && Progression->IsUnlocked(EPowerVerb::Generate)
		&& ACathedralDoor::IsTravelAllowed(World->GetSubsystem<UBranchSubsystem>()))
	{
		Open.Add(CathedralLevelName);
	}
	return Open;
}

bool ASibeliusGameCharacter::TravelFromChat(FName LevelName)
{
	/* ASKED AGAIN AT THE CLICK, not trusted from when the offer was made: the button can sit
	   on screen while things change, and the server's word is never the authority here. */
	if (!OpenTravelDestinations().Contains(LevelName))
	{
		return false;
	}
	UTravelTransitionSubsystem::Travel(this, LevelName);
	return true;
}

/* IS THE CITY OPEN? One question, one answer, asked by both the key and the menu.

   Static and world-context-based so UGameMenuWidget can ask it without a pawn - the
   CONTROLS tab greys the [>] row using this exact call, which means the list can never
   drift out of step with what the key actually does. */
bool ASibeliusGameCharacter::IsCityOpen(const UObject* WorldContext)
{
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(WorldContext);
	return Progression && Progression->HasClaimedGrant(ABattleArrival::BattleWonGrant);
}

const FName ASibeliusGameCharacter::DeliVisitedGrant(TEXT("City.Deli"));

bool ASibeliusGameCharacter::HasVisitedDeli(const UObject* WorldContext)
{
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(WorldContext);
	return Progression && Progression->HasClaimedGrant(DeliVisitedGrant);
}

/* [>] - AND WHEN IT REFUSES, IT SAYS WHERE TO GO NEXT.

   Walt: "I want the player to know that a city is waiting."

   A locked key that says "locked" teaches nothing. This one names the obstacle AND the
   next move, and which sentence you get depends on how far along you actually are:

     never paid the toll -> the cathedral machine is the next thing to do
     toll paid, army up  -> the Architects are the next thing to do

   IsBattleQualified is the same meter the toll door hangs on, so these two sentences
   can never disagree with the door the player is looking for. */
void ASibeliusGameCharacter::GoToCity()
{
	if (IsCityOpen(this))
	{
		const UWorld* World = GetWorld();
		if (World && FName(*UWorld::RemovePIEPrefix(World->GetMapName())) == CityLevelName)
		{
			return;   // already there; a second press should not reload the level
		}
		UTravelTransitionSubsystem::Travel(this, CityLevelName);
		return;
	}

	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	const bool bTollPaid = Progression && Progression->GetStateForRead().IsBattleQualified();

	ASibeliusHUD::Toast(this, bTollPaid
		? TEXT("A CITY IS WAITING - THE ARCHITECTS ARE STILL STANDING")
		: TEXT("A CITY IS WAITING BEYOND THE ARCHITECTS - THE CATHEDRAL MACHINE OPENS THE WAY"),
		4.0f, SibeliusToast::Warn);
}

void ASibeliusGameCharacter::ToggleJournal()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	// Open -> close.
	if (JournalWidget && JournalWidget->IsInViewport())
	{
		JournalWidget->RemoveFromParent();
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		return;
	}

	// Create once, then show. Reload the narrative each open so edits show live in PIE.
	if (!JournalWidget)
	{
		JournalWidget = CreateWidget<UJournalWidget>(PC, UJournalWidget::StaticClass());
	}
	if (JournalWidget)
	{
		JournalWidget->AddToViewport(50);      // builds the Slate tree (NativeConstruct loads once)
		JournalWidget->RefreshFromNarrative(); // reload each open — BodyText is valid now

		// Show the cursor + UI input so the scroll box is usable; J still closes it.
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(JournalWidget->TakeWidget());
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
}

void ASibeliusGameCharacter::ToggleGameMenu()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	UE_LOG(LogSibeliusGame, Display, TEXT("[GameMenu] toggle (open=%s)"),
		(GameMenuWidget && GameMenuWidget->IsInViewport()) ? TEXT("true") : TEXT("false"));

	// Open -> close (mirrors ToggleJournal).
	if (GameMenuWidget && GameMenuWidget->IsInViewport())
	{
		GameMenuWidget->CloseMenu();
		return;
	}

	if (!GameMenuWidget)
	{
		GameMenuWidget = CreateWidget<UGameMenuWidget>(PC, UGameMenuWidget::StaticClass());
	}
	if (GameMenuWidget)
	{
		GameMenuWidget->AddToViewport(55);

		// UIOnly + focus so Tab/Esc land in the widget's NativeOnKeyDown and the
		// tab buttons are clickable (the shop's pattern).
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(GameMenuWidget->TakeWidget());
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
		GameMenuWidget->SetFocus();
	}
}

void ASibeliusGameCharacter::OpenCouncil()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !UNpcCouncilSession::IsAvailable())
	{
		return;
	}

	// The menu hands over to the meeting; Close gives input back to the game, not the menu.
	if (GameMenuWidget && GameMenuWidget->IsInViewport())
	{
		GameMenuWidget->CloseMenu();
	}

	if (!CouncilSession)
	{
		CouncilSession = NewObject<UNpcCouncilSession>(this);
	}
	CouncilSession->Open(PC);
}

void ASibeliusGameCharacter::ToggleGenerate()
{
	// G on Grok used to build the Sibelius Hotel. It builds itself on arrival now
	// (UGrokEndingSubsystem::OnWorldBeginPlay), and G is the same film key there as anywhere.
	/* THE KEY ARRIVED — say so before anything can swallow it.

	   "now G does nothing no matter how many times I press it" has two completely
	   different causes and no way to tell them apart from the outside: either the
	   keypress never reaches this function (focus, binding, input mode), or it arrives
	   and something below returns early. One line settles which half to look in, and it
	   costs a log entry per press of one key. */
	const bool bHaveWidget = (GenerateWidget != nullptr);
	const bool bInViewport = bHaveWidget && GenerateWidget->IsInViewport();
	UE_LOG(LogTemp, Display,
		TEXT("[Generate] G pressed. widget=%d inViewport=%d visible=%d"),
		bHaveWidget ? 1 : 0, bInViewport ? 1 : 0,
		(bHaveWidget && GenerateWidget->GetVisibility() != ESlateVisibility::Collapsed) ? 1 : 0);

	// FUN-1: the Generate verb must be earned before the panel opens. (Closing an
	// already-open panel is below this gate and unreachable while locked.)
	if (!CheckPowerUnlocked(EPowerVerb::Generate))
	{
		UE_LOG(LogTemp, Display, TEXT("[Generate] G refused by the power gate."));
		return;
	}
	OnPowerVerbUsed.Broadcast(EPowerVerb::Generate);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	// Open -> close.
	if (GenerateWidget && GenerateWidget->IsInViewport()
		&& GenerateWidget->GetVisibility() != ESlateVisibility::Collapsed)
	{
		CloseGenerate();
		return;
	}

	// Create once; reuse (toggle visibility, never destroy mid-callback).
	if (!GenerateWidget)
	{
		GenerateWidget = CreateWidget<UGenerateRequestWidget>(PC, UGenerateRequestWidget::StaticClass());
		if (GenerateWidget)
		{
			GenerateWidget->OnSubmit.BindUObject(this, &ASibeliusGameCharacter::HandleGenerateSubmit);
			GenerateWidget->OnCancel.BindUObject(this, &ASibeliusGameCharacter::CloseGenerate);
		}
	}
	if (GenerateWidget)
	{
		if (!GenerateWidget->IsInViewport())
		{
			GenerateWidget->AddToViewport(60);
		}
		GenerateWidget->SetVisibility(ESlateVisibility::Visible);

		// UIOnly so keystrokes enter the text box and WASD no longer moves the pawn.
		// Focus the text box's live Slate widget specifically. (In UIOnly the game won't
		// get G/Esc — the panel closes itself: Esc in its OnKeyDown, or Enter-submit.)
		FInputModeUIOnly Mode;
		if (TSharedPtr<SWidget> InputSlate = GenerateWidget->GetInputSlate())
		{
			Mode.SetWidgetToFocus(InputSlate);
		}
		else
		{
			Mode.SetWidgetToFocus(GenerateWidget->TakeWidget());
		}
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);

		GenerateWidget->FocusInput(); // also SetKeyboardFocus on the text box
	}
}

void ASibeliusGameCharacter::HandleGenerateSubmit(const FString& Text)
{
	if (GenerateComp)
	{
		GenerateComp->SubmitRequest(Text);
	}
	CloseGenerate();
}

void ASibeliusGameCharacter::CloseGenerate()
{
	if (GenerateWidget)
	{
		GenerateWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}

	/* GIVE THE KEYBOARD BACK TO THE GAME, not just the input MODE (Walt, 2026-09-02).

	   "my wasd does not work - also, I have always had to press G twice to get the
	   prompt throughout the game."

	   Those are one bug, and it has been in the game since Generate shipped.
	   SetInputMode(GameOnly) changes how the PLAYER CONTROLLER routes input; it does not
	   move Slate's keyboard focus, which is still sitting in the panel's text box. The
	   box is Collapsed rather than removed - deliberately, so a callback never destroys
	   the widget that is calling it - and a collapsed widget can still hold focus.

	   So every keystroke after the first Generate went into an invisible text field.
	   WASD did nothing. G did nothing either, until a press finally shook focus loose,
	   which is why it always took two - and why Walt learned to double-tap it and
	   assumed that was how the game worked.

	   SetAllUserFocusToGameViewport is the other half of SetInputMode and is easy to
	   omit because the symptom looks like an input-binding problem rather than a focus
	   one. Guarded on IsInitialized so the headless smoke gates, which have no Slate
	   application at all, do not fault here. */
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

// --- FUN-1: the power gate + gated input handlers -------------------------

/* BATTLE FORM CLOSES THE POWERS, and this is the second half of a change whose first
   half shipped without it. UBattleFormComponent suspends the TARGETING tick — no
   prompt, no highlight, no refactor target — but the input bindings live here and call
   straight through, so until now R in battle form still rolled the menagerie on
   whatever was over his shoulder. BattleFormComponent.h said so in writing rather than
   leaving it to be discovered. Now it is shut.

   ONE CHECK, at the place three of the four powers already funnel through. Interact is
   the fourth and never came this way (it was never gated on progression), so it makes
   the same call by hand. */
bool ASibeliusGameCharacter::AreCameraPowersSuspended() const
{
	return BattleFormComp && BattleFormComp->IsInBattleForm() && BattleFormComp->bSuspendCameraPowers;
}

bool ASibeliusGameCharacter::CheckPowerUnlocked(EPowerVerb Verb) const
{
	/* A DIFFERENT REFUSAL FROM THE PROGRESSION ONE, and it must not borrow its words.
	   "REFACTOR IS NOT YET YOURS" is about what he has earned; this is about where the
	   camera is standing. Telling a player he has not earned a power he used ten seconds
	   ago in the office would read as exactly the bug that banner exists to prevent.

	   Short and quiet, too: in a fight this fires on a mis-press, and a three-and-a-half
	   second banner across the middle of a battle is worse than the mis-press was. */
	if (AreCameraPowersSuspended())
	{
		ASibeliusHUD::Toast(this, TEXT("NOT IN THIS BODY"), 1.5f, SibeliusToast::Warn);
		return false;
	}

	/* LENT BY THE PLACE (VirtualHome.h). In an agent's virtual home her power works whether
	   or not he has earned it: Kaia, at home, "can Refactor it as I please", and so can he.
	   Nothing is written to the save - back in the house the gate below decides again. */
	if (AVirtualHome::LendsPower(this, Verb))
	{
		return true;
	}

	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (!Progression || Progression->IsUnlocked(Verb))
	{
		// No subsystem (headless/teardown) fails open: gating is a game-feel
		// feature, never something that should brick a session or a smoke test.
		return true;
	}
	// Walt's first playtest lesson: a small top-left line drowns under the dev
	// overlay and the refusal reads as a bug. Use the HUD's centered ceremony
	// banner so the player can't miss WHY nothing happened.
	const FString Refusal = FString::Printf(TEXT("%s IS NOT YET YOURS — SEEK THE PLACE IT IS GRANTED"),
		*PowerVerbDisplayName(Verb));
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ASibeliusHUD* HUD = PC ? Cast<ASibeliusHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowBanner(Refusal, 3.5f);
	}
	else if (GEngine)
	{
		// Stable key per verb so mashing the key updates one line instead of stacking.
		GEngine->AddOnScreenDebugMessage(0xF0B0 + static_cast<uint64>(Verb), 3.0f, FColor::Orange, Refusal);
	}
	return false;
}

void ASibeliusGameCharacter::OnCodeVisionStarted()
{
	if (CodeVisionComp && CheckPowerUnlocked(EPowerVerb::CodeVision))
	{
		CodeVisionComp->ActivateCodeVision();
		OnPowerVerbUsed.Broadcast(EPowerVerb::CodeVision);
		if (UWorld* World = GetWorld())
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				if (UProgressionSubsystem* Progression = GI->GetSubsystem<UProgressionSubsystem>())
				{
					Progression->ClaimOneTimeGrant(TEXT("Tutorial.Vision"));
				}
			}
		}
	}
}

void ASibeliusGameCharacter::OnCodeVisionCompleted()
{
	// Deliberately ungated: key-up must always restore normal vision.
	if (CodeVisionComp)
	{
		CodeVisionComp->DeactivateCodeVision();
	}
}

void ASibeliusGameCharacter::OnRefactorPressed()
{
	if (!RefactorComp)
	{
		return;
	}

	/* AN AGENT IS FAIR GAME FROM THE FIRST MINUTE (Walt, 2026-10-13, after a new game showed no
	   [R] on the office agents: "Yes, from the start"). Her next shape needs no earned power, so
	   it is asked for before the gate; everything else R does still waits for it below. Only a
	   use the gate would have allowed counts as using the power: before Refactor is his, Mrs.
	   Hall and the finale rite hear nothing. */
	if (!AreCameraPowersSuspended() && RefactorComp->TryAgentStandIn())
	{
		if (HasPowerQuietly(EPowerVerb::Refactor))
		{
			OnPowerVerbUsed.Broadcast(EPowerVerb::Refactor);
		}
		return;
	}

	if (CheckPowerUnlocked(EPowerVerb::Refactor))
	{
		RefactorComp->TriggerRefactor();
		OnPowerVerbUsed.Broadcast(EPowerVerb::Refactor);
	}
}

bool ASibeliusGameCharacter::HasPowerQuietly(EPowerVerb Verb) const
{
	if (AVirtualHome::LendsPower(this, Verb))
	{
		return true;
	}
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	return !Progression || Progression->IsUnlocked(Verb);   // fails open, as the gate does
}

void ASibeliusGameCharacter::OnBuildPressed()
{
	/* A PORTAL HE IS LOOKING AT GOES FIRST (CompilePortal.h). The attic-key orb below
	   claims C anywhere within 2.5 m of itself and it stands near the front door, so with
	   the portal there Walt's first C at "[C] go through" answered "THE ATTIC KEY NEEDS 2
	   BOOKS". The prompt on screen says which thing the press is for, so when that prompt
	   is the portal's, the portal answers - through the Compile check, which is its gate
	   (earn Compile from Elise upstairs first). */
	if (ACompilePortal* Portal = InteractorComponent ? Cast<ACompilePortal>(InteractorComponent->GetFocusedActor()) : nullptr)
	{
		if (CheckPowerUnlocked(EPowerVerb::Compile) && Portal->TryClaim(this, /*bLookedAt=*/true))
		{
			OnPowerVerbUsed.Broadcast(EPowerVerb::Compile);
		}
		return;
	}

	// The library alcove orb is the attic key, not a COMPILE site.
	if (BuildComp && BuildComp->TryTakeNearbyAtticKey())
	{
		return;
	}

	if (!CheckPowerUnlocked(EPowerVerb::Compile))
	{
		return;
	}

	/* A PORTAL WITHIN REACH, looked at or not. After the unlock check on purpose: the
	   portal down the hall from the start is the reason to earn Compile from Elise, and the
	   refusal banner above is the whole of its gate. It claims only within a few metres -
	   AND YIELDS TO A BUILD SITE IN REACH, as the spaceport does below: the AI city's portal
	   at the end of the upstairs hall (2026-10-22) stands within 4 m of the attic stairs'
	   site, and took the C meant for the stairs (Walt: "I can't get past the portal to issue
	   a 'C' to the stairs to the attic"). A portal he is looking at still goes first, above. */
	if (!BuildComp || !BuildComp->HasSiteInReach())
	{
		for (TActorIterator<ACompilePortal> It(GetWorld()); It; ++It)
		{
			if (It->TryClaim(this))
			{
				OnPowerVerbUsed.Broadcast(EPowerVerb::Compile);
				return;
			}
		}
	}

	// One verb, disambiguated by state (Raymond's rule): a filled sauce pot
	// within reach compiles FIRST — the temple ritual; otherwise the press
	// goes to the build sites as always. (The pot's own raw BindKey lost the
	// argument with Enhanced Input and never fired.)
	for (TActorIterator<ASauceBowl> It(GetWorld()); It; ++It)
	{
		if (It->TryClaim(this))
		{
			OnPowerVerbUsed.Broadcast(EPowerVerb::Compile);
			return;
		}
	}

	/* AND THE SPACEPORT'S PRE-FLIGHT — same rule, third case (docs/SPACEPORT_PLAN.md).

	   Walt, 2026-09-03: "why not have Leonard just go to the space port and type 'C' and
	   suddenly he is inside the ship?"  C is already this verb's key, and the plan's own
	   table of the six powers already gives that row to the spaceport — "C | Compile |
	   Pre-flight" — so boarding is not a seventh verb or a new binding.  It is Compile, at
	   the one object in the game that all six powers answer to.

	   BUT ONLY WHEN NOTHING NEARER WANTS THE PRESS.  The spaceport claims C across 120
	   metres, because the catalog plants it 160 m ahead of the player and ignores walls
	   doing it — Walt's landed in a fenced meadow he could not get within 70 m of, which
	   is what three failed playtests of this feature were actually measuring.  A radius
	   that large would shadow an ordinary build site standing inside it, so it yields:
	   if UBuildComponent has a site in reach, that is plainly where the press was aimed.

	   PreflightCompile decides the rest — too far, no supplies, or already aboard and
	   asking to come back down — because every one of those is a question about a
	   spaceport, and it returns false on the ones that are not its business. */
	if (!BuildComp || !BuildComp->HasSiteInReach())
	{
		if (ASpaceport* Port = ASpaceport::FindForPlayer(this))
		{
			if (Port->PreflightCompile(this))
			{
				OnPowerVerbUsed.Broadcast(EPowerVerb::Compile);
				return;
			}
		}
	}

	if (BuildComp)
	{
		BuildComp->TriggerBuild();
		OnPowerVerbUsed.Broadcast(EPowerVerb::Compile);
	}
}

void ASibeliusGameCharacter::OnBranchEnterPressed()
{
	if (BranchPIEComp && CheckPowerUnlocked(EPowerVerb::TestDrive))
	{
		BranchPIEComp->Debug_Enter();
		OnPowerVerbUsed.Broadcast(EPowerVerb::TestDrive);
	}
}

void ASibeliusGameCharacter::OnBranchMergePressed()
{
	if (BranchPIEComp && CheckPowerUnlocked(EPowerVerb::TestDrive))
	{
		BranchPIEComp->Debug_Merge();
		OnPowerVerbUsed.Broadcast(EPowerVerb::TestDrive);
	}
}

void ASibeliusGameCharacter::OnBranchDiscardPressed()
{
	if (BranchPIEComp && CheckPowerUnlocked(EPowerVerb::TestDrive))
	{
		BranchPIEComp->Debug_Discard();
		OnPowerVerbUsed.Broadcast(EPowerVerb::TestDrive);
	}
}

void ASibeliusGameCharacter::OnHomePressed()
{
    if (Crown::Inside(GetWorld()))
    {
        if (auto* Arena=GetWorld()->GetSubsystem<UCrownArenaSubsystem>()) Arena->Leave();
        return;
    }
    if (Eclipse::InClub(GetWorld()))
    {
        UTravelTransitionSubsystem::Travel(this, AForestHouseEntrance::ForestLevel, Eclipse::ReturnTag);
        return;
    }
	// Back to the forest from any story; in the forest itself Home does nothing.
	const UWorld* World = GetWorld();
	if (World && !AForestHouseEntrance::IsForest(World))
	{
		UTravelTransitionSubsystem::Travel(this, AForestHouseEntrance::ForestLevel, AForestHouseEntrance::ArrivalTag);   // out the front door
	}
}

void ASibeliusGameCharacter::OnDeployPressed()
{
	if (BranchPIEComp && CheckPowerUnlocked(EPowerVerb::Deploy))
	{
		BranchPIEComp->Debug_Deploy();
		OnPowerVerbUsed.Broadcast(EPowerVerb::Deploy);
	}
}

// --- FUN-1: dev cheats (console) -------------------------------------------

void ASibeliusGameCharacter::GrantPower(const FString& PowerName)
{
	EPowerVerb Verb;
	if (!ParsePowerVerb(PowerName, Verb))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Red,
				FString::Printf(TEXT("GrantPower: unknown power '%s' (try: vision, refactor, compile, testdrive, deploy, generate)"), *PowerName));
		}
		return;
	}
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Progression->UnlockPower(Verb);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan,
				FString::Printf(TEXT("GrantPower: %s unlocked"), *PowerVerbDisplayName(Verb)));
		}
	}
}

void ASibeliusGameCharacter::GrantSauce(int32 Amount)
{
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Progression->GrantSauce(Amount);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Emerald,
				FString::Printf(TEXT("GrantSauce: +%d (total %d)"), Amount, Progression->GetSauce()));
		}
	}
}

void ASibeliusGameCharacter::UnlockAllPowers()
{
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Progression->UnlockAllPowers();
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Cyan, TEXT("UnlockAllPowers: all six verbs unlocked"));
		}
	}
}

void ASibeliusGameCharacter::ResetProgression()
{
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Progression->ResetProgression();
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Orange,
				TEXT("ResetProgression: back to Code Vision only, 50 sauce"));
		}
	}
}

// --- the battle, on keys -----------------------------------------------------

void ASibeliusGameCharacter::Debug_BattleToggle()
{
	if (!BattleFormComp) { return; }
	if (BattleFormComp->IsInBattleForm()) { BattleFormComp->ExitBattleForm(); }
	else                                  { BattleFormComp->EnterBattleForm(); }
	ASibeliusHUD::Toast(this,
		BattleFormComp->IsInBattleForm() ? TEXT("BATTLE FORM") : TEXT("BACK TO YOURSELF"),
		2.0f, SibeliusToast::Prize);
}

void ASibeliusGameCharacter::Debug_SpawnLegion()
{
	if (USwarmBenchSubsystem* S = GetWorld() ? GetWorld()->GetSubsystem<USwarmBenchSubsystem>() : nullptr)
	{
		// 30 at 15 m, all round, two ranks, AI ON - the arguments that made them charge.
		const int32 N = S->SpawnRidge(30, 15.0f, 360.0f, 2, /*bLetThemCharge=*/true);
		ASibeliusHUD::Toast(this, FString::Printf(TEXT("%d ARCHITECTS"), N), 2.0f, SibeliusToast::Bad);
	}
}

void ASibeliusGameCharacter::Debug_ClearLegion()
{
	if (USwarmBenchSubsystem* S = GetWorld() ? GetWorld()->GetSubsystem<USwarmBenchSubsystem>() : nullptr)
	{
		S->ClearAll();
		ASibeliusHUD::Toast(this, TEXT("DISMISSED"), 1.5f, SibeliusToast::Info);
	}
}
