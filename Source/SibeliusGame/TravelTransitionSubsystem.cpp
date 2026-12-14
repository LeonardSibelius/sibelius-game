// TravelTransitionSubsystem.cpp — see header.

#include "TravelTransitionSubsystem.h"
#include "SibeliusHUD.h"   // player-facing messages draw on the HUD canvas (Shipping-safe)
#include "STravelShimmerScreen.h"
#include "SibeliusGame.h"                // LogSibeliusGame

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "MoviePlayer.h"                 // force-dismiss the loading screen on map load
#include "UObject/UObjectGlobals.h"

namespace TravelTransitionNS
{
	constexpr float FadeToBlackTime = 0.30f;   // immediate feedback before the load
	constexpr float HoldBeforeOpen  = 0.35f;   // let the cover paint + fade finish, THEN OpenLevel
	constexpr float FadeInTime      = 0.55f;   // reveal into gameplay on the destination
	constexpr int32 CoverZOrder     = 10000;   // above HUD / UMG
	constexpr float WatchdogSeconds = 60.0f;   // never trap the player behind a stuck loading screen
}

void UTravelTransitionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UTravelTransitionSubsystem::OnPostLoadMap);
}

void UTravelTransitionSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	ClearWatchdog();
	RemoveCover();
	Super::Deinitialize();
}

UGameViewportClient* UTravelTransitionSubsystem::GetViewport() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetGameViewportClient() : nullptr;
}

void UTravelTransitionSubsystem::Travel(const UObject* WorldContext, FName LevelName, FName ArrivalTag)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (UTravelTransitionSubsystem* Sub = GI ? GI->GetSubsystem<UTravelTransitionSubsystem>() : nullptr)
	{
		Sub->PendingArrivalTag = ArrivalTag;   // every travel overwrites (None clears) — no stale leaks
		Sub->BeginTravel(LevelName);
		return;
	}

	// Headless / no subsystem (e.g. a commandlet): just travel, no cover.
	if (World)
	{
		UGameplayStatics::OpenLevel(World, LevelName);
	}
}

FName UTravelTransitionSubsystem::ConsumeArrivalTag()
{
	const FName Tag = PendingArrivalTag;
	PendingArrivalTag = NAME_None;
	return Tag;
}

void UTravelTransitionSubsystem::BeginTravel(FName LevelName)
{
	if (bTravelInProgress)
	{
		return;   // debounce a second trigger mid-transition
	}

	using namespace TravelTransitionNS;

	UGameViewportClient* VP = GetViewport();
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!VP || !World)
	{
		// No viewport (dedicated server / headless): open immediately.
		if (World)
		{
			UGameplayStatics::OpenLevel(World, LevelName);
		}
		return;
	}

	bTravelInProgress = true;
	PendingLevelName = LevelName;

	RemoveCover();
	CoverWidget = SNew(STravelShimmerScreen)
		.ContextText(ContextLineForLevel(LevelName.ToString()))
		.FadeIn(true)
		.FadeDuration(FadeToBlackTime);
	VP->AddViewportWidgetContent(CoverWidget.ToSharedRef(), CoverZOrder);

	// SAFEGUARD: if the destination never finishes loading (map missing / load failure /
	// PostLoadMapWithWorld never fires), abort the loading screen instead of trapping the
	// player forever. The core ticker survives the level travel, unlike a world timer.
	ClearWatchdog();
	WatchdogHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &UTravelTransitionSubsystem::OnWatchdog), WatchdogSeconds);

	// Defer the (blocking) OpenLevel a beat so the cover paints first — the press reads as
	// registered instantly. The MoviePlayer loading screen then covers the load in packaged.
	World->GetTimerManager().SetTimer(
		OpenLevelTimer,
		FTimerDelegate::CreateUObject(this, &UTravelTransitionSubsystem::DoOpenLevel, LevelName),
		HoldBeforeOpen, /*bLoop=*/false);
}

void UTravelTransitionSubsystem::DoOpenLevel(FName LevelName)
{
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		UGameplayStatics::OpenLevel(World, LevelName);
	}
}

void UTravelTransitionSubsystem::OnPostLoadMap(UWorld* LoadedWorld)
{
	// We got a map-load signal — the watchdog is no longer needed.
	ClearWatchdog();

	if (!bTravelInProgress)
	{
		return;   // only reveal after a travel WE initiated (not the first map / editor loads)
	}
	bTravelInProgress = false;

	using namespace TravelTransitionNS;

	// Force-dismiss the MoviePlayer loading screen. A FAST load (e.g. the ~1s L_AI_Temple)
	// can miss bAutoCompleteWhenLoadingCompletes' "loading done" edge and otherwise spin
	// forever; an explicit stop on the map-load signal guarantees it comes down.
	if (IsMoviePlayerEnabled() && GetMoviePlayer()->IsMovieCurrentlyPlaying())
	{
		GetMoviePlayer()->StopMovie();
	}

	UGameViewportClient* VP = GetViewport();
	if (!VP)
	{
		RemoveCover();
		return;
	}

	// Remove the stale fade-in cover (don't orphan it behind the new one), then add a fresh
	// full-black cover that fades OUT into gameplay.
	RemoveCover();
	CoverWidget = SNew(STravelShimmerScreen)
		.ContextText(ContextLineForLevel(LoadedWorld ? LoadedWorld->GetMapName() : FString()))
		.FadeOut(true)
		.FadeDuration(FadeInTime)
		.OnFadeComplete(FSimpleDelegate::CreateUObject(this, &UTravelTransitionSubsystem::RemoveCover));
	VP->AddViewportWidgetContent(CoverWidget.ToSharedRef(), CoverZOrder);
}

bool UTravelTransitionSubsystem::OnWatchdog(float /*DeltaTime*/)
{
	using namespace TravelTransitionNS;
	WatchdogHandle.Reset();

	if (bTravelInProgress)
	{
		bTravelInProgress = false;

		// Surface the failure — do NOT mask it.
		UE_LOG(LogSibeliusGame, Error,
			TEXT("[Travel] timed out after %.0fs waiting for '%s' to finish loading — aborting the loading screen "
			     "(the level may be missing or failed to load)."),
			WatchdogSeconds, *PendingLevelName.ToString());

		// Tear down BOTH covers so the player is never trapped behind an opaque screen.
		if (IsMoviePlayerEnabled() && GetMoviePlayer()->IsMovieCurrentlyPlaying())
		{
			GetMoviePlayer()->StopMovie();
		}
		RemoveCover();

		ASibeliusHUD::Toast(this,
			FString::Printf(TEXT("Travel to %s failed to load — please try again."), *PendingLevelName.ToString()),
			10.0f, SibeliusToast::Bad);
	}
	return false;   // one-shot
}

void UTravelTransitionSubsystem::ClearWatchdog()
{
	if (WatchdogHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(WatchdogHandle);
		WatchdogHandle.Reset();
	}
}

void UTravelTransitionSubsystem::RemoveCover()
{
	if (CoverWidget.IsValid())
	{
		if (UGameViewportClient* VP = GetViewport())
		{
			VP->RemoveViewportWidgetContent(CoverWidget.ToSharedRef());
		}
		CoverWidget.Reset();
	}
}

FText UTravelTransitionSubsystem::ContextLineForLevel(const FString& LevelName)
{
	if (LevelName.Contains(TEXT("SibeliusHotel")))
	{
		return NSLOCTEXT("Travel", "GenerateHotel", "Generating the Sibelius Hotel...");
	}
	if (LevelName.Contains(TEXT("Poplar_Forest")) || LevelName.Contains(TEXT("Elsewhere")))
	{
		return NSLOCTEXT("Travel", "EnterForest", "Entering the Many Worlds...");
	}
	if (LevelName.Contains(TEXT("KaiaHome")))
	{
		// Through the portal at the end of the hall (CompilePortal.h): light years, not a door.
		return NSLOCTEXT("Travel", "EnterKaiaHome", "Kaia's virtual home, many light years away...");
	}
	if (LevelName.Contains(TEXT("EliseHome")))
	{
		// Her grassland (make_virtual_home.py), through a portal of its own.
		return NSLOCTEXT("Travel", "EnterEliseHome", "Elise's virtual home, many light years away...");
	}
	if (LevelName.Contains(TEXT("AislingHome")))
	{
		// Her snowfield (make_virtual_home.py), through the portal beside her in the AI temple.
		return NSLOCTEXT("Travel", "EnterAislingHome", "Aisling's virtual home, many light years away...");
	}
	if (LevelName.Contains(TEXT("IslaHome")) || LevelName.Contains(TEXT("IslaKeep")))
	{
		// Her home (make_virtual_home.py), through the portal in the attic: Fafnir's Keep since
		// 2026-10-24 (L_IslaKeep), a space station before it (L_IslaHome).
		return NSLOCTEXT("Travel", "EnterIslaHome", "Isla's virtual home, many light years away...");
	}
	if (LevelName.Contains(TEXT("Genesis")))
	{
		// Through the portal at the end of the upstairs hall: the sphere the AIs built round a star.
		return NSLOCTEXT("Travel", "EnterGenesis", "The AI city, a sphere built round a star...");
	}
	if (LevelName.Contains(TEXT("Chess")))
	{
		return NSLOCTEXT("Travel", "EnterChess", "The Transhuman Chess Park...");
	}
	if (LevelName.Contains(TEXT("Bowling")))
	{
		return NSLOCTEXT("Travel", "EnterBowling", "The Transhuman Bowling Alley...");
	}
	if (LevelName.Contains(TEXT("Kart")))
	{
		// L_Kart, before L_City's "City" catch-all below: it is the city's streets, raced.
		return NSLOCTEXT("Travel", "EnterKart", "The Transhuman Grand Prix...");
	}
	if (LevelName.Contains(TEXT("Office")))
	{
		return NSLOCTEXT("Travel", "ReturnOffice", "Returning to the office...");
	}
	if (LevelName.Contains(TEXT("Cathedral")))
	{
		return NSLOCTEXT("Travel", "EnterCathedral", "Entering the Cathedral...");
	}
	if (LevelName.Contains(TEXT("Temple")))
	{
		return NSLOCTEXT("Travel", "EnterTemple", "Entering the Temple...");
	}
	// The freed world, reached by [>] from the won battle. It does not name itself,
	// for the same reason the choice does not: not knowing is the appeal.
	if (LevelName.Contains(TEXT("City")))
	{
		return NSLOCTEXT("Travel", "EnterCity", "Somewhere you have never been...");
	}
	if (LevelName.Contains(TEXT("Cine_Launch")))
	{
		return NSLOCTEXT("Travel", "Ignition", "Ignition...");
	}
	/* THE FIRST SCREEN OF THE GAME SAYS NOTHING (Walt, 2026-09-26).

	   "Traveling..." is the honest word for a door between two worlds and the wrong
	   one for a boot: this is the default map, nobody has been anywhere yet, and the
	   first word the game showed him was about a journey that had not happened. The
	   cover itself stays — it still hides the load, and the throbber still turns —
	   it just stops narrating.

	   Matched by name rather than by "is this the first load", because the subsystem
	   is handed a map name and nothing else, and the boot map is a fixed one
	   (GameDefaultMap, DefaultEngine.ini). */
	// Since 2026-12-10 the game boots into the forest; going back there needs no word either.
	// Since 2026-12-13 it boots on the waterfront (Waterfront.h), and the forest is its next stop.
	if (LevelName.Contains(TEXT("Cine_KaiaIntro")) || LevelName.Contains(TEXT("L_Forest"))
		|| LevelName.Contains(TEXT("L_FirstLight")))
	{
		return FText::GetEmpty();
	}
	return NSLOCTEXT("Travel", "Traveling", "Traveling...");
}
