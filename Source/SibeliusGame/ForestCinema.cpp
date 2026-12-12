#include "ForestCinema.h"

#include "SibeliusHUD.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "ImageUtils.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "MrsHallMessageWidget.h"
#include "UObject/UObjectIterator.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogForestCinema, Log, All);

namespace
{
	FString FeaturePath(const TCHAR* File)
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies") / File);
	}

	TSharedRef<SWidget> FeatureBill(const FSlateBrush* Art, bool bIndoor)
	{
		const FLinearColor Gold(1.f, .74f, .34f);
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
		return SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(Art)]
			+ SOverlay::Slot().VAlign(VAlign_Bottom)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.004f,.016f,.032f,.92f))
				.Padding(FMargin(0,16,0,20))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[SNew(STextBlock).Text(NSLOCTEXT("ForestCinema","Title","R I G H T   O F   W A Y"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 65)).ColorAndOpacity(FLinearColor::White)]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,9,0,0)
					[SNew(STextBlock).Text(bIndoor
						? NSLOCTEXT("ForestCinema","Watch","E   WATCH / LEAVE      •      F   FULL SCREEN")
						: NSLOCTEXT("ForestCinema","Bill","NOW SHOWING     •     3 MINUTES"))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold",32)).ColorAndOpacity(Gold)]
				]
			];
	}
}

bool UForestCinemaSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UForestCinemaSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() == NM_DedicatedServer) return;
	FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UForestCinemaSubsystem::OnLevelAdded);
	for (ULevel* Level : World.GetLevels()) OnLevelAdded(Level, &World);
}

void UForestCinemaSubsystem::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.RemoveAll(this);
	Super::Deinitialize();
}

void UForestCinemaSubsystem::OnLevelAdded(ULevel* Level, UWorld* World)
{
	if (!Level || !World || World != GetWorld() || Cinema.IsValid()) return;
	if (UWorld::RemovePIEPrefix(Level->GetOutermost()->GetName()).EndsWith(TEXT("/Maps/Forest/L_ForestTheatre")))
	{
		FTransform Placement = FTransform::Identity;
		for (ULevelStreaming* Streaming : World->GetStreamingLevels())
		{
			if (Streaming && Streaming->GetLoadedLevel() == Level)
			{
				Placement = Streaming->LevelTransform;
				break;
			}
		}
		// Kit coordinates. Screen centre (-100,983,360), facing -Y. The
		// viewing camera looks along +Y from 5.2 m in front of the screen.
		const FTransform Seat = FTransform(FRotator(0,90,0),FVector(-100,456,360)) * Placement;
		FActorSpawnParameters Spawn;
		Spawn.OverrideLevel = Level;
		Spawn.ObjectFlags |= RF_Transient;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cinema = World->SpawnActor<AForestCinema>(AForestCinema::StaticClass(), Seat, Spawn);
	}
}

AForestCinema::AForestCinema()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = .2f;
	auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("CenterSeat"));
	RootComponent = Camera;
	Camera->SetFieldOfView(59.f);
	Camera->SetConstraintAspectRatio(true);
	Camera->SetAspectRatio(16.f/9.f);
	Sound = CreateDefaultSubobject<UMediaSoundComponent>(TEXT("FilmSound"));
	Sound->SetupAttachment(RootComponent);
	Sound->bAllowSpatialization = false;
	Sound->bIsUISound = true;
	InputPriority = 50;
}

UWidgetComponent* AForestCinema::MakeDisplay(FVector Offset, float Width)
{
	auto* Display = NewObject<UWidgetComponent>(this);
	Display->SetupAttachment(RootComponent);
	Display->SetRelativeLocation(Offset);
	Display->SetRelativeRotation(FRotator(0,180,0));
	Display->SetRelativeScale3D(FVector(Width / 1280.f));
	Display->SetWidgetSpace(EWidgetSpace::World);
	Display->SetDrawSize(FVector2D(1280,720));
	Display->SetBlendMode(EWidgetBlendMode::Opaque);
	Display->SetWindowFocusable(false);
	Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Display->SetGenerateOverlapEvents(false);
	Display->SetCastShadow(false);
	Display->SetManuallyRedraw(true);
	Display->RegisterComponent();
	return Display;
}

void AForestCinema::BeginPlay()
{
	Super::BeginPlay();
	Still.DrawAs = ESlateBrushDrawType::Image;
	Still.SetResourceObject(FImageUtils::ImportFileAsTexture2D(FeaturePath(TEXT("Right-of-Way.jpg"))));
	// Two landscape lightboxes on the brickwork that held the old poster cases.
	for (float Side : {410.f, -402.f})
	{
		MakeDisplay(FVector(-1574,Side,-116), 212.f)->SetSlateWidget(FeatureBill(&Still, false));
	}
	Screen = MakeDisplay(FVector(520,0,0), 524.f);
	ShowBill();
	UE_LOG(LogForestCinema, Display, TEXT("Right of Way ready. Seat %s, screen %s"),
		*GetActorLocation().ToString(), *Screen->GetComponentLocation().ToString());
}

void AForestCinema::ShowBill()
{
	Screen->SetManuallyRedraw(true);
	Screen->SetSlateWidget(FeatureBill(&Still, true));
	Screen->RequestRenderUpdate();
}

void AForestCinema::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector Seat = Pawn ? GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()) : FVector::ZeroVector;
	// Excludes the lobby, projection booth and the alley behind the screen.
	const bool bInside = Pawn && PC->IsLocalController() && Seat.X > -515 && Seat.X < 525
		&& FMath::Abs(Seat.Y) < 548 && Seat.Z > -310 && Seat.Z < 20;
	if (bShowing && (!bInside || Viewer.Get() != PC || PC->GetViewTarget() != this)) StopFilm();
	if (bInside != bInRoom || Viewer.Get() != PC)
	{
		if (Viewer.IsValid()) DisableInput(Viewer.Get());
		bInRoom = bInside;
		Viewer = PC;
		if (bInside)
		{
			EnableInput(PC);
			if (InputComponent && !bBound)
			{
				bBound = true;
				InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AForestCinema::ToggleFilm);
				InputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AForestCinema::ToggleFilm);
				InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AForestCinema::ToggleFullscreen);
			}
			ASibeliusHUD::Toast(Pawn, TEXT("Right of Way   |   E or gamepad X to watch or leave   |   F for full screen"), 5.f);
		}
	}
	if (bShowing && !bLoggedFrame && Film && Film->GetSurfaceWidth() >= 640 && Player->GetTime().GetTotalSeconds() > .2)
	{
		bLoggedFrame = true;
		GetWorldTimerManager().SetTimer(Deadline, this, &AForestCinema::StopFilm, 190.f, false);
		UE_LOG(LogForestCinema, Display, TEXT("First frames %.0fx%.0f, audio tracks %d"),
			Film->GetSurfaceWidth(), Film->GetSurfaceHeight(), Player->GetNumTracks(EMediaPlayerTrack::Audio));
	}
}

void AForestCinema::ToggleFilm()
{
	if (bShowing) { StopFilm(); return; }
	APlayerController* PC = Viewer.Get();
	if (!bInRoom || !PC || !PC->GetPawn()) return;
	ASibeliusHUD* HUD = Cast<ASibeliusHUD>(PC->GetHUD());
	if (HUD && HUD->IsCinematicHeld()) return;
	if (!Player)
	{
		Player = NewObject<UMediaPlayer>(this, NAME_None, RF_Transient);
		Player->SetDesiredPlayerName(TEXT("ElectraPlayer"));
		Player->PlayOnOpen = true;
		Player->SetLooping(false);
		Player->OnMediaOpened.AddDynamic(this, &AForestCinema::Opened);
		Player->OnMediaOpenFailed.AddDynamic(this, &AForestCinema::OpenFailed);
		Player->OnEndReached.AddDynamic(this, &AForestCinema::StopFilm);
		Film = NewObject<UMediaTexture>(this, NAME_None, RF_Transient);
		Film->NewStyleOutput = true;
		Film->UpdateResource();
		Film->SetMediaPlayer(Player);
		Projection.DrawAs = ESlateBrushDrawType::Image;
		Projection.SetResourceObject(Film);
		Sound->SetMediaPlayer(Player);
	}
	// The film's clock follows its sound. The sound component auto-starts when the theatre
	// streams in, minutes before anyone sits down, and by then it no longer pulls audio, so the
	// clock stood at zero and no picture was ever released (a black screen). Start it fresh for
	// every screening (Claude, 2026-12-11).
	Sound->Deactivate();
	Sound->Activate(true);
	// A memo already on screen when he sits down would sit on the picture: tuck it away for the
	// film and bring it back after (new memos are already deferred while the film plays).
	TuckedNotes.Reset();
	for (TObjectIterator<UMrsHallMessageWidget> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->IsInViewport() && It->IsVisible())
		{
			TuckedNotes.Emplace(*It, It->GetVisibility());
			It->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	PreviousView = PC->GetViewTarget();
	bShowing = true;
	bLoggedFrame = false;
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	PC->SetViewTarget(this);
	if (HUD) HUD->HoldCinematic(215.f);
	Screen->SetManuallyRedraw(false);
	Screen->SetSlateWidget(SNew(SImage).Image(&Projection));
	GetWorldTimerManager().SetTimer(Deadline, this, &AForestCinema::ProjectorTimeout, 12.f, false);
	const FString File = FeaturePath(TEXT("Right-of-Way.mp4"));
	if (!Player->OpenFile(File) && bShowing) OpenFailed(File);
}

void AForestCinema::Opened(FString Url)
{
	if (!bShowing) return;
	Film->SetMediaPlayer(nullptr);
	Film->SetMediaPlayer(Player);
	Film->UpdateResource();
	UE_LOG(LogForestCinema, Display, TEXT("Decoder %s, tracks %d video / %d audio, selected video %d"),
		*Player->GetPlayerName().ToString(), Player->GetNumTracks(EMediaPlayerTrack::Video),
		Player->GetNumTracks(EMediaPlayerTrack::Audio), Player->GetSelectedTrack(EMediaPlayerTrack::Video));
	UE_LOG(LogForestCinema, Display, TEXT("Playing Right of Way (%.2f s)"), Player->GetDuration().GetTotalSeconds());
}

void AForestCinema::ToggleFullscreen()
{
	if (!bShowing || !Viewer.IsValid()) return;
	if (auto* HUD = Cast<ASibeliusHUD>(Viewer->GetHUD()))
	{
		bFullscreen = !bFullscreen;
		HUD->SetCinematicVideo(bFullscreen ? Film.Get() : nullptr);
		UE_LOG(LogForestCinema, Display, TEXT("Full screen %d"), int32(bFullscreen));
	}
}

void AForestCinema::ProjectorTimeout()
{
	if (bShowing && !bLoggedFrame) OpenFailed(TEXT("No decoded video frames within 12 seconds"));
}

void AForestCinema::OpenFailed(FString Url)
{
	if (!bShowing) return;
	UE_LOG(LogForestCinema, Warning, TEXT("Unable to open %s"), *Url);
	StopFilm();
	if (Viewer.IsValid()) ASibeliusHUD::Toast(Viewer.Get(),TEXT("The projector could not open Right of Way."),4.f);
}

void AForestCinema::StopFilm()
{
	if (!bShowing) return;
	bShowing = false;
	GetWorldTimerManager().ClearTimer(Deadline);
	Player->Close();
	Sound->Deactivate();
	for (const TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>& Note : TuckedNotes)
	{
		if (UUserWidget* Card = Note.Key.Get()) Card->SetVisibility(Note.Value);
	}
	TuckedNotes.Reset();
	if (APlayerController* PC = Viewer.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
		if (PC->GetViewTarget() == this)
		{
			PC->SetViewTarget(PreviousView.IsValid() ? PreviousView.Get() : PC->GetPawn());
		}
		if (auto* HUD = Cast<ASibeliusHUD>(PC->GetHUD()))
		{
			if (bFullscreen) HUD->SetCinematicVideo(nullptr);
			HUD->ReleaseCinematic();
		}
	}
	bFullscreen = false;
	ShowBill();
	UE_LOG(LogForestCinema, Display, TEXT("Screening ended, controls restored"));
}

void AForestCinema::EndPlay(const EEndPlayReason::Type Reason)
{
	StopFilm();
	if (Viewer.IsValid()) DisableInput(Viewer.Get());
	Super::EndPlay(Reason);
}
