// SibeliusHUD.cpp — center reticle + developer overlay (SIB-39).

#include "SibeliusHUD.h"
#include "CrownArena.h"
#include "EclipseClub.h"
#include "LunaCafe.h"
#include "ForestCinema.h"
#include "ForestHouseEntrance.h"   // the forest: its goal line, no [O]
#include "Waterfront.h"            // the opening pier: Isla, the golden key, the way west
#include "ChallengeTypes.h"                   // the agents' challenges: a banner when a tier falls
#include "ProteinMachine.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"                   // GetSmallFont
#include "EngineUtils.h"                      // TActorIterator
#include "SlotCabinet.h"                      // the machine hint finds the nearest cabinet
#include "InteractorComponent.h"              // ...and an arcade machine only when he looks at it
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

#include "InventoryComponent.h"
#include "CompileTypes.h"                     // EResourceType
#include "BuildSite.h"
#include "HatchLock.h"
#include "RefactorableComponent.h"
#include "GenerateComponent.h"                // Ch6 budget readout
#include "ProgressionSubsystem.h"             // FUN-2: sauce + powers readout
#include "SibeliusGameCharacter.h"            // IsAwayFromOffice() for the Back-to-Office hint
#include "HallAlarmSubsystem.h"               // APPEAL-2: refuser-wave objective override
#include "RefuserController.h"                // APPEAL-2: live-refuser check
#include "SibeliusProgressSubsystem.h"        // APPEAL-2: bSlotPlayed endgame state
#include "BranchSubsystem.h"                  // Test-Drive marker (Shipping-safe HUD draw)
#include "BranchPIEComponent.h"               // Test-Drive near-branchable hint
#include "GameFramework/Character.h"
#include "LegacyMachine.h"                    // First Ticket: the opening job is this machine
#include "Spaceport.h"                        // A1: the city chain reads the pad's own state
#include "SupplyCounter.h"                    // A1: "has he shopped" is a saved grant
#include "DancerAgentComponent.h"             // A1: GrokTalkedGrant ends the Grok banner
#include "HotelSuite.h"
#include "GrokEndingSubsystem.h"              // A2: the banner keeps out of the credits' way

// FUN-8: default OFF now that the player has real surfaces (Tab menu, sauce
// counter, banners). H brings it back — it's Walt's debug view, not the UI.
bool ASibeliusHUD::bOverlayVisible = false;
double ASibeliusHUD::MemoirVisibleUntil = 0.0;

// Dev overlay text scale (2.0 = double size for Walt's 4K monitor). Single knob —
// scales both the glyph size and the line spacing. Bump to taste.
static constexpr float OverlayTextScale = 2.0f;

// Named, not anonymous: the unity-build rule (see PinballTable.cpp).
namespace SibeliusHUDDetail
{
	/* THE LIVING ROOM, for the one line that names it (Walt, 2026-10-15: "in a lot of places i
	   go, this note about Poker stays on the screen. Please let this note only appear when in
	   the living room"). The office beats run in every level but the city's, so "Poker is at
	   the glass behind you" was showing over the basketball court in the chess park.

	   The room is L_Office_v02's ground floor, living room and kitchen in one, measured by
	   tracing from its middle to its walls (2026-10-15): the side-game doors' wall at x -2446,
	   the windows at -1637, the south glass (and the poker cabinet) at y 9044, the bookshelves
	   at 10013. The floor is at z 61-68 and the floor above at 308, so the box stops short of
	   it. The hall, the bath and the stairs through the north openings are outside. */
	const FBox LivingRoom(FVector(-2460.0, 9030.0, -50.0), FVector(-1625.0, 10025.0, 290.0));

	/* AT HOME: the office level, L_Office_v02. Walt again, the same day, of "The AI agents can
	   give you powers. Find one and press [E].": "yes keep that one home too". */
	bool IsAtHome(const APawn* Pawn)
	{
		const ASibeliusGameCharacter* Leonard = Cast<ASibeliusGameCharacter>(Pawn);
		return Leonard && !Leonard->IsAwayFromOffice();
	}

	bool IsInLivingRoom(const APawn* Pawn)
	{
		return IsAtHome(Pawn) && LivingRoom.IsInsideOrOn(Pawn->GetActorLocation());
	}
}

void ASibeliusHUD::BeginPlay()
{
	Super::BeginPlay();

	// FUN-7: the subsystem outlives the HUD (GameInstance vs level), so both
	// handles are released in EndPlay.
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		SauceChangedHandle = Progression->OnSauceChanged.AddUObject(this, &ASibeliusHUD::HandleSauceChanged);
		PowerUnlockedHandle = Progression->OnPowerUnlocked.AddUObject(this, &ASibeliusHUD::HandlePowerUnlocked);
		ChallengeClearedHandle = Progression->OnChallengeCleared.AddUObject(this, &ASibeliusHUD::HandleChallengeCleared);
	}
}

void ASibeliusHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Progression->OnSauceChanged.Remove(SauceChangedHandle);
		Progression->OnPowerUnlocked.Remove(PowerUnlockedHandle);
		Progression->OnChallengeCleared.Remove(ChallengeClearedHandle);
	}
	Super::EndPlay(Reason);
}

void ASibeliusHUD::HandleSauceChanged(int32 /*NewTotal*/, int32 Delta)
{
	if (Delta != 0)
	{
		LastSauceDelta = Delta;
		SauceFlashUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 2.5 : 0.0;
	}
}

void ASibeliusHUD::HandlePowerUnlocked(EPowerVerb Verb)
{
	ShowBanner(FString::Printf(TEXT("%s  IS  YOURS"), *PowerVerbDisplayName(Verb)));
	ShowMemoir(PowerVerbMemoir(Verb));
}

void ASibeliusHUD::HandleChallengeCleared(const FChallengeTier& Tier)
{
	// The power ceremony's banner, so a tier reads as the same kind of moment. The goal goes
	// under it as a toast, so he knows which of the three it was.
	ShowBanner(SibeliusChallenges::BannerText(Tier), 5.0f);
	Toast(this, FString::Printf(TEXT("%s: %s.  [M] CHALLENGES for the next one"), Tier.Game, Tier.Goal), 6.0f, SibeliusToast::Good);
}

void ASibeliusHUD::ShowMemoir(const FString& Text, float Seconds)
{
	if (Text.IsEmpty())
	{
		return;
	}

	// The memoir line lingers past the banner — the player should have time to read forty
	// years' worth of one sentence.
	MemoirText = Text;
	MemoirUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0;

	// Tell the altar's orbiting cards to stand aside for as long as it is up.
	MemoirVisibleUntil = MemoirUntil;
}

void ASibeliusHUD::ShowBanner(const FString& Text, float Seconds)
{
	BannerText = Text;
	BannerUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0;
}

void ASibeliusHUD::DrawHUD()
{
	Super::DrawHUD();
	if (Canvas && ALunaCafe::DrawDinner(this, Canvas->SizeX, Canvas->SizeY)) return;
	if (const auto* Ending = GetWorld()->GetSubsystem<UGrokEndingSubsystem>())
	{
		if (Canvas && IsValid(Ending->GetSuite()) && Ending->GetSuite()->Draw(this,Canvas->SizeX,Canvas->SizeY)) return;
	}
	if (Crown::Inside(GetWorld()))
	{
		if (auto* Arena = GetWorld()->GetSubsystem<UCrownArenaSubsystem>())
			Arena->Draw(this, Canvas->SizeX, Canvas->SizeY);
		DrawTablePanel();
		return;
	}

	// A close-up owns the screen: draw NOTHING. Not the crosshair through her eye,
	// not the objective across her forehead. See HoldCinematic in the header.
	if (IsCinematicHeld())
	{
		// A cutscene still gets drawn - it IS the screen. Everything else stays off.
		DrawCinematicVideo();
		DrawTablePanel();
		if (bSpeechOverCinematic) { DrawSpeech(); }   // Isla's close-up on the pier keeps its captions
		return;
	}

	if (Eclipse::InClub(GetWorld()))
    {
        if (auto* Club = GetWorld()->GetSubsystem<UEclipseClubSubsystem>())
            Club->DrawClub(this, Canvas->SizeX, Canvas->SizeY);
        DrawInteractPrompt();
        return;
    }
    if (!UForestCinemaSubsystem::IsBrowsing(GetWorld())) DrawCrosshair();
	DrawBackToOfficeHint();   // independent of the dev overlay toggle — a player affordance
	DrawMachineHint();        // "[E] play the machine" — the plinth needs to say it does something
	DrawPlayerLayer();        // FUN-7: sauce count + ceremony banner, always on
	DrawObjective();          // APPEAL-2: the one guided goal, top-center
	DrawBranchLayer();        // Test-Drive marker + discoverability hint (Shipping-safe)
	DrawPresenceLine();       // The Presence's subtitle channel
	DrawSpeech();             // someone talking to him: Isla on the pier
	DrawWorldName();          // APPEAL extra: which world am I in
	DrawInteractPrompt();     // "[E] ..." — was a screen debug message, invisible in Shipping
	DrawToasts();             // pickups, refusals, chapter ends — likewise
	DrawTablePanel();         // on-foot games (Dragon's Wager) also lease a status panel

	if (bOverlayVisible)
	{
		DrawDevOverlay();
	}
}

void ASibeliusHUD::ShowTablePanel(const FString& Status, const FString& Controls, float Seconds, const FString& Note, float Power)
{
	TableStatus = Status;
	TableControls = Controls;
	TableNote = Note;
	TablePower = Power;
	TablePanelUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + Seconds;
}

void ASibeliusHUD::ShowTableMarkers(const TArray<FTableWorldMarker>& Markers)
{
	TableMarkers = Markers;
	TableMarkersUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + 0.25;
}

void ASibeliusHUD::DrawTablePanel()
{
	if (!Canvas)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now >= TablePanelUntil)
	{
		return;
	}

	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	// Sized to the screen, so it reads the same at 1080p and 4K.
	const float Unit = Canvas->ClipY / 1080.0f;

	// One block of lines, centred, on its own strip; Top is its top edge, or its bottom
	// edge when bFromBottom. Returns the strip's bottom edge.
	auto DrawBlock = [this, Font](const FString& Block, float Scale, float Edge, bool bFromBottom, const FLinearColor& Color) -> float
	{
		TArray<FString> Lines;
		Block.ParseIntoArray(Lines, TEXT("\n"), false);
		float MaxW = 0.f, LineH = 0.f;
		for (const FString& Line : Lines)
		{
			float W = 0.f, H = 0.f;
			GetTextSize(Line.IsEmpty() ? FString(TEXT(" ")) : Line, W, H, Font, Scale);
			MaxW = FMath::Max(MaxW, W);
			LineH = FMath::Max(LineH, H);
		}
		// Keep instructional lines inside narrow/PIE viewports as well as full screen.
		if (MaxW > Canvas->ClipX * 0.94f)
		{
			const float Fit = Canvas->ClipX * 0.94f / MaxW;
			Scale *= Fit;
			MaxW *= Fit;
			LineH *= Fit;
		}
		const float Pad = 12.0f * Scale;
		const float TotalH = LineH * Lines.Num();
		const float Y0 = bFromBottom ? Edge - TotalH : Edge;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), (Canvas->ClipX - MaxW) * 0.5f - Pad, Y0 - Pad * 0.5f, MaxW + Pad * 2.0f, TotalH + Pad);
		float Y = Y0;
		for (const FString& Line : Lines)
		{
			float W = 0.f, H = 0.f;
			GetTextSize(Line, W, H, Font, Scale);
			DrawText(Line, Color, (Canvas->ClipX - W) * 0.5f, Y, Font, Scale);
			Y += LineH;
		}
		return Y0 + TotalH + Pad * 0.5f;
	};

	if (Now < TableMarkersUntil)
	{
		for (const FTableWorldMarker& Marker : TableMarkers)
		{
			const FVector P = Project(Marker.Position);
			const bool bBehind = P.Z <= 0.0;
			const float X = FMath::Clamp(static_cast<float>(bBehind ? Canvas->ClipX - P.X : P.X), Canvas->ClipX * 0.1f, Canvas->ClipX * 0.9f);
			const float Y = FMath::Clamp(static_cast<float>(bBehind ? Canvas->ClipY - P.Y : P.Y), Canvas->ClipY * 0.24f, Canvas->ClipY * 0.78f);
			const FString Label = bBehind ? Marker.Label + TEXT(" (behind view)") : Marker.Label;
			const float Size = 7.0f * Unit;
			DrawLine(X - Size, Y, X, Y - Size, Marker.Color, 2.0f * Unit);
			DrawLine(X, Y - Size, X + Size, Y, Marker.Color, 2.0f * Unit);
			DrawLine(X + Size, Y, X, Y + Size, Marker.Color, 2.0f * Unit);
			DrawLine(X, Y + Size, X - Size, Y, Marker.Color, 2.0f * Unit);
			float W = 0.0f, H = 0.0f;
			GetTextSize(Label, W, H, Font, 1.4f * Unit);
			const float Left = FMath::Clamp(X - W * 0.5f, 8.0f * Unit, FMath::Max(8.0f * Unit, Canvas->ClipX - W - 8.0f * Unit));
			DrawRect(FLinearColor(0, 0, 0, 0.8f), Left - 3 * Unit, Y + 10 * Unit, W + 6 * Unit, H + 4 * Unit);
			DrawText(Label, Marker.Color, Left, Y + 12 * Unit, Font, 1.4f * Unit);
		}
	}

	float StatusBottom = Canvas->ClipY * 0.035f;
	if (!TableStatus.IsEmpty())
	{
		StatusBottom = DrawBlock(TableStatus, 2.2f * Unit, StatusBottom, false, FLinearColor(1.0f, 0.93f, 0.78f));
	}
	if (!TableNote.IsEmpty())
	{
		DrawBlock(TableNote, 1.8f * Unit, StatusBottom + 14.0f * Unit, false, FLinearColor(0.70f, 1.0f, 0.80f));
	}
	if (TablePower >= 0.0f)
	{
		const float W = 240.0f * Unit, H = 12.0f * Unit;
		const float X = Canvas->ClipX * 0.04f, Y = Canvas->ClipY * 0.86f;
		DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.9f), X - 3 * Unit, Y - 3 * Unit, W + 6 * Unit, H + 6 * Unit);
		DrawRect(FLinearColor(0.2f, 0.85f, 1.0f), X, Y, W * FMath::Clamp(TablePower, 0.0f, 1.0f), H);
	}
	if (!TableControls.IsEmpty())
	{
		DrawBlock(TableControls, 1.5f * Unit, Canvas->ClipY * 0.965f, true, FLinearColor(0.85f, 0.85f, 0.85f));
	}
}

void ASibeliusHUD::SetCinematicVideo(UTexture* InVideo)
{
	CinematicVideo = InVideo;
	bCinematicVideoLogged = false;
}

void ASibeliusHUD::DrawCinematicVideo()
{
	if (!CinematicVideo || !Canvas)
	{
		return;
	}

	const float TexW = CinematicVideo->GetSurfaceWidth();
	const float TexH = CinematicVideo->GetSurfaceHeight();
	const float ScreenW = Canvas->ClipX;
	const float ScreenH = Canvas->ClipY;

	// Black FIRST, always. A cutscene owns the screen whether or not a frame has
	// arrived yet, and painting it unconditionally means "no frame" looks like a
	// deliberate fade rather than the game showing through.
	DrawRect(FLinearColor::Black, 0.0f, 0.0f, ScreenW, ScreenH);

	if (!bCinematicVideoLogged)
	{
		bCinematicVideoLogged = true;
		UE_LOG(LogTemp, Warning,
			TEXT("[HUD] CINEMATIC VIDEO DIAG: texture='%s' class=%s surface=%.0fx%.0f "
			     "resource=%s screen=%.0fx%.0f"),
			*CinematicVideo->GetName(),
			*CinematicVideo->GetClass()->GetName(),
			TexW, TexH,
			CinematicVideo->GetResource() ? TEXT("yes") : TEXT("**null**"),
			ScreenW, ScreenH);
	}

	if (TexW <= 0.0f || TexH <= 0.0f)
	{
		return;
	}

	/* LETTERBOX, NEVER STRETCH. The render is 16:9; the player's window might not be.
	   Fit inside and fill the remainder with black, so a 16:10 or ultrawide monitor gets
	   bars instead of a subtly fat Kaia. */
	const float Scale = FMath::Min(ScreenW / TexW, ScreenH / TexH);
	const float DrawW = TexW * Scale;
	const float DrawH = TexH * Scale;

	DrawTexture(CinematicVideo,
		(ScreenW - DrawW) * 0.5f, (ScreenH - DrawH) * 0.5f,
		DrawW, DrawH,
		0.0f, 0.0f, 1.0f, 1.0f);
}

void ASibeliusHUD::HoldCinematic(float Seconds)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// Take the LONGER lease. Two shots overlapping (E on a second dancer before the
	// first hold lapses) must not have the shorter one un-blank the screen underneath
	// the longer one.
	CinematicUntil = FMath::Max(CinematicUntil, Now + FMath::Max(0.0f, Seconds));
}

void ASibeliusHUD::ReleaseCinematic()
{
	CinematicUntil = 0.0;
}

bool ASibeliusHUD::IsCinematicHeld() const
{
	if (CinematicUntil <= 0.0)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < CinematicUntil;
}

void ASibeliusHUD::ShowPresenceLine(const FString& Text, float Seconds)
{
	PresenceText = Text;
	PresenceUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0;
}

void ASibeliusHUD::ShowSpeech(const FString& Speaker, const FString& Text, float Seconds, bool bOverCinematic)
{
	bSpeechOverCinematic = bOverCinematic;
	SpeechWho = Speaker;
	SpeechText = Text;
	SpeechUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : 0.0;
}

void ASibeliusHUD::Speech(const UObject* WorldContext, const FString& Speaker, const FString& Text, float Seconds, bool bOverCinematic)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (ASibeliusHUD* Hud = PC ? Cast<ASibeliusHUD>(PC->GetHUD()) : nullptr)
	{
		Hud->ShowSpeech(Speaker, Text, Seconds, bOverCinematic);
	}
}

void ASibeliusHUD::DrawSpeech()
{
	if (!Canvas || SpeechText.IsEmpty()) { return; }
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now >= SpeechUntil) { return; }

	// Lower third, wrapped to about two thirds of the screen: her lines are sentences, not the
	// Presence's few words, and one long line runs off both edges. Sized to the screen's height so
	// it reads the same at 720p and 4K. Fades in the final half second.
	const float Alpha = static_cast<float>(FMath::Clamp((SpeechUntil - Now) * 2.0, 0.0, 1.0));
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	const float Scale = FMath::Max(1.5f, Canvas->ClipY / 1080.0f * 3.3f);
	const float MaxW = Canvas->ClipX * 0.64f;

	TArray<FString> Words, Lines;
	SpeechText.ParseIntoArrayWS(Words);
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float TW = 0.f, TH = 0.f;
		GetTextSize(Try, TW, TH, Font, Scale);
		if (TW > MaxW && !Line.IsEmpty())
		{
			Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Try;
		}
	}
	if (!Line.IsEmpty()) { Lines.Add(Line); }

	float LineH = 0.f, WidestW = 0.f, NameW = 0.f, NameH = 0.f;
	for (const FString& L : Lines)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(L, TW, TH, Font, Scale);
		WidestW = FMath::Max(WidestW, TW);
		LineH = FMath::Max(LineH, TH);
	}
	const float NameScale = Scale * 0.8f;
	GetTextSize(SpeechWho, NameW, NameH, Font, NameScale);
	const float Gap = LineH * 0.15f;
	const float BlockH = NameH + Gap * 2.f + Lines.Num() * LineH;
	const float Top = Canvas->ClipY * 0.755f;   // under the [E] prompt, which sits just below the middle
	const float PadX = LineH * 0.9f, PadY = LineH * 0.4f;
	const float BlockW = FMath::Max(WidestW, NameW);
	DrawRect(FLinearColor(0.01f, 0.01f, 0.02f, 0.62f * Alpha),
		(Canvas->ClipX - BlockW) * 0.5f - PadX, Top - PadY, BlockW + PadX * 2.f, BlockH + PadY * 2.f);
	DrawText(SpeechWho, FLinearColor(1.0f, 0.78f, 0.32f, Alpha), (Canvas->ClipX - NameW) * 0.5f, Top, Font, NameScale);
	float Y = Top + NameH + Gap * 2.f;
	for (const FString& L : Lines)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(L, TW, TH, Font, Scale);
		DrawText(L, FLinearColor(1.0f, 0.97f, 0.92f, Alpha), (Canvas->ClipX - TW) * 0.5f, Y, Font, Scale);
		Y += LineH;
	}
}

/* ================= SHIPPING-SAFE PLAYER MESSAGING =================
   See the header for why this exists. Short version: every prompt and pickup line in the
   game went through AddOnScreenDebugMessage, which Shipping compiles out — so no player
   has ever seen one, and nothing logged the fact. */

void ASibeliusHUD::ShowInteractPrompt(const FString& Text)
{
	const UWorld* World = GetWorld();
	InteractPromptText  = Text;

	// A short lease, re-taken every tick while the interactor holds a target. Letting it
	// lapse on its own means no caller ever has to remember to clear it — the same
	// self-expiring contract the old 0.15s debug message had, which is why the interactor
	// needed no "stop showing" path and still does not.
	InteractPromptUntil = World ? World->GetTimeSeconds() + 0.25 : 0.0;
}

void ASibeliusHUD::ShowToast(const FString& Text, float Seconds, const FLinearColor& InColor)
{
	if (Text.IsEmpty())
	{
		return;
	}

	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// Re-posting the same line refreshes it in place rather than stacking a duplicate.
	// Several call sites fire on a repeatable action (bumping a locked door), and three
	// identical lines stacked up would read as a bug.
	for (FHudToast& T : Toasts)
	{
		if (T.Text == Text)
		{
			T.Until = Now + Seconds;
			T.Color = InColor;
			return;
		}
	}

	if (Toasts.Num() >= MaxToasts)
	{
		Toasts.RemoveAt(0);   // oldest goes; the newest message is the one being read
	}
	Toasts.Add({ Text, Now + Seconds, InColor });
}

void ASibeliusHUD::Toast(const UObject* WorldContext, const FString& Text, float Seconds,
	const FLinearColor& InColor)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;

	if (ASibeliusHUD* Hud = PC ? Cast<ASibeliusHUD>(PC->GetHUD()) : nullptr)
	{
		Hud->ShowToast(Text, Seconds, InColor);
		return;
	}

	// No Sibelius HUD — the Elsewhere runs its own HUD class, and commandlets have none
	// at all. Fall back rather than swallow, so a message is never silently lost in a
	// development build the way it used to be in a shipped one.
#if !UE_BUILD_SHIPPING
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, Seconds, InColor.ToFColor(true), Text);
	}
#endif
}

void ASibeliusHUD::DrawInteractPrompt()
{
	if (!Canvas || InteractPromptText.IsEmpty()) { return; }
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now >= InteractPromptUntil) { return; }

	const float Scale = OverlayTextScale * 1.6f;
	float W = 0.f, H = 0.f;
	GetTextSize(InteractPromptText, W, H, nullptr, Scale);

	// Just under the reticle and ABOVE the machine hint's band (0.66), so when both are
	// up near the cabinet they read as two lines rather than one overlapping smear.
	// The wrestling mat's "bring on another" is up the whole time he watches, over the wrestlers:
	// it sits low, out of the way (Walt, 2026-11-15: "it is blocking the player view").
	// So does his own bout's ("... leave [E]"): she is right in front of him.
	const bool bLow = InteractPromptText.Contains(TEXT("bring on another")) || InteractPromptText.Contains(TEXT("leave [E]"));
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = Canvas->ClipY * (bLow ? 0.88f : 0.60f);

	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), X - 20.f, Y - 9.f, W + 40.f, H + 18.f);
	DrawText(InteractPromptText, FLinearColor(1.0f, 1.0f, 1.0f, 0.97f), X, Y, nullptr, Scale);
}

void ASibeliusHUD::DrawToasts()
{
	if (!Canvas || Toasts.Num() == 0) { return; }

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Toasts.RemoveAll([Now](const FHudToast& T) { return Now >= T.Until; });

	const float Scale = OverlayTextScale * 1.5f;
	// Keep early forest hints clear of the programme and its controls in the auditorium.
	float Y = Canvas->ClipY * (UForestCinemaSubsystem::IsBrowsing(GetWorld()) ? .12f : .76f);

	for (const FHudToast& T : Toasts)
	{
		const float Alpha = static_cast<float>(FMath::Clamp(T.Until - Now, 0.0, 1.0));
		float W = 0.f, H = 0.f;
		GetTextSize(T.Text, W, H, nullptr, Scale);

		const float X = (Canvas->ClipX - W) * 0.5f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.70f * Alpha), X - 20.f, Y - 8.f, W + 40.f, H + 16.f);
		DrawText(T.Text, FLinearColor(T.Color.R, T.Color.G, T.Color.B, Alpha), X, Y, nullptr, Scale);

		Y += H + 22.0f;
	}
}

void ASibeliusHUD::DrawPresenceLine()
{
	if (!Canvas || PresenceText.IsEmpty()) { return; }
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now >= PresenceUntil) { return; }

	// Subtitle register: lower-third, her cyan, on a soft dark strip. Fades
	// in the final second.
	const float Alpha = static_cast<float>(FMath::Clamp(PresenceUntil - Now, 0.0, 1.0));
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	const float Scale = 4.8f;   // Walt, twice: "tiny", then "at least twice as large" — she speaks LARGE
	float W = 0.f, H = 0.f;
	GetTextSize(PresenceText, W, H, Font, Scale);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = Canvas->ClipY * 0.72f;
	DrawRect(FLinearColor(0.01f, 0.02f, 0.05f, 0.55f * Alpha),
		X - 24.f, Y - 10.f, W + 48.f, H + 20.f);
	DrawText(PresenceText, FLinearColor(0.65f, 0.90f, 1.0f, Alpha), X, Y, Font, Scale);
}

void ASibeliusHUD::DrawBranchLayer()
{
	UWorld* World = GetWorld();
	if (!World || !Canvas) { return; }
	UBranchSubsystem* Branch = World->GetSubsystem<UBranchSubsystem>();
	if (!Branch) { return; }

	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	// Branched: the marker + exit keys, front and center under the objective.
	// (Was an AddOnScreenDebugMessage — compiled out of Shipping builds.)
	const int32 Depth = Branch->GetDepth();
	if (Depth >= 1)
	{
		const FString Marker = FString::Printf(
			TEXT("BRANCH x%d — a test reality      [7] keep it      [8] undo it"), Depth);
		float W = 0.f, H = 0.f;
		GetTextSize(Marker, W, H, Font, 1.6f);
		const float MarkerX = (Canvas->ClipX - W) * 0.5f;
		const float MarkerY = Canvas->ClipY * 0.12f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), MarkerX - 14.0f, MarkerY - 8.0f, W + 28.0f, H + 16.0f);
		DrawText(Marker, FLinearColor(0.75f, 0.63f, 1.0f, 0.95f), MarkerX, MarkerY, Font, 1.6f);
		return;
	}

	// Depth 0: the discoverability hint — near a branchable, power owned.
	APawn* Pawn = GetOwningPawn();
	const UBranchPIEComponent* BranchPIE = Pawn ? Pawn->FindComponentByClass<UBranchPIEComponent>() : nullptr;
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	if (BranchPIE && BranchPIE->IsNearBranchable()
		&& Progression && Progression->IsUnlocked(EPowerVerb::TestDrive))
	{
		const FString Hint =
			TEXT("TEST-DRIVE: press [6] to branch reality — experiment freely; [7] keeps it, [8] undoes it");
		float W = 0.f, H = 0.f;
		GetTextSize(Hint, W, H, Font, 1.1f);
		const float HintX = (Canvas->ClipX - W) * 0.5f;
		const float HintY = Canvas->ClipY * 0.84f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), HintX - 12.0f, HintY - 6.0f, W + 24.0f, H + 12.0f);
		DrawText(Hint, FLinearColor(0.75f, 0.63f, 1.0f, 0.95f), HintX, HintY, Font, 1.1f);
	}
}

void ASibeliusHUD::DrawPlayerLayer()
{
	if (!Canvas)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// Walt's ask: a launch hint, upper-left, sauce-green — the two keys that
	// open everything else. Shows for the first stretch of each world, then
	// fades (the M menu itself carries the full list). Suppressed while the
	// dev overlay owns that corner. Dark chip so the green doesn't vanish
	// into wood, stone, or the living-room wall.
	constexpr double HintVisibleSeconds = 40.0;
	constexpr double HintFadeSeconds = 5.0;
	constexpr float ChipPadX = 10.0f;
	constexpr float ChipPadY = 6.0f;
	constexpr FLinearColor ChipBack(0.0f, 0.0f, 0.0f, 0.72f);
	if (!bOverlayVisible && Now < HintVisibleSeconds + HintFadeSeconds)
	{
		const FString LaunchHint = TEXT("M for Status, J for Journal");
		const float HintAlpha = static_cast<float>(
			FMath::Clamp((HintVisibleSeconds + HintFadeSeconds - Now) / HintFadeSeconds, 0.0, 1.0));
		float LaunchW = 0.0f, LaunchH = 0.0f;
		GetTextSize(LaunchHint, LaunchW, LaunchH, nullptr, OverlayTextScale);
		const float LaunchX = 16.0f;
		const float LaunchY = 24.0f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f * HintAlpha),
			LaunchX - ChipPadX, LaunchY - ChipPadY, LaunchW + ChipPadX * 2.0f, LaunchH + ChipPadY * 2.0f);
		DrawText(LaunchHint,
			FLinearColor(0.4f, 1.0f, 0.5f, 0.95f * HintAlpha), LaunchX, LaunchY, nullptr, OverlayTextScale);
	}

	// Sauce count, top-right — the one number the player always sees.
	if (const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		const FString SauceLine = FString::Printf(TEXT("SAUCE  %d"), Progression->GetSauce());
		float W = 0.0f, H = 0.0f;
		GetTextSize(SauceLine, W, H, nullptr, OverlayTextScale);

		// Walt's ask: a standing reminder of the menu key, tucked under the count.
		// (M, not Tab — Slate eats Tab in PIE; see the character's key bindings.)
		const FString MenuHint = TEXT("[M] status");
		float HintW = 0.0f, HintH = 0.0f;
		const float HintScale = OverlayTextScale * 0.7f;
		GetTextSize(MenuHint, HintW, HintH, nullptr, HintScale);

		// The golden key Isla gives on the pier, carried to the hotel on Grok (Walt, 2026-12-13):
		// in gold under the count, the whole game long, so it is never forgotten.
		const bool bKey = Progression->HasClaimedGrant(SibeliusWaterfront::GoldenKeyGrant);
		const FString KeyLine = TEXT("GOLDEN KEY");
		const float KeyScale = OverlayTextScale * 0.85f;
		float KeyW = 0.0f, KeyH = 0.0f;
		if (bKey)
		{
			GetTextSize(KeyLine, KeyW, KeyH, nullptr, KeyScale);
		}

		const float SauceY = 24.0f;
		const float LineGap = 4.0f;
		const float MenuY = SauceY + H + LineGap;
		const float BlockRight = Canvas->ClipX - 24.0f;
		const float BlockW = FMath::Max3(W, HintW, KeyW);
		const float BlockH = H + LineGap + HintH + (bKey ? LineGap + KeyH : 0.0f);
		const float BlockX = BlockRight - BlockW;
		DrawRect(ChipBack,
			BlockX - ChipPadX, SauceY - ChipPadY, BlockW + ChipPadX * 2.0f, BlockH + ChipPadY * 2.0f);

		const float SauceX = BlockRight - W;
		DrawText(SauceLine, FLinearColor(0.4f, 1.0f, 0.5f, 0.95f), SauceX, SauceY, nullptr, OverlayTextScale);
		DrawText(MenuHint, FLinearColor(0.85f, 0.85f, 0.85f, 0.9f),
			BlockRight - HintW, MenuY, nullptr, HintScale);
		if (bKey)
		{
			DrawText(KeyLine, FLinearColor(1.0f, 0.78f, 0.25f, 0.95f),
				BlockRight - KeyW, MenuY + HintH + LineGap, nullptr, KeyScale);
		}

		// The +N/-N delta floats under the hint, then fades.
		if (Now < SauceFlashUntil && LastSauceDelta != 0)
		{
			const float Alpha = static_cast<float>(FMath::Clamp((SauceFlashUntil - Now) / 2.5, 0.0, 1.0));
			const FString DeltaLine = FString::Printf(TEXT("%+d"), LastSauceDelta);
			const FLinearColor DeltaColor = LastSauceDelta > 0
				? FLinearColor(0.4f, 1.0f, 0.5f, Alpha)
				: FLinearColor(1.0f, 0.55f, 0.3f, Alpha);
			float DeltaW = 0.0f, DeltaH = 0.0f;
			GetTextSize(DeltaLine, DeltaW, DeltaH, nullptr, OverlayTextScale);
			const float DeltaY = MenuY + HintH + (bKey ? LineGap + KeyH : 0.0f) + 8.0f;
			const float DeltaX = BlockRight - DeltaW;
			DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f * Alpha),
				DeltaX - ChipPadX, DeltaY - ChipPadY, DeltaW + ChipPadX * 2.0f, DeltaH + ChipPadY * 2.0f);
			DrawText(DeltaLine, DeltaColor, DeltaX, DeltaY, nullptr, OverlayTextScale);
		}
	}

	/* MEASURE EVERY LINE, NOT JUST THE FIRST.
	
	   GetTextSize measures ONE line. DrawText renders all of them. So a two-line banner
	   drew its backing strip around line one and left line two sitting on bare sky -
	   Walt, looking at the ending: "can the [>] line be on a dark background too?"
	
	   Both multi-line banners in the game had it: the victory line is
	   VictoryLine + LINE_TERMINATOR + ComingSoonLine, and the arrival choice is two
	   options. Both are the last things the game says, and both were half-legible.
	
	   Splits on 
 and tolerates the 
 that LINE_TERMINATOR leaves behind on Windows.
	   Width is the WIDEST line, so centring still centres the block; DrawText then
	   left-aligns each line from there, which is what a list of two choices wants. */
	auto MeasureBlock = [this](const FString& Text, float Scale, float& OutW, float& OutH)
	{
		float RefW = 0.0f, RefH = 0.0f;
		GetTextSize(TEXT("Ag"), RefW, RefH, nullptr, Scale);   // a blank line is still a line

		TArray<FString> Lines;
		Text.ParseIntoArray(Lines, TEXT("\n"), /*InCullEmpty=*/false);

		OutW = 0.0f;
		OutH = 0.0f;
		for (FString Line : Lines)
		{
			Line.RemoveFromEnd(TEXT("\r"));
			float W = 0.0f, H = 0.0f;
			GetTextSize(Line, W, H, nullptr, Scale);
			OutW = FMath::Max(OutW, W);
			OutH += (H > 0.0f ? H : RefH);
		}
	};

	// The ceremony banner — centered, above the reticle.
	if (Now < BannerUntil && !BannerText.IsEmpty())
	{
		const float Scale = OverlayTextScale * 1.6f;
		float W = 0.0f, H = 0.0f;
		MeasureBlock(BannerText, Scale, W, H);
		const float Alpha = static_cast<float>(FMath::Clamp((BannerUntil - Now) / 0.75, 0.0, 1.0)); // quick fade at the end
		const float X = (Canvas->ClipX - W) * 0.5f;
		const float Y = Canvas->ClipY * 0.32f;
		// Backing strip, same reason as the memoir below: these fire at the altar and
		// at the slot machine, where the fate-glyph ring is turning bright gold behind
		// them. Text alone loses that fight.
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f * Alpha), X - 18.0f, Y - 8.0f, W + 36.0f, H + 16.0f);
		DrawText(BannerText, FLinearColor(0.55f, 0.95f, 1.0f, Alpha), X, Y, nullptr, Scale);
	}

	// The memoir line — Walt's message to a former employer, under the banner,
	// warm white on a dark backing strip so it reads at 4K desk distance.
	if (Now < MemoirUntil && !MemoirText.IsEmpty())
	{
		const float Scale = OverlayTextScale * 0.95f;
		float W = 0.0f, H = 0.0f;
		MeasureBlock(MemoirText, Scale, W, H);   // same latent bug; it is his own voice
		const float Alpha = static_cast<float>(FMath::Clamp((MemoirUntil - Now) / 1.5, 0.0, 1.0));
		const float X = (Canvas->ClipX - W) * 0.5f;
		const float Y = Canvas->ClipY * 0.32f + 90.0f;
		// 0.55 was enough over stone and hopeless over the fate-glyph ring, whose gold
		// symbols turn right behind this line at the machine. Walt: "my message to Bally
		// is being stepped on by the rotating symbols." Raised to 0.88 with more padding
		// — this is the one piece of writing in the game that is his own voice, and it
		// has to be readable wherever it fires.
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.88f * Alpha), X - 22.0f, Y - 10.0f, W + 44.0f, H + 20.0f);
		DrawText(MemoirText, FLinearColor(0.98f, 0.95f, 0.86f, Alpha), X, Y, nullptr, Scale);
	}
}

/* THE CITY GETS A BANNER (docs/FUN_PLAN_2.md A1).

   ComputeObjective went silent the moment Finale.Synthesis was claimed — "free play, no
   nagging" — which was exactly right when the cathedral was the end of the game. There are
   four levels after it now, and in all of them the only guidance a player gets is a
   seven-second voice line and a toast that has already faded. Walt, playing his own game
   on 2026-09-05: "the 'C' to board message popped up and disappeared too quickly... I had
   to remember to press 'C' because there was no prompt." He had the developer on call.

   FURTHEST-ALONG FIRST, the same order UDancerAgentComponent::GuideStage uses, so a player
   who does things out of sequence is told where he actually is rather than the first thing
   that happens to match.

   EVERY CONDITION IS ASKED OF THE WORLD OR THE SAVE. No new state, no bools of its own:
   the spaceport is found the way AHintVolume finds things, which is right after a load,
   right after a Test-Drive discard that removed it, and right on a New Game.

   AND IT NEVER NAMES THE PAD. Walt, four boarding playtests in: "please don't say Press C
   at the pad to board... just say Press C to board." The pad sits 22 metres from the apron
   with a fence between, so naming it sent him to a spot he could not reach.

   KEEP THE LINES SHORT. DrawObjective renders at OverlayTextScale * 1.3 on one line with a
   backing strip; this is read at 4K from across a desk by a 71-year-old. */
FString ASibeliusHUD::CityObjective() const
{
	const UWorld* W = GetWorld();
	if (!W)
	{
		return FString();
	}

	FString Map = W->GetMapName();
	Map.RemoveFromStart(W->StreamingLevelsPrefix);
	if (Map == TEXT("L_SibeliusHotel"))
	{
		return TEXT("Sibelius Hotel — explore at your leisure.     [O] Return to the office");
	}

	/* GROK, WHICH HAS THREE STATES AND NOT TWO (docs/FUN_PLAN_2.md A1 + A2).

	   Before she has spoken: point at her, because she is the only thing here.
	   While the ending rolls: say nothing. The memoir and the credits own the screen, and
	     a gold line across the top of them is the "one channel, two speakers" collision
	     this project has already hit at the cauldron and on Kaia's face.
	   After the last card fades: the two doors, and keep them. There is nothing else to do
	     on Grok, and a player who looked away during the credits would otherwise be left
	     standing on an alien hillside with no stated way off it. */
	if (Map.Contains(TEXT("Grok")))
	{
		const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
		const auto* Hotel = W->GetSubsystem<UGrokEndingSubsystem>();
		if (Hotel && IsValid(Hotel->GetSuite()) && Hotel->GetSuite()->AtHotel(W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr))
		{
			return TEXT("[K] Sky Suite     [O] Office");
		}
		if (!Progression || !Progression->HasClaimedGrant(UDancerAgentComponent::GrokTalkedGrant))
		{
			return TEXT("Nyra is waiting. [E] to talk.");
		}

		if (const UGrokEndingSubsystem* Ending = W->GetSubsystem<UGrokEndingSubsystem>())
		{
			if (Ending->IsHotelGenerated())
			{
				return TEXT("Sky Suite near hotel entrance   [K]");
			}
			if (Ending->IsHotelGenerating()) { return TEXT("The Sibelius Hotel is rising..."); }
			if (Ending->IsRunning())
			{
				return FString();
			}
			if (Ending->HasFinished())
			{
				return TEXT("[O] office     [N] [N] begin again");
			}
		}

		/* NEITHER RUNNING NOR FINISHED, but she has been heard: he quit on the hillside and
		   came back, so the roll is not going to happen again (the grant is saved and the
		   subsystem is session state). Give him the doors rather than nothing — arriving
		   into silence is the bug this whole item exists to fix. */
		return TEXT("[O] office     [N] [N] begin again");
	}

	// uFOODS. 1,956 meshes, 286 price tags and exactly one counter. Say which.
	if (Map.Contains(TEXT("uFoods")))
	{
		return ASupplyCounter::HasSupplies(this)
			? TEXT("You have what you need. Back out to the street.")
			: TEXT("Supplies for the voyage — [E] at the counter.");
	}

	if (!Map.Contains(TEXT("City")))
	{
		return FString();   // the office, the deli, the cathedral: they keep their own beats
	}

	if (const ASpaceport* Port = ASpaceport::FindForPlayer(this))
	{
		if (Port->IsGrokPortalOpen())
		{
			/* STANDING, BUT NOT YET SEEN (docs/FUN_PLAN_2.md A5c). This line is what keeps
			   the hidden portal from being a dead end — including for a player who quits and
			   reloads, where the portal reopens hidden and there is otherwise nothing on
			   screen to suggest holding V at an empty lawn. */
			/* "NEARBY", NOT "WHERE THE SHIP STOOD". The portal opens nine metres in front of
			   the PLAYER, on the line toward the pad — that standoff was Walt's own request
			   so it could not land behind the fence. So it is wherever he happens to be, and
			   telling him to look at the pad is an instruction pointing at the wrong place:
			   the boarding bug, one scene later. */
			if (!Port->IsGrokPortalRevealed())
			{
				return TEXT("Something has opened near you. Hold [V] and look properly.");
			}
			return TEXT("A way has opened near you. [C] to go through.");
		}
		if (Port->HasLaunched())
		{
			/* SHE SAID SHE WOULD CALL, AND SHE HAS NOT (A4 + A5a).

			   AND IT NAMES uFOODS, because the first playtest proved "go and look for her"
			   is not an instruction. Walt walked toward the SPACEPORT — the obvious guess,
			   since that is where the ship was — never went near the sidewalk, and stood in
			   an empty city for the full 75-second fallback with nothing happening. The
			   whole point of this banner is to stop the player having to remember, and that
			   line asked him to remember where she had been standing two scenes ago. */
			return TEXT("The ship is away. She is not answering — she was waiting outside uFoods.");
		}
		if (Port->IsAboard())
		{
			return TEXT("[C] to launch.");
		}
		if (!AProteinMachine::IsEnhanced(this))
		{
			return AProteinMachine::HasMeal(this)
				? TEXT("Protein Machines Inc. beside the deli plaza. [E] to enhance for space travel.")
				: TEXT("Have your burger AND coffee at Jacob's Downtown Deli. [E] at each item.");
		}
		if (ASupplyCounter::HasSupplies(this))
		{
			return TEXT("Back to the spaceport. [C] to board.");
		}
		return TEXT("Supplies before the voyage — uFoods is down the block.");
	}

	/* NO SPACEPORT STANDING. Either he has not built one yet, or a Test-Drive discard took
	   it away — and both want the same line, which is the reason for asking the world
	   rather than remembering that he built one once. */
	if (ASibeliusGameCharacter::HasVisitedDeli(this))
	{
		if (!AProteinMachine::IsEnhanced(this))
		{
			return AProteinMachine::HasMeal(this)
				? TEXT("Protein Machines Inc. beside the deli plaza. [E] to enhance for space travel.")
				: TEXT("Have your burger AND coffee at Jacob's Downtown Deli. [E] at each item.");
		}
		return TEXT("Your spaceport is rising on the empty lawn across the street.");
	}
	return TEXT("Nyra is in the plaza. [E] to talk — the deli is behind her.");
}

FString ASibeliusHUD::ComputeObjective() const
{
	// APPEAL_PLAN point 2: a stranger should always know the ONE next thing.
	// Derived from live state each frame — first unmet beat wins.
	const UWorld* W = GetWorld();
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	const UInventoryComponent* Inv = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!W || !GI || !Progression)
	{
		return FString();
	}

	// The forest (Walt, 2026-12-10: the game starts there): the one next thing is the house.
	if (AForestHouseEntrance::IsForest(W))
	{
		if (Pawn) return Crown::ForestHint(Pawn->GetActorLocation());
		return TEXT("Follow the path to the house. [E] at its door goes inside.");
	}

	// The waterfront (Walt, 2026-12-13: the game begins there): Isla first, then the way west.
	if (SibeliusWaterfront::IsWaterfront(W))
	{
#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("LabLuna"))) return TEXT("Luna Cafe by the clock");
#endif
		return Progression->HasClaimedGrant(SibeliusWaterfront::GoldenKeyGrant)
			? TEXT("West to the forest  |  Dinner at Luna by the clock")
			: TEXT("Meet Isla on the pier.  [E] Talk");
	}

	// 0) A refuser wave overrides everything — teach the fight under pressure.
	if (const UHallAlarmSubsystem* Alarm = GI->GetSubsystem<UHallAlarmSubsystem>())
	{
		if (Alarm->IsAlarmTriggered())
		{
			for (TActorIterator<ACharacter> It(const_cast<UWorld*>(W)); It; ++It)
			{
				if (Cast<ARefuserController>(It->GetController()))
				{
					return TEXT("Mrs. Hall's Refusers are loose — get close and FIGHT them [F]");
				}
			}
		}
	}

	/* 0.5) THE CITY AND WHAT COMES AFTER IT (docs/FUN_PLAN_2.md A1).

	   Above every office beat, because none of them can apply where it fires — the powers
	   are all earned long before a player stands in Trans Human City — and above (1)'s
	   all-powers early-out in particular, which returns an empty string and would silence
	   the last third of the game. Below the refuser override at (0), which outranks
	   everything by design: a wave is happening to you now.

	   An empty return means "not one of those levels, or nothing left to do there", and
	   everything below runs exactly as it did. */
	{
		const FString CityLine = CityObjective();
		if (!CityLine.IsEmpty())
		{
			return CityLine;
		}
	}

	const int32 Keys  = Inv ? Inv->GetCount(EResourceType::Key) : 0;
	const int32 Powers = Progression->NumUnlocked();
	const int32 PowerCount = static_cast<int32>(EPowerVerb::Count);

	/* FIRST TICKET (docs/MACHINE_PLAN.md §8, ratified). Mrs. Hall already handed
	   the player a job; the gold line used to send them to poker instead. While the
	   legacy system is in this level and the ticket is open, that job outranks the
	   glass / poker / agent beats. Cathedral and temple keep their own objectives. */
	{
		FString Map = W->GetMapName();
		Map.RemoveFromStart(W->StreamingLevelsPrefix);
		const bool bAway = Map.Contains(TEXT("Cathedral")) || Map.Contains(TEXT("AI_Temple"))
			|| Map.Contains(TEXT("Forest")) || Map.Contains(TEXT("Carousel"));
		if (!bAway
			&& !Progression->IsUnlocked(EPowerVerb::Compile)
			&& !Progression->HasClaimedGrant(ALegacyMachine::IntermittentTicketGrant))
		{
			const ALegacyMachine* Machine = nullptr;
			for (TActorIterator<ALegacyMachine> It(const_cast<UWorld*>(W)); It; ++It)
			{
				Machine = *It;
				break;
			}
			if (Machine)
			{
				const bool bFirstTicketDone =
					Progression->HasClaimedGrant(ALegacyMachine::ClosedTicketGrant);

				if (!bFirstTicketDone)
				{
					/* THE GOLD LINE NOW AGREES WITH KAIA (Walt, 2026-09-26).

					   Her locked opening ends "Come upstairs. I have powers to give you"
					   (docs/CINEMATICS.md, script A) — and the banner met the player at
					   second 36 telling him to stay downstairs and work the machine. The
					   voice sent him up, the screen sent him down, and that is the first
					   forty seconds of the game. The script was locked 2026-08-25; the
					   living-room First Ticket landed after it (MACHINE_PLAN §8) and
					   nothing came back to reconcile the two.

					   So Refactor is asked FIRST and the machine second. Order, not text:
					   pointing the Tutorial.Vision line upstairs would have nagged
					   forever, because that gate only clears when V is actually held —
					   a player who obeyed it, went up and took the power would have been
					   told to go upstairs again. Asking for the verb first advances on
					   the thing the line tells him to do.

					   ASibeliusHUD::DrawObjective renders one line, so these stay short. */
					if (!Progression->IsUnlocked(EPowerVerb::Refactor))
					{
						return TEXT("Kaia is upstairs, with the first power to give you.");
					}
					if (!Progression->HasClaimedGrant(TEXT("Tutorial.Vision")))
					{
						return TEXT("The legacy system is throwing. Hold [V] and read the parts.");
					}
					if (!Machine->AreAllFaultsCleared())
					{
						return TEXT("Back to the machine. Fix the part that is lying [R].");
					}
					return TEXT("Watch the next piece. ACCEPT means the ticket is done.");
				}

				/* THE SECOND TICKET. The line is dropping pieces again — but not every
				   one, which is the whole difficulty and the whole lesson. These lines
				   are the only place the game says "branch it", because Test-Drive has
				   been a key with nothing to do since Chapter 4 and a player who has
				   never needed it will not think to reach for it now. */
				if (!Progression->IsUnlocked(EPowerVerb::TestDrive))
				{
					return TEXT("It is dropping pieces again — not all of them. [6] is not yet yours.");
				}
				if (!Machine->AreAllFaultsCleared())
				{
					return TEXT("Sometimes, not always. Hold [V] and find the word that changed.");
				}
				if (!Machine->IsProvenClean())
				{
					return TEXT("Three good pieces is luck, not a fix. [6] to branch, [E] to test it.");
				}
				return TEXT("It holds. [7] keeps the fix; the next ACCEPT closes the job.");
			}
		}
	}

	// 1) ALL POWERS outranks the early beats (Walt QA: a veteran whose keys
	// were long spent got told to build a key while standing at the finale).
	if (Powers >= PowerCount)
	{
		// Walt QA #2: gate on the DURABLE save claim, not the session flag —
		// the session flag sent a finished player to re-perform the rite at a
		// rightly-silent altar (and to hurdle the altar block).
		if (!Progression->HasClaimedGrant(TEXT("Finale.Synthesis")))
		{
			// Location-aware: in the cathedral itself, say exactly what to do
			// with the wall in your face.
			FString Map = W->GetMapName();
			Map.RemoveFromStart(W->StreamingLevelsPrefix);
			if (Map.Contains(TEXT("Cathedral")))
			{
				return TEXT("Stand at the ALTAR (the low block before the wall) and USE your six powers in turn — the wall falls when the rite completes");
			}
			return TEXT("All six powers are yours — the cathedral altar awaits the Synthesis");
		}
		return FString();   // Synthesis done: free play, no nagging
	}

	// 2) Opening: they start with Code Vision. Teach it on the glass behind them
	// (the poker door). Do NOT send a new player hunting COMPILE.
	if (!Progression->HasClaimedGrant(TEXT("Tutorial.Vision")))
	{
		/* "HIDDEN THINGS", not "hidden doors" (Walt, 2026-09-06). The library level is cut
		   and the poker cabinet now stands where its door did, hidden until Code Vision
		   finds it. The lesson is unchanged — hold V, something is there — but the thing
		   at the glass is no longer a door. */
		/* And not "look at the glass" any more (Walt, 2026-09-27): the poker cabinet there is
		   plainly visible now, and the lesson is taught at the legacy machine. */
		return TEXT("Vision [V] shows what is hidden. Hold it and look around.");
	}

	// 3) Poker through the glass. A living-room table book must not steal this
	// line — they pick that up for E + sauce, then still go play. Only in the living room:
	// anywhere else the line does not apply, and the next beat speaks.
	if (!Progression->HasClaimedGrant(TEXT("Tutorial.Poker")) && Keys == 0
		&& SibeliusHUDDetail::IsInLivingRoom(Pawn))
	{
		return TEXT("Poker is at the glass behind you — [E] to play.");
	}

	/* 4) After poker: where the powers come from. Not an upstairs invite.

	   "Walk into a glowing shrine when you find one" described the old floating spheres,
	   and told the player to do the exact thing that was ambushing them. The powers come
	   from the AI agents now (docs/SPINE.md): you ASK, and asking is a choice. It also
	   stops the game using a word — shrine — that it never says anywhere else and that
	   belongs to a cathedral rather than a home office. */
	if (Keys == 0)
	{
		const int32 Books = Inv ? Inv->GetCount(EResourceType::Book) : 0;
		int32 KeyCost = 0;
		for (TActorIterator<ABuildSite> It(const_cast<UWorld*>(W)); It; ++It)
		{
			if (It->IsAtticKeyOrb() && !It->IsBuilt())
			{
				KeyCost = It->Cost;
				break;
			}
		}
		if (KeyCost > 0 && Books >= KeyCost)
		{
			return TEXT("Walk into the glowing sphere in the library alcove — it is the attic key");
		}
	}

	// At home only (IsAtHome): away - the chess park, the courts - it nags over a side game.
	if (Keys == 0 && !Progression->IsUnlocked(EPowerVerb::Compile) && SibeliusHUDDetail::IsAtHome(Pawn))
	{
		return TEXT("The AI agents can give you powers. Find one and press [E].");
	}

	// 5) COMPILE is yours: the attic ladder is a build, not a find. Tell them
	// where, and how many books, so a short stack does not look like a missing site.
	if (Progression->IsUnlocked(EPowerVerb::Compile))
	{
		const ABuildSite* Stair = nullptr;
		for (TActorIterator<ABuildSite> It(const_cast<UWorld*>(W)); It; ++It)
		{
			if (It->Output == EBuildOutput::Structure && !It->IsBuilt())
			{
				Stair = *It;
				break;
			}
		}
		if (Stair)
		{
			const int32 Books = Inv ? Inv->GetCount(EResourceType::Book) : 0;
			if (Books < Stair->Cost)
			{
				return FString::Printf(
					TEXT("The attic ladder needs %d books, then [C] at the opening. You have %d"),
					Stair->Cost, Books);
			}
			return TEXT("Stand in the opening where the ladder was and press [C]");
		}
	}

	// 6) Compile earned, no key: they find the alcove themselves.
	if (Keys == 0)
	{
		return FString();
	}

	// 7) Key in hand, powers remain: the wider house opens. At home only, like (4): the
	// hatch is in the house (Walt, 2026-10-15: "yes keep that one home too").
	if (!SibeliusHUDDetail::IsAtHome(Pawn))
	{
		return FString();
	}
	return FString::Printf(
		TEXT("Your key opens the attic hatch [E]. Powers earned: %d of %d — seek the granting places"),
		Powers, PowerCount);
}

void ASibeliusHUD::DrawObjective()
{
	if (!Canvas || bOverlayVisible)
	{
		return;   // the dev overlay owns the screen when visible
	}
	const FString Objective = ComputeObjective();
	if (Objective.IsEmpty())
	{
		return;
	}
	// Walt QA: the first cut was unreadable at 4K across a desk. Big, full-bright
	// gold on a dark backing strip — a proper quest banner.
	const float Scale = OverlayTextScale * 1.3f;
	float W = 0.0f, H = 0.0f;
	GetTextSize(Objective, W, H, nullptr, Scale);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = SibeliusWaterfront::IsWaterfront(GetWorld()) && Canvas->ClipX < W + 720.f ? 84.f : 20.f;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), X - 14.0f, Y - 6.0f, W + 28.0f, H + 12.0f);
	DrawText(Objective, FLinearColor(1.0f, 0.85f, 0.35f, 1.0f), X, Y, nullptr, Scale);
}

void ASibeliusHUD::DrawWorldName()
{
	if (!Canvas)
	{
		return;
	}
	const ASibeliusGameCharacter* PlayerChar = Cast<ASibeliusGameCharacter>(GetOwningPawn());
	if (!PlayerChar || !PlayerChar->IsAwayFromOffice())
	{
		return;   // the office needs no nameplate
	}

	FString Map = GetWorld() ? GetWorld()->GetMapName() : FString();
	Map.RemoveFromStart(GetWorld()->StreamingLevelsPrefix);   // strip the PIE prefix

	FString Name;
	if      (Map.Contains(TEXT("Cathedral")))    { Name = TEXT("THE CATHEDRAL"); }
	else if (Map.Contains(TEXT("AI_Temple")))    { Name = TEXT("THE AI TEMPLE"); }
	else if (Map.Contains(TEXT("Genesis")))      { Name = TEXT("THE AI CITY"); }   // through the seed upstairs
	else                                          { return; }

	const float Scale = OverlayTextScale * 0.9f;
	float W = 0.0f, H = 0.0f;
	GetTextSize(Name, W, H, nullptr, Scale);
	// Under the objective banner, readable at 4K desk distance (Walt QA).
	const float Y = 20.0f + H * 2.6f;

	/* THE AI CITY IS A TITLE, NOT A NAMEPLATE (Walt, 2026-10-18: "let's make "THE AI CITY" much
	   bigger for a title"). The engine's large font - crisp at size, where the medium one blurs -
	   in Celestial Fortune's gold, on a darker plate, since it sits over the sun. Same top line
	   as the other worlds' names. */
	if (Map.Contains(TEXT("Genesis")))
	{
		UFont* Big = GEngine ? GEngine->GetLargeFont() : nullptr;
		const float TitleScale = OverlayTextScale * 2.4f;   // 1.5 was twice the nameplate; Walt asked for much bigger
		float TW = 0.0f, TH = 0.0f;
		GetTextSize(Name, TW, TH, Big, TitleScale);
		const float TX = (Canvas->ClipX - TW) * 0.5f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f), TX - 36.0f, Y - 12.0f, TW + 72.0f, TH + 24.0f);
		DrawText(Name, FLinearColor(1.0f, 0.82f, 0.3f, 0.97f), TX, Y, Big, TitleScale);
		return;
	}

	const float X = (Canvas->ClipX - W) * 0.5f;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.4f), X - 10.0f, Y - 4.0f, W + 20.0f, H + 8.0f);
	DrawText(Name, FLinearColor(0.9f, 0.85f, 0.7f, 0.95f), X, Y, nullptr, Scale);
}

void ASibeliusHUD::DrawBackToOfficeHint()
{
	if (!Canvas)
	{
		return;
	}

	const ASibeliusGameCharacter* PlayerChar = Cast<ASibeliusGameCharacter>(GetOwningPawn());
	if (!PlayerChar || !PlayerChar->IsAwayFromOffice() || AForestHouseEntrance::IsForest(GetWorld()) || SibeliusWaterfront::IsWaterfront(GetWorld()))
	{
		return;   // (the forest's way in is the house)
	}

	const FString Hint = TEXT("[O] Back to Office");
	float HintW = 0.0f, HintH = 0.0f;
	GetTextSize(Hint, HintW, HintH, nullptr, OverlayTextScale);
	const float HintX = (Canvas->ClipX - HintW) * 0.5f;
	const float HintY = Canvas->ClipY - HintH - 48.0f;   // a hand above the bottom edge
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), HintX - 10.0f, HintY - 6.0f, HintW + 20.0f, HintH + 12.0f);
	DrawText(Hint, FLinearColor(1.0f, 1.0f, 1.0f, 0.9f), HintX, HintY, nullptr, OverlayTextScale);

	// What this world asks of him, stacked just above it, on one strip.
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Now < AwayHintUntil && !AwayHint.IsEmpty())
	{
		TArray<FString> Lines;
		AwayHint.ParseIntoArray(Lines, TEXT("\n"), false);
		const float Scale = OverlayTextScale;   // was 0.85x: Walt, 2026-10-09, "just a bit bigger"
		float MaxW = 0.0f, LineH = 0.0f;
		for (const FString& Line : Lines)
		{
			float W = 0.0f, H = 0.0f;
			GetTextSize(Line.IsEmpty() ? FString(TEXT(" ")) : Line, W, H, nullptr, Scale);
			MaxW = FMath::Max(MaxW, W);
			LineH = FMath::Max(LineH, H);
		}
		const float Bottom = HintY - 6.0f - 14.0f;
		float Y = Bottom - LineH * Lines.Num();
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), (Canvas->ClipX - MaxW) * 0.5f - 12.0f, Y - 6.0f, MaxW + 24.0f, LineH * Lines.Num() + 12.0f);
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			float W = 0.0f, H = 0.0f;
			GetTextSize(Lines[I], W, H, nullptr, Scale);
			DrawText(Lines[I], I == 0 ? FLinearColor(1.0f, 0.85f, 0.4f, 0.95f) : FLinearColor(1.0f, 1.0f, 1.0f, 0.9f),
				(Canvas->ClipX - W) * 0.5f, Y, nullptr, Scale);
			Y += LineH;
		}
	}
}

void ASibeliusHUD::ShowAwayHint(const FString& Text, float Seconds)
{
	AwayHint = Text;
	AwayHintUntil = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + Seconds;
}

void ASibeliusHUD::DrawMachineHint()
{
	if (!Canvas)
	{
		return;
	}

	const APawn* PlayerPawn = GetOwningPawn();
	UWorld* World = GetWorld();
	if (!PlayerPawn || !World)
	{
		return;
	}

	// Nearest cabinet within reach. The cathedral holds one machine, so this is a
	// handful of comparisons — not worth caching, and a cache would go stale when the
	// finale rearranges the apse.
	const FVector Here = PlayerPawn->GetActorLocation();
	const float RangeSq = MachineHintRange * MachineHintRange;

	/* AN ARCADE MACHINE NEEDS THE RETICLE ON IT (2026-10-16). Range alone was right for the
	   cathedral, where the machine stands alone in the apse. The office's machine stands in
	   the hall by Kaia's door, and range put PLAY THE MACHINE under Kaia's own prompts while
	   E would talk to her (Walt's screenshot). So a machine that is not the cathedral's
	   shows the hint only when it is what E would act on. */
	const UInteractorComponent* Interactor = PlayerPawn->FindComponentByClass<UInteractorComponent>();
	const AActor* Focused = Interactor ? Interactor->GetFocusedActor() : nullptr;

	const ASlotCabinet* Nearest = nullptr;
	float BestSq = RangeSq;
	for (TActorIterator<ASlotCabinet> It(World); It; ++It)
	{
		const ASlotCabinet* Cab = *It;
		if (!Cab || Cab->IsScreenOpen())
		{
			continue;   // already playing — the screen has its own controls line
		}
		if (!Cab->bIsTheCathedralMachine && Focused != Cab)
		{
			continue;
		}
		const float DSq = FVector::DistSquared(Here, Cab->GetActorLocation());
		if (DSq < BestSq)
		{
			BestSq = DSq;
			Nearest = Cab;
		}
	}

	if (!Nearest)
	{
		return;
	}

	// WHY THIS EXISTS. With the fate carousel removed from the apse the cabinet reads as
	// a bare marble block, and a player has no reason to think it does anything. The
	// IInteractable prompt would normally say so — but prompts go through
	// AddOnScreenDebugMessage, which is SUPPRESSED in Shipping, so every actual player
	// would walk past a plinth. Drawn on the HUD canvas it survives packaging.
	const FString Hint = TEXT("[E]  PLAY THE MACHINE");
	const float Scale = OverlayTextScale * 2.1f;
	float W = 0.0f, H = 0.0f;
	GetTextSize(Hint, W, H, nullptr, Scale);

	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = Canvas->ClipY * 0.66f;   // below the reticle, clear of the memoir band

	// FULL brightness at any distance inside the range.
	//
	// This first faded with distance, which had it exactly backwards: the hint was
	// faintest when the player was furthest away, and that is precisely when they have
	// not yet worked out the plinth does anything. Its whole job is to be noticed from
	// across the apse. Once you are close enough to read the cabinet, you no longer need
	// telling.
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), X - 26.0f, Y - 12.0f, W + 52.0f, H + 24.0f);
	DrawText(Hint, FLinearColor(1.0f, 0.86f, 0.25f, 1.0f), X, Y, nullptr, Scale);
}

void ASibeliusHUD::DrawCrosshair()
{
	if (!Canvas)
	{
		return;
	}

	// One reticle for the whole game — see SibeliusReticle.h. Sizes below are
	// 1080p-reference px; Draw() scales them by resolution and adds the outline.
	SibeliusReticle::FStyle Style;
	Style.ArmLength = ArmLength;
	Style.Thickness = Thickness;
	Style.CenterGap = CenterGap;
	Style.DotRadius = DotRadius;
	Style.Color     = Color;

	SibeliusReticle::Draw(*this, *Canvas, Style);
}

void ASibeliusHUD::DrawDevOverlay()
{
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;

	float Y = 50.0f;
	auto Line = [this, &Y, Font](const FString& Text, const FLinearColor& Col)
	{
		DrawText(Text, Col, 16.0f, Y, Font, OverlayTextScale); // Scale param doubles the glyphs
		Y += 15.0f * OverlayTextScale;                         // keep line spacing in step
	};

	const FLinearColor Head(0.55f, 0.85f, 1.0f, 1.0f);
	const FLinearColor White(1.0f, 1.0f, 1.0f, 1.0f);
	const FLinearColor Dim(0.7f, 0.7f, 0.7f, 1.0f);

	Line(TEXT("== HELP ==   (H to hide)"), Head);
	Line(TEXT("== JOURNAL ==   (J to reveal / hide)"), Head);

	APawn* Pawn = PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	UWorld* W = GetWorld();

	// --- INVENTORY: every resource type + count ---
	Line(TEXT("INVENTORY"), Head);
	UInventoryComponent* Inv = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (Inv)
	{
		if (const UEnum* ResEnum = StaticEnum<EResourceType>())
		{
			for (int32 i = 0; i < ResEnum->NumEnums(); ++i)
			{
				const FString Name = ResEnum->GetNameStringByIndex(i);
				if (Name.Contains(TEXT("_MAX")))
				{
					continue;
				}
				const int32 Count = Inv->GetCount(static_cast<EResourceType>(ResEnum->GetValueByIndex(i)));
				Line(FString::Printf(TEXT("  %s: %d"), *Name, Count), White);
			}
		}
	}
	else
	{
		Line(TEXT("  (no inventory)"), Dim);
	}

	// --- world pass for the PROGRESS counts ---
	int32 RefacTotal = 0, RefacOn = 0, HatchTotal = 0, HatchLocked = 0, SiteTotal = 0, SiteBuilt = 0;
	if (W)
	{
		for (TActorIterator<ABuildSite> It(W); It; ++It)
		{
			++SiteTotal;
			if (It->IsBuilt()) { ++SiteBuilt; }
		}
		for (TActorIterator<AHatchLock> It(W); It; ++It)
		{
			++HatchTotal;
			if (It->IsLocked()) { ++HatchLocked; }
		}
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			TInlineComponentArray<URefactorableComponent*> Comps(*It);
			for (URefactorableComponent* C : Comps)
			{
				++RefacTotal;
				if (C->IsRefactored()) { ++RefacOn; }
			}
		}
	}

	// --- PROGRESS: chapter flags (no score system yet) ---
	Line(TEXT("PROGRESS"), Head);
	Line(FString::Printf(TEXT("  refactored: %d/%d"), RefacOn, RefacTotal), White);
	Line(FString::Printf(TEXT("  hatches locked: %d/%d"), HatchLocked, HatchTotal), White);
	Line(FString::Printf(TEXT("  built sites: %d/%d"), SiteBuilt, SiteTotal), White);

	// --- FUN-2: sauce wallet + earned powers ---
	if (const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this))
	{
		Line(FString::Printf(TEXT("  SAUCE: %d"), Progression->GetSauce()),
			FLinearColor(0.4f, 1.0f, 0.5f, 1.0f));
		FString Powers;
		for (uint8 i = 0; i < static_cast<uint8>(EPowerVerb::Count); ++i)
		{
			const EPowerVerb Verb = static_cast<EPowerVerb>(i);
			if (Progression->IsUnlocked(Verb))
			{
				Powers += (Powers.IsEmpty() ? TEXT("") : TEXT("  ")) + PowerVerbDisplayName(Verb);
			}
		}
		Line(FString::Printf(TEXT("  powers %d/%d: %s"),
			Progression->NumUnlocked(), static_cast<int32>(EPowerVerb::Count), *Powers), White);
	}

	// --- GENERATE: price + catalog size (Ch6; paid in sauce since 2026-10-29) ---
	Line(TEXT("GENERATE"), Head);
	UGenerateComponent* Gen = Pawn ? Pawn->FindComponentByClass<UGenerateComponent>() : nullptr;
	if (Gen)
	{
		Line(FString::Printf(TEXT("  %d sauce per unit    catalog: %d"), UGenerateComponent::SaucePerCost, Gen->GetCatalogNum()), White);
	}
	else
	{
		Line(TEXT("  (no generate component)"), Dim);
	}

	// --- CONTROLS: every binding, for reference ---
	Line(TEXT("CONTROLS"), Head);
	Line(TEXT("  F fight   E interact    V vision"), White);
	Line(TEXT("  R refactor    C compile    G make a film"), White);
	Line(TEXT("  6 enter  7 merge  8 discard  9 clear-deploy(dev)  0 deploy"), White);
	Line(TEXT("  M menu    J how to play    H hide/show overlay    Q quit (press twice)"), White);
	Line(TEXT("  O back to office (in a wander world)"), White);
}
