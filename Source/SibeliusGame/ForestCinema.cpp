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
#include "Misc/FileHelper.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "TimerManager.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogForestCinema, Log, All);

namespace
{
	constexpr float DisplayWidth = 1280.f;
	constexpr float DisplayHeight = 720.f;
	const FLinearColor CinemaInk(.004f, .011f, .025f);
	const FLinearColor CinemaGold(.91f, .42f, .065f);

	FString FeaturePath(const FString& File)
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies") / File);
	}

	const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	TSharedRef<SWidget> Label(const FString& Text, int32 Size, FLinearColor Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Text))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).ColorAndOpacity(Color);
	}

	TSharedRef<SWidget> FitTitle(const FString& Text, int32 Size, FLinearColor Color)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[Label(Text, Size, Color)];
	}

	// Crop only poster art to the frame. The movie itself always fits inside the screen.
	TSharedRef<SWidget> Poster(const FSlateBrush* Art)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFill).Clipping(EWidgetClipping::ClipToBounds)
			[SNew(SImage).Image(Art)];
	}

	TSharedRef<SWidget> StreetBill(const FSlateBrush* Art, const FString& Title, const FString& Runtime)
	{
		return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(CinemaInk).Padding(0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(544)[Poster(Art)]
			+ SVerticalBox::Slot().FillHeight(104).Padding(32, 4, 32, 0)
			[FitTitle(Title.ToUpper(), 65, FLinearColor::White)]
			+ SVerticalBox::Slot().FillHeight(72).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[Label(TEXT("NOW SHOWING     •     ") + Runtime, 32, CinemaGold)]
		];
	}

	TSharedRef<SWidget> MovieCard(const FSlateBrush* Art, const FString& Title, const FString& Runtime, bool bSelected)
	{
		const FLinearColor Frame = bSelected ? CinemaGold : FLinearColor(.013f, .032f, .057f);
		return SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Frame).Padding(8.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[Poster(Art)]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
				[
					SNew(SBorder).Visibility(bSelected ? EVisibility::Visible : EVisibility::Collapsed)
					.BorderImage(WhiteBrush()).BorderBackgroundColor(CinemaGold).Padding(FMargin(16, 6))
					[Label(TEXT("SELECTED"), 25, CinemaInk)]
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(14)
				[
					SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(CinemaInk).Padding(FMargin(15,5))
					[Label(Runtime, 25, FLinearColor::White)]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(14, 0, 14, 0)
			[
				SNew(SBox).HeightOverride(100.f)
				[FitTitle(Title, 46, bSelected ? CinemaInk : FLinearColor::White)]
			]
		];
	}

	TSharedRef<SWidget> MenuHeading(const FString& Heading)
	{
		auto Rule = []() {
			return SNew(SBox).HeightOverride(3.f)
				[SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(CinemaGold)];
		};
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().VAlign(VAlign_Center)[Rule()]
			+ SHorizontalBox::Slot().AutoWidth().Padding(30,0).VAlign(VAlign_Center)
			[Label(Heading, 43, CinemaGold)]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center)[Rule()];
	}
}

bool UForestCinemaSubsystem::IsBrowsing(const UWorld* World)
{
	const auto* Theatre = World ? World->GetSubsystem<UForestCinemaSubsystem>() : nullptr;
	return Theatre && Theatre->Cinema.IsValid() && Theatre->Cinema->IsBrowsing();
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
	Display->SetRelativeScale3D(FVector(Width / DisplayWidth));
	Display->SetWidgetSpace(EWidgetSpace::World);
	Display->SetDrawSize(FVector2D(DisplayWidth,DisplayHeight));
	Display->SetBlendMode(EWidgetBlendMode::Opaque);
	Display->SetWindowFocusable(false);
	Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Display->SetGenerateOverlapEvents(false);
	Display->SetCastShadow(false);
	Display->SetManuallyRedraw(true);
	Display->RegisterComponent();
	return Display;
}

void AForestCinema::LoadProgramme()
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *FeaturePath(TEXT("Programme.txt"))))
	{
		UE_LOG(LogForestCinema, Warning, TEXT("Missing Movies/Programme.txt"));
		return;
	}
	for (FString& Line : Lines)
	{
		Line.TrimStartAndEndInline();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
		TArray<FString> Fields;
		Line.ParseIntoArray(Fields, TEXT("|"), false);
		for (FString& Field : Fields) Field.TrimStartAndEndInline();
		if (Fields.Num() != 3 || Fields[0].IsEmpty() || Fields[1].IsEmpty() || Fields[2].IsEmpty()
			|| !FPaths::ValidatePath(Fields[0]) || Fields[0].Contains(TEXT("/")) || Fields[0].Contains(TEXT("\\"))
			|| Fields[0].Contains(TEXT(":")) || !FPaths::FileExists(FeaturePath(Fields[0] + TEXT(".mp4"))))
		{
			UE_LOG(LogForestCinema, Warning, TEXT("Skipping invalid or missing programme entry: %s"), *Line);
			continue;
		}
		Programme.Add(FMovieEntry{Fields[0], Fields[1], Fields[2]});
	}
}

void AForestCinema::LoadPoster(int32 Index, FSlateBrush& Brush)
{
	const FString File = FeaturePath(Programme[Index].Stem + TEXT(".jpg"));
	UTexture2D* Image = FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
	if (Image)
	{
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.SetResourceObject(Image);
		Brush.SetImageSize(FVector2D(Image->GetSizeX(), Image->GetSizeY()));
	}
	else
	{
		UE_LOG(LogForestCinema, Warning, TEXT("No poster for %s"), *File);
		Brush = *WhiteBrush();
		Brush.TintColor = FLinearColor(.02f, .045f, .09f);
	}
}

void AForestCinema::BeginPlay()
{
	Super::BeginPlay();
	LoadProgramme();
	if (Programme.IsEmpty()) return;
	LoadPoster(0, Still);
	// The first film stays on the street when someone changes selections inside.
	for (float Side : {410.f, -402.f})
	{
		MakeDisplay(FVector(-1574,Side,-116), 212.f)->SetSlateWidget(
			StreetBill(&Still, Programme[0].Title, Programme[0].Runtime));
	}
	Screen = MakeDisplay(FVector(520,0,0), 524.f);
	ShowMenu();
}

void AForestCinema::ShowMenu()
{
	// Only retain the cover and one page of art, regardless of catalogue size.
	const int32 Count = Programme.Num();
	const int32 First = FMath::Min((Selected / 2) * 2, FMath::Max(0, Count - 2));
	const TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	for (int32 Index = First; Index < FMath::Min(First + 2, Count); ++Index)
	{
		FSlateBrush& Art = PageArt[Index - First];
		if (First != LoadedPage)
		{
			if (Index == 0) Art = Still;
			else LoadPoster(Index, Art);
		}
		const FMovieEntry& Movie = Programme[Index];
		Cards->AddSlot().FillWidth(1).Padding(Count == 1 ? 290.f : 14.f, 0.f)
			[MovieCard(&Art, Movie.Title, Movie.Runtime, Index == Selected)];
	}
	LoadedPage = First;
	const FString Heading = Count > 2
		? FString::Printf(TEXT("NOW SHOWING     %d / %d"), Selected + 1, Count)
		: TEXT("N O W   S H O W I N G");
	Screen->SetManuallyRedraw(true);
	Screen->SetSlateWidget(
		SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(CinemaInk).Padding(FMargin(32,0))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(130).Padding(16,0)[MenuHeading(Heading)]
			+ SVerticalBox::Slot().FillHeight(442)[Cards]
			+ SVerticalBox::Slot().FillHeight(148).Padding(22,0)
			[FitTitle(Count == 1
				? TEXT("E / X   Play or leave      •      F / Y   Full screen")
				: TEXT("Arrows / D-pad   Choose      •      E / X   Play or leave      •      F / Y   Full screen"),
				30, FLinearColor::White)]
		]);
	Screen->RequestRenderUpdate();
	UE_LOG(LogForestCinema, Display, TEXT("Programme %d/%d: %s"), Selected + 1, Count, *Programme[Selected].Title);
}

void AForestCinema::ChangeSelection(int32 Step)
{
	if (!bInRoom || bShowing || Programme.Num() < 2) return;
	Selected = (Selected + Programme.Num() + Step) % Programme.Num();
	ShowMenu();
}

void AForestCinema::PreviousMovie() { ChangeSelection(-1); }
void AForestCinema::NextMovie() { ChangeSelection(1); }

void AForestCinema::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Programme.IsEmpty()) return;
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
				for (const FKey& Key : {EKeys::Left, EKeys::Gamepad_DPad_Left})
					InputComponent->BindKey(Key, IE_Pressed, this, &AForestCinema::PreviousMovie);
				for (const FKey& Key : {EKeys::Right, EKeys::Gamepad_DPad_Right})
					InputComponent->BindKey(Key, IE_Pressed, this, &AForestCinema::NextMovie);
				InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AForestCinema::ToggleFilm);
				InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &AForestCinema::ToggleFullscreen);
				InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AForestCinema::ToggleFilm);
				InputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AForestCinema::ToggleFilm);
				InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AForestCinema::ToggleFullscreen);
			}
		}
	}
	if (bShowing && !bLoggedFrame && Film && Film->GetSurfaceWidth() >= 640 && Player->GetTime().GetTotalSeconds() > .2)
	{
		bLoggedFrame = true;
		// Wait for the current movie's decoded dimensions, not the previous screening's texture.
		const FVector2D Size(Film->GetSurfaceWidth(), Film->GetSurfaceHeight());
		Screen->SetSlateWidget(
			SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor::Black).Padding(0.f)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[SNew(SImage).Image(&Projection).DesiredSizeOverride(Size)]
			]);
		const float Duration = static_cast<float>(Player->GetDuration().GetTotalSeconds());
		const float Timeout = Duration > 0.f ? Duration + 10.f : 190.f;
		GetWorldTimerManager().SetTimer(Deadline, this, &AForestCinema::StopFilm, Timeout, false);
		if (ASibeliusHUD* HUD = Cast<ASibeliusHUD>(PC->GetHUD())) HUD->HoldCinematic(Timeout + 5.f);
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
	if (HUD) HUD->HoldCinematic(17.f);
	Screen->SetManuallyRedraw(false);
	Screen->SetSlateWidget(SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(FLinearColor::Black));
	GetWorldTimerManager().SetTimer(Deadline, this, &AForestCinema::ProjectorTimeout, 12.f, false);
	const FString File = FeaturePath(Programme[Selected].Stem + TEXT(".mp4"));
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
	UE_LOG(LogForestCinema, Display, TEXT("Playing %s (%.2f s)"), *Programme[Selected].Title, Player->GetDuration().GetTotalSeconds());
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
	if (Viewer.IsValid()) ASibeliusHUD::Toast(Viewer.Get(),FString::Printf(TEXT("The projector could not open %s."), *Programme[Selected].Title),4.f);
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
	ShowMenu();
	UE_LOG(LogForestCinema, Display, TEXT("Screening ended, controls restored"));
}

void AForestCinema::EndPlay(const EEndPlayReason::Type Reason)
{
	StopFilm();
	if (Viewer.IsValid()) DisableInput(Viewer.Get());
	Super::EndPlay(Reason);
}
