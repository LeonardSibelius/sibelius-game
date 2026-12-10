// GameMenuWidget.cpp — the Tab game menu (FUN-8). See header.

#include "GameMenuWidget.h"
#include "ProgressionSubsystem.h"
#include "SibeliusControls.h"          // the ONE control list   // IsCityOpen - the [>] row asks the key itself
#include "InventoryComponent.h"
#include "CompileTypes.h"
#include "GenerateComponent.h"
#include "NpcCouncilSession.h"         // the COUNCIL button, and whether to show it
#include "ChatEasterEggs.h"            // FOUND, on RECORDS
#include "SibeliusGameCharacter.h"     // OpenCouncil
#include "ForestHouseEntrance.h"       // FOREST: the level, and the doorstep to arrive on
#include "TravelTransitionSubsystem.h"
#include "GraphicsAutoDetectSubsystem.h"   // GRAPHICS: AUTO-DETECT
#include "ChallengeTypes.h"                // CHALLENGES
#include "Widgets/Layout/SScrollBox.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"

namespace GameMenuNS
{
	const FLinearColor Heading(0.55f, 0.85f, 1.0f);
	const FLinearColor SauceGreen(0.4f, 1.0f, 0.5f);
	const FLinearColor Body(0.9f, 0.9f, 0.9f);
	const FLinearColor Dim(0.45f, 0.45f, 0.45f);

	FSlateFontInfo Font(const char* Style, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Style, Size);
	}
}

TSharedRef<SWidget> UGameMenuWidget::RebuildWidget()
{
	using namespace GameMenuNS;

	auto TabButton = [this](const FText& Label, ETab Tab) -> TSharedRef<SWidget>
	{
		// 16 across, not 22: five tabs and the COUNCIL button have to share 860 pixels.
		return SNew(SButton)
			.ContentPadding(FMargin(16.0f, 8.0f))
			.OnClicked_Lambda([this, Tab]() { SetTab(Tab); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(Font("Bold", 20))
				.ColorAndOpacity_Lambda([this, Tab]() { return ActiveTab == Tab ? SauceGreen : Dim; })
			];
	};

	SAssignNew(ContentBox, SVerticalBox);

	// Walt's readability report: SBorder's default brush is translucent, so the
	// tint barely darkened the scene. WhiteBrush is solid — the tint becomes the
	// actual panel color.
	return SNew(SBorder)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f))
		[
			SNew(SBorder)
			.Padding(30.0f)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.05f, 0.94f))
			[
				SNew(SBox)
				.WidthOverride(860.0f)
				.MinDesiredHeight(560.0f)
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
					[
						SNew(STextBlock)
						.Text(NSLOCTEXT("Sibelius", "MenuTitle", "LEONARD SIBELIUS"))
						.Font(Font("Bold", 30))
						.ColorAndOpacity(Heading)
					]

					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[ TabButton(NSLOCTEXT("Sibelius", "MenuTabStatus", "STATUS"), ETab::Status) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0)
						[ TabButton(NSLOCTEXT("Sibelius", "MenuTabRecords", "RECORDS"), ETab::Records) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0)
						[ TabButton(NSLOCTEXT("Sibelius", "MenuTabControls", "CONTROLS"), ETab::Controls) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0)
						[ TabButton(NSLOCTEXT("Sibelius", "MenuTabGraphics", "GRAPHICS"), ETab::Graphics) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0)
						[ TabButton(NSLOCTEXT("Sibelius", "MenuTabChallenges", "CHALLENGES"), ETab::Challenges) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f)
						[ SNullWidget::NullWidget ]
						/* FOREST (Walt, 2026-12-10: "some universal key to get back to the forest from
						   any future sub-game"): the Home key, as a button, for whoever never reads the
						   controls. Not a tab - it leaves - so it sits on the right; hidden in the forest. */
						+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
						[
							SNew(SButton)
							.ContentPadding(FMargin(22.0f, 8.0f))
							.Visibility_Lambda([this]()
							{
								return AForestHouseEntrance::IsForest(GetWorld()) ? EVisibility::Collapsed : EVisibility::Visible;
							})
							.ToolTipText(NSLOCTEXT("Sibelius", "MenuForestTip", "Back to the forest, out of the house's front door. [Home] does it from anywhere."))
							.OnClicked_Lambda([this]()
							{
								CloseMenu();
								UTravelTransitionSubsystem::Travel(this, AForestHouseEntrance::ForestLevel, AForestHouseEntrance::ArrivalTag);
								return FReply::Handled();
							})
							[
								SNew(STextBlock)
								.Text(NSLOCTEXT("Sibelius", "MenuForest", "FOREST"))
								.Font(Font("Bold", 20))
								.ColorAndOpacity(Heading)
							]
						]
						/* THE COUNCIL is not a tab: it leaves the menu for the meeting panel, so it
						   sits apart on the right. Collapsed wherever chat is off — Shipping, and
						   any build with no chat service — so the Steam build shows no AI door. */
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton)
							.ContentPadding(FMargin(22.0f, 8.0f))
							// A lambda, not a value: the menu widget is built once and reused, and
							// sib.Chat.Enable can change between openings.
							.Visibility_Lambda([]()
							{
								return UNpcCouncilSession::IsAvailable() ? EVisibility::Visible : EVisibility::Collapsed;
							})
							.ToolTipText(NSLOCTEXT("Sibelius", "MenuCouncilTip",
								"Talk to Kaia, Isla, Aisling, Nyra and Elise at once."))
							.OnClicked_Lambda([this]()
							{
								if (ASibeliusGameCharacter* Leonard = Cast<ASibeliusGameCharacter>(GetOwningPlayerPawn()))
								{
									Leonard->OpenCouncil();
								}
								return FReply::Handled();
							})
							[
								SNew(STextBlock)
								.Text(NSLOCTEXT("Sibelius", "MenuCouncil", "COUNCIL"))
								.Font(Font("Bold", 20))
								.ColorAndOpacity(Heading)
							]
						]
					]

					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						ContentBox.ToSharedRef()
					]

					+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
					[
						SNew(STextBlock)
						.Text(NSLOCTEXT("Sibelius", "MenuFooter", "[M] or [Esc] to close"))
						.Font(Font("Regular", 15))
						.ColorAndOpacity(Dim)
					]
				]
			]
		];
}

void UGameMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshContent();   // the Slate tree exists now — fill the active tab
}

void UGameMenuWidget::SetTab(ETab NewTab)
{
	ActiveTab = NewTab;
	RefreshContent();
}

void UGameMenuWidget::RefreshContent()
{
	if (!ContentBox.IsValid())
	{
		return;
	}
	ContentBox->ClearChildren();

	switch (ActiveTab)
	{
	case ETab::Status:   BuildStatusTab(ContentBox.ToSharedRef());   break;
	case ETab::Records:  BuildRecordsTab(ContentBox.ToSharedRef());  break;
	case ETab::Controls: BuildControlsTab(ContentBox.ToSharedRef()); break;
	case ETab::Graphics: BuildGraphicsTab(ContentBox.ToSharedRef()); break;
	case ETab::Challenges: BuildChallengesTab(ContentBox.ToSharedRef()); break;
	}
}

void UGameMenuWidget::BuildStatusTab(TSharedRef<SVerticalBox> Box)
{
	using namespace GameMenuNS;

	auto Row = [&Box](const FString& Text, const FLinearColor& Color, int32 Size = 18, const char* Style = "Regular")
	{
		Box->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(Font(Style, Size))
			.ColorAndOpacity(Color)
			.AutoWrapText(true)   // long explainer lines wrap instead of clipping
		];
	};

	const UProgressionSubsystem* Progression = UProgressionSubsystem::Get(this);
	APawn* Pawn = GetOwningPlayerPawn();

	Row(FString::Printf(TEXT("SAUCE   %d"), Progression ? Progression->GetSauce() : 0), SauceGreen, 26, "Bold");
	// "Risk it: the Carousel of Fates" removed 2026-09-23 — the Carousel was cut with the
	// library on 2026-09-06 (Config/DefaultGame.ini) and nothing else wagers sauce.
	Row(TEXT("Earn it: books, Refusers fought, chapters, the temple fountain. Spend it: the kitchen cauldron."), Dim, 14);

	Row(TEXT(""), Body);
	Row(TEXT("POWERS"), Heading, 20, "Bold");
	for (uint8 i = 0; i < static_cast<uint8>(EPowerVerb::Count); ++i)
	{
		const EPowerVerb Verb = static_cast<EPowerVerb>(i);
		const bool bOwned = Progression && Progression->IsUnlocked(Verb);
		Row(FString::Printf(TEXT("  %s  %s"), bOwned ? TEXT("◆") : TEXT("◇"), *PowerVerbDisplayName(Verb)),
			bOwned ? Body : Dim, 18, bOwned ? "Bold" : "Regular");
	}

	Row(TEXT(""), Body);
	Row(TEXT("INVENTORY"), Heading, 20, "Bold");
	if (UInventoryComponent* Inv = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr)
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
				Row(FString::Printf(TEXT("  %s: %d"), *Name,
					Inv->GetCount(static_cast<EResourceType>(ResEnum->GetValueByIndex(i)))), Body);
			}
		}
	}

	if (const UGenerateComponent* Gen = Pawn ? Pawn->FindComponentByClass<UGenerateComponent>() : nullptr)
	{
		const UProgressionSubsystem* P = Progression;
		if (P && P->IsUnlocked(EPowerVerb::Generate))
		{
			Row(FString::Printf(TEXT("  Generate: %d sauce a film"), UGenerateComponent::SaucePerCost), Body);
		}
	}
}

void UGameMenuWidget::BuildRecordsTab(TSharedRef<SVerticalBox> Box)
{
	using namespace GameMenuNS;

	const UProgressionSubsystem* P = UProgressionSubsystem::Get(this);
	auto Stat = [P](FName Key) { return P ? P->GetStat(Key) : 0; };

	// Label + right-sized number column, same shape as the CONTROLS rows.
	auto Row = [&Box](const FString& Label, const FString& Value, const FLinearColor& Color)
	{
		Box->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(150.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(Value))
					.Font(Font("Bold", 20))
					.ColorAndOpacity(Color)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(Font("Regular", 18))
				.ColorAndOpacity(Body)
			]
		];
	};
	auto Section = [&Box](const FText& Title)
	{
		Box->AddSlot().AutoHeight().Padding(0, 12, 0, 4)
		[
			SNew(STextBlock)
			.Text(Title)
			.Font(Font("Bold", 20))
			.ColorAndOpacity(Heading)
		];
	};

	Section(NSLOCTEXT("Sibelius", "RecLife", "A LIFE IN NUMBERS"));
	// The stat KEY stays RefusersSlapped — it is written into every save. Only the label changes.
	Row(TEXT("Refusers fought"),   FString::FromInt(Stat(SibeliusStats::RefusersSlapped)), SauceGreen);
	Row(TEXT("sauce earned, lifetime (the wallet is on STATUS)"),
		FString::FromInt(Stat(SibeliusStats::SauceEarned)), SauceGreen);
	Row(TEXT("books collected"),    FString::FromInt(Stat(SibeliusStats::BooksCollected)), Body);
	// ("curios found" removed with the forest cut — never show a counter the
	// player cannot raise. The stat key survives for a future curio revival.)
	Row(TEXT("chapters completed"), FString::FromInt(Stat(SibeliusStats::ChaptersCompleted)), Body);

	// (THE CAROUSEL OF FATES section removed 2026-09-23, the curios rule again: the Carousel
	// was cut with the library on 2026-09-06, so its four counters could only ever read 0.
	// The Carousel* stat keys stay in SibeliusStats and in every save; restoring the library
	// is uncommenting one MapsToCook line, and this section would come back with it.)

	/* The toll, on the page where every other lifetime number already lives. Reads the
	   slot meters rather than a LifetimeStats key, because the meters are the authority
	   and a mirrored stat would be a second number free to disagree with the first. */
	{
		const FProgressionState& St = P ? P->GetStateForRead() : FProgressionState();
		Section(NSLOCTEXT("Sibelius", "RecArchitects", "THE ARCHITECTS"));
		Row(TEXT("credits the cathedral machine has paid out"),
			FString::Printf(TEXT("%lld"), St.BattleCreditsPaid()), Body);
		Row(St.IsBattleQualified()
				? TEXT("the toll is paid - the field is waiting")
				: TEXT("still owed before Mrs. Hall's army will have you"),
			St.IsBattleQualified()
				? FString(TEXT("PAID"))
				: FString::Printf(TEXT("%lld"),
					FProgressionState::BattleQualifyingCoinOut - St.BattleCreditsPaid()),
			St.IsBattleQualified() ? SauceGreen : Body);
	}

	/* FOUND - the chat's Easter eggs (ChatEasterEggs.h). The section only appears once one
	   is found, and lists only what was found: a row for an egg nobody has discovered would
	   be the spoiler, and a counter the player cannot see how to raise (the curios rule). */
	if (P)
	{
		const bool bLedger = P->HasClaimedGrant(ChatEasterEggs::PigeonLedger);
		const bool bNamed = P->HasClaimedGrant(ChatEasterEggs::NotProgrammer);
		const bool bStocked = P->HasClaimedGrant(ChatEasterEggs::FinallyInStock);
		const bool bFolded = P->HasClaimedGrant(ChatEasterEggs::FoldEarly);
		const bool bPoetry = P->HasClaimedGrant(ChatEasterEggs::MemoPoetry);
		if (bLedger || bNamed || bStocked || bFolded || bPoetry)
		{
			Section(NSLOCTEXT("Sibelius", "RecFound", "FOUND"));
			if (bLedger)
			{
				Row(TEXT("The Pigeon Ledger - it is in your Journal"), FString(TEXT("YES")), SauceGreen);
			}
			if (bFolded)
			{
				Row(TEXT("Hands folded before dealing"), FString(TEXT("1")), SauceGreen);
			}
			if (bPoetry)
			{
				Row(TEXT("The Memo Poetry Reading - it is in your Journal"), FString(TEXT("YES")), SauceGreen);
			}
			if (bStocked)
			{
				Row(TEXT("Things Aisling found"), FString(TEXT("1")), SauceGreen);
			}
			if (bNamed)
			{
				Row(TEXT("Named yourself: Leonard, not Programmer"), FString(TEXT("YES")), SauceGreen);
			}
		}
	}

	Box->AddSlot().AutoHeight().Padding(0, 14, 0, 0)
	[
		SNew(STextBlock)
		.Text(NSLOCTEXT("Sibelius", "RecFooter", "These survive everything except [N N] New Game."))
		.Font(Font("Regular", 14))
		.ColorAndOpacity(Dim)
	];
}

void UGameMenuWidget::BuildControlsTab(TSharedRef<SVerticalBox> Box)
{
	using namespace GameMenuNS;

	// THE LIST LIVES IN SibeliusControls, not here. There used to be a second copy of
	// these facts in Content/Journal/HOW_TO_PLAY.md and the two had drifted in both
	// directions. This screen is now a VIEW of that list - the view that can grey out
	// what has not been earned, which is the thing prose could never do.
	const TArray<SibeliusControls::FControlRow> Rows = SibeliusControls::BuildRows(this);

	for (const SibeliusControls::FControlRow& R : Rows)
	{
		Box->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(230.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(R.Keys))
					.Font(Font("Bold", 18))
					.ColorAndOpacity(R.bShown ? Heading : Dim)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(R.bShown ? R.Action : R.Locked))
				.Font(Font("Regular", 18))
				.ColorAndOpacity(R.bShown ? Body : Dim)
			]
		];
	}
}

/* GRAPHICS (2.5.3). The first Steam review: "It would be fine if I could lower the shadows,
   lighting, and turn off any unnecessary effects, but there is no list of settings to mess
   with." This is that list, in the words the reviewer used.

   EVERY PRESS APPLIES AT ONCE AND IS SAVED - no Apply button to forget. Non-resolution
   settings only: the window and its resolution are never touched from here, so a click can
   never blank the screen or throw the game out of fullscreen.

   THE HIGHLIGHT IS READ LIVE from UGameUserSettings (a lambda per button), so the row lights
   whichever level is really in force - after AUTO-DETECT, after the overall row moved all the
   groups, and when OVERALL itself reads -1 because the groups are mixed (nothing lit there). */
void UGameMenuWidget::BuildGraphicsTab(TSharedRef<SVerticalBox> Box)
{
	using namespace GameMenuNS;

	if (!UGameUserSettings::GetGameUserSettings())
	{
		Box->AddSlot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(NSLOCTEXT("Sibelius", "GfxNone", "Graphics settings are not available here."))
			.Font(Font("Regular", 18))
			.ColorAndOpacity(Body)
		];
		return;
	}

	auto Note = [&Box](const FText& Text, int32 Size = 15, float Top = 2.0f)
	{
		Box->AddSlot().AutoHeight().Padding(0, Top, 0, 2)
		[
			SNew(STextBlock)
			.Text(Text)
			.Font(Font("Regular", Size))
			.ColorAndOpacity(Dim)
			.AutoWrapText(true)
		];
	};

	// One row: a label and LOW / MEDIUM / HIGH / EPIC. Get and Set talk to the settings
	// object fresh every time rather than holding a pointer across the menu's lifetime.
	auto LevelRow = [&Box](const FText& Label, TFunction<int32(const UGameUserSettings&)> Get,
		TFunction<void(UGameUserSettings&, int32)> Set)
	{
		static const TCHAR* const LevelNames[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC") };

		TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		for (int32 Level = 0; Level < 4; ++Level)
		{
			Buttons->AddSlot().AutoWidth().Padding(Level == 0 ? 0.0f : 8.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.ContentPadding(FMargin(14.0f, 5.0f))
				.OnClicked_Lambda([Set, Level]()
				{
					if (UGameUserSettings* S = UGameUserSettings::GetGameUserSettings())
					{
						Set(*S, Level);
						S->ApplyNonResolutionSettings();
						S->SaveSettings();
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(FText::FromString(LevelNames[Level]))
					.Font(Font("Bold", 16))
					.ColorAndOpacity_Lambda([Get, Level]()
					{
						const UGameUserSettings* S = UGameUserSettings::GetGameUserSettings();
						return (S && Get(*S) == Level) ? SauceGreen : Dim;
					})
				]
			];
		}

		Box->AddSlot().AutoHeight().Padding(0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(200.0f)
				[
					SNew(STextBlock)
					.Text(Label)
					.Font(Font("Bold", 18))
					.ColorAndOpacity(Heading)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Buttons
			]
		];
	};

	Note(NSLOCTEXT("Sibelius", "GfxIntro",
		"The game chose these for your computer the first time it started. If it runs slowly, "
		"pick something lower - every change takes effect at once and is saved."), 16, 0.0f);

	LevelRow(NSLOCTEXT("Sibelius", "GfxOverall", "OVERALL"),
		[](const UGameUserSettings& S) { return S.GetOverallScalabilityLevel(); },
		[](UGameUserSettings& S, int32 L) { S.SetOverallScalabilityLevel(L); });
	Note(NSLOCTEXT("Sibelius", "GfxOverallNote", "Sets everything below at once. Nothing lit here means the rows below are mixed."), 14);

	LevelRow(NSLOCTEXT("Sibelius", "GfxShadows", "SHADOWS"),
		[](const UGameUserSettings& S) { return S.GetShadowQuality(); },
		[](UGameUserSettings& S, int32 L) { S.SetShadowQuality(L); });
	LevelRow(NSLOCTEXT("Sibelius", "GfxLighting", "LIGHTING"),
		[](const UGameUserSettings& S) { return S.GetGlobalIlluminationQuality(); },
		[](UGameUserSettings& S, int32 L) { S.SetGlobalIlluminationQuality(L); });
	Note(NSLOCTEXT("Sibelius", "GfxLightingNote",
		"LOW and MEDIUM turn off the light that bounces around a room: much faster, but rooms look flatter and darker."), 14);
	LevelRow(NSLOCTEXT("Sibelius", "GfxReflections", "REFLECTIONS"),
		[](const UGameUserSettings& S) { return S.GetReflectionQuality(); },
		[](UGameUserSettings& S, int32 L) { S.SetReflectionQuality(L); });
	LevelRow(NSLOCTEXT("Sibelius", "GfxEffects", "EFFECTS"),
		[](const UGameUserSettings& S) { return S.GetVisualEffectQuality(); },
		[](UGameUserSettings& S, int32 L) { S.SetVisualEffectQuality(L); });

	Box->AddSlot().AutoHeight().Padding(0, 16, 0, 2)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton)
			.ContentPadding(FMargin(18.0f, 6.0f))
			.OnClicked_Lambda([]()
			{
				UGraphicsAutoDetectSubsystem::DetectAndApply();
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(NSLOCTEXT("Sibelius", "GfxAuto", "AUTO-DETECT"))
				.Font(Font("Bold", 16))
				.ColorAndOpacity(Heading)
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(14, 0, 0, 0)
		[
			SNew(STextBlock)
			.Text(NSLOCTEXT("Sibelius", "GfxAutoNote", "Measures this computer again and picks for it. The picture pauses for a moment."))
			.Font(Font("Regular", 14))
			.ColorAndOpacity(Dim)
			.AutoWrapText(true)
		]
	];
}

/* CHALLENGES (docs/AGENT_CHALLENGES_PLAN.md, phase 1). Every challenge, met or not, grouped by
   who sets it, with how close he is and where to go. For a new player it is also a map: every
   agent's home and every living-room game, in one list, which the opening never gives him. */
void UGameMenuWidget::BuildChallengesTab(TSharedRef<SVerticalBox> Box)
{
	using namespace GameMenuNS;

	const UProgressionSubsystem* P = UProgressionSubsystem::Get(this);
	const FProgressionState Empty;
	const FProgressionState& State = P ? P->GetStateForRead() : Empty;
	const TArray<FChallengeTier>& All = SibeliusChallenges::All();

	int32 Met = 0;
	for (const FChallengeTier& Tier : All)
	{
		Met += State.HasClaimed(SibeliusChallenges::ClaimKey(Tier)) ? 1 : 0;
	}

	Box->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		SNew(STextBlock)
		.Text(FText::FromString(FString::Printf(
			TEXT("%d of %d met.  Each one pays sauce once: Bronze 50, Silver 100, Gold 150, a house record 100."),
			Met, All.Num())))
		.Font(Font("Regular", 15))
		.ColorAndOpacity(Dim)
		.AutoWrapText(true)
	];

	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	const TCHAR* LastWho = nullptr;
	const TCHAR* LastGame = nullptr;
	for (const FChallengeTier& Tier : All)
	{
		// A heading each time the agent or the game changes: "KAIA - LANTERN BURST", then where.
		if (!LastWho || FCString::Strcmp(LastWho, Tier.Who) != 0 || FCString::Strcmp(LastGame, Tier.Game) != 0)
		{
			LastWho = Tier.Who;
			LastGame = Tier.Game;
			const bool bHouse = FCString::Strcmp(Tier.Who, TEXT("House")) == 0;
			List->AddSlot().AutoHeight().Padding(0, 12, 0, 2)
			[
				SNew(STextBlock)
				.Text(FText::FromString(bHouse
					? FString::Printf(TEXT("HOUSE RECORD - %s"), *FString(Tier.Game).ToUpper())
					: FString::Printf(TEXT("%s - %s"), *FString(Tier.Who).ToUpper(), *FString(Tier.Game).ToUpper())))
				.Font(Font("Bold", 18))
				.ColorAndOpacity(Heading)
			];
			List->AddSlot().AutoHeight().Padding(0, 0, 0, 2)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Tier.Where))
				.Font(Font("Regular", 13))
				.ColorAndOpacity(Dim)
			];
		}

		const bool bMet = State.HasClaimed(SibeliusChallenges::ClaimKey(Tier));
		const FString Best = bMet ? FString() : SibeliusChallenges::BestText(State, Tier);
		List->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(130.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(FString::Printf(TEXT("%s %s"), bMet ? TEXT("◆") : TEXT("◇"),
						SibeliusChallenges::TierName(Tier.Tier))))
					.Font(Font("Bold", 16))
					.ColorAndOpacity(bMet ? SauceGreen : Body)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Best.IsEmpty() ? FString(Tier.Goal) : FString::Printf(TEXT("%s   (%s)"), Tier.Goal, *Best)))
				.Font(Font("Regular", 16))
				.ColorAndOpacity(bMet ? Dim : Body)
			]
		];
	}

	Box->AddSlot().AutoHeight()
	[
		SNew(SBox)
		.MaxDesiredHeight(500.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				List
			]
		]
	];
}

FReply UGameMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Tab
		|| InKeyEvent.GetKey() == EKeys::M)
	{
		CloseMenu();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UGameMenuWidget::CloseMenu()
{
	if (IsInViewport())
	{
		RemoveFromParent();
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}
