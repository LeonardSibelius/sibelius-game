// ProgressionSubsystem.h
//
// FUN-1 (docs/FUN_PLAN.md Steps 1+2) — the live owner of FProgressionState:
// which power verbs are earned and how much Sauce the player holds. A
// GameInstance subsystem so it survives level travel (the same reason
// USibeliusProgressSubsystem exists) — but unlike that session-only flag bag,
// this state PERSISTS to its own save slot, autosaved after every mutation.
//
// Not to be confused with USibeliusProgressSubsystem (SIB-43): that one is
// session-only clue-chain flags by design. This one is the player's earned
// progression — powers + wallet — and is the single runtime writer of the
// "Progression" slot.
//
// Game logic emits, UI listens: mutations broadcast OnPowerUnlocked /
// OnSauceChanged; the HUD and future ceremony widgets subscribe.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ProgressionTypes.h"
#include "ProgressionSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnSauceChanged, int32 /*NewTotal*/, int32 /*Delta*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPowerUnlocked, EPowerVerb);
struct FChallengeTier;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnChallengeCleared, const FChallengeTier&);

UCLASS()
class SIBELIUSGAME_API UProgressionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// The save slot this subsystem owns. Nothing else writes it.
	static const FString SlotName;

	// Null-safe fetch from any world-context object (actor, component, widget).
	static UProgressionSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// --- Powers ---
	bool IsUnlocked(EPowerVerb Verb) const { return State.IsUnlocked(Verb); }
	int32 NumUnlocked() const { return State.NumUnlocked(); }

	// True only when newly unlocked; saves + broadcasts on change.
	bool UnlockPower(EPowerVerb Verb);
	void UnlockAllPowers();

	// --- Sauce ---
	int32 GetSauce() const { return State.Sauce; }
	void GrantSauce(int32 Amount);           // <= 0 ignored; saves + broadcasts
	bool TrySpendSauce(int32 Amount);        // false (no change) if short; saves + broadcasts

	// --- One-time grants (shrines, chapter-end rewards) ---
	bool HasClaimedGrant(FName GrantKey) const { return State.HasClaimed(GrantKey); }

	/* GENERATED OBJECTS THAT OUTLIVE THE LEVEL. See FGeneratedSiteRecord for why these
	   exist at all. Both of these SAVE, because the moment worth surviving is the one
	   where he walks out of the level - and that is not a moment we get told about. */
	void RememberGeneratedSite(FName LevelName, FName EntryId,
		const FTransform& Transform, const FGuid& ObjectId, const FString& Prompt = FString());
	void ForgetGeneratedSite(const FGuid& ObjectId);

	/* Write back the states of many remembered objects at once, saving ONCE if anything
	   changed. Called as the level tears down, which is why it is a batch: branch work
	   moves a lot of states at a time and a save per change would be absurd. */
	void UpdateGeneratedSiteStates(const TMap<FGuid, uint8>& States);

	/** Everything recorded for one level, in the order it was built. */
	TArray<FGeneratedSiteRecord> GeneratedSitesForLevel(FName LevelName) const;
	void RememberLuna(bool bLamp);
	bool ClaimOneTimeGrant(FName GrantKey);  // claim-and-save; false if already claimed

	// --- Purchases (FUN-3, the cauldron shop) ---
	int32 GetPurchaseCount(FName OfferKey) const { return State.GetPurchaseCount(OfferKey); }
	void RecordPurchase(FName OfferKey);     // saves; the shop applies the effect

	// --- Lifetime stats (APPEAL-5, the RECORDS tab) ---
	// Keys live in SibeliusStats:: — every bump site spells them from there.
	// GrantSauce bumps SauceEarned itself, so earn sites never double-book.
	// --- The dance he chose for each agent (her F menu) ---
	FName GetAgentDance(FName Agent) const { const FName* Dance = State.AgentDances.Find(Agent); return Dance ? *Dance : NAME_None; }
	void SetAgentDance(FName Agent, FName Dance);   // saves on change

	int32 GetStat(FName Key) const { return State.GetStat(Key); }
	void BumpStat(FName Key, int32 Delta = 1);   // saves on change
	void RaiseStat(FName Key, int32 Value);      // record semantics; saves only on a new record
	void LowerStat(FName Key, int32 Value);      // "fewest" record (strokes); saves only on a new record

	/* THE AGENTS' CHALLENGES (ChallengeTypes.h). Every record above that changes asks this
	   whether a challenge tier is now met; a newly met tier is claimed once, pays its sauce,
	   and is announced (the HUD's banner; phase 2, a Steam achievement). On load it runs
	   quietly, so a record set before the challenges existed is paid without a parade. */
	void EvaluateChallenges(bool bAnnounce);
	FOnChallengeCleared OnChallengeCleared;

	// Read-only view of the pure state (FSauceShop::BuildOffers takes the state
	// directly so the catalog logic stays headless-testable).
	const FProgressionState& GetStateForRead() const { return State; }

	// --- The technician's par sheet (docs/PAR_SHEET_PANEL.md step 4) ---
	// Saves immediately: the player has just done real design work, and losing it to a
	// crash or a quit would sting far more than the write costs.
	void SaveSlotDials(float PaysMultiplier, int32 WildCount, float JackpotPay, int32 BonusCount);
	void ClearSlotDials();   // Revert to factory — forget the edit entirely

	// --- The floor report's hard meters (docs/FLOOR_REPORT.md step 2) ---
	/**
	 * Fold a stretch of play into the lifetime meters.
	 *
	 * Takes a DELTA — USlotGameModel::TakePendingMeters() — so every end point (leaving
	 * the machine, changing par) can call it without double-counting. An empty delta
	 * writes nothing: walking up to a machine and away again is no reason to touch disk.
	 *
	 * There is deliberately no matching clear. Locked decision 2: hard meters are hard.
	 */
	void CommitSlotMeters(const FSlotMeters& Delta);

	// Dev: wipe to a fresh state and delete the slot (exec'd from the character).
	void ResetProgression();

	FOnSauceChanged OnSauceChanged;
	FOnPowerUnlocked OnPowerUnlocked;

private:
	FProgressionState State;

	bool SaveNow();
};
