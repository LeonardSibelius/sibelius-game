// WrestlingMat.h
//
// THE WRESTLING MAT (Walt, 2026-11-13): "what i really want, agent wrestling matches, perhaps in
// AI City" - and then: "i actually don't want any hitting, just agents writhing around with each
// other." So: two of the five agents on a mat, on their knees to begin, grappling on the ground
// until one holds the other's shoulders down for a count of three. Best of three falls.
//
// NO ANIMATIONS. Nothing in the project, and nothing on Fab, shows two people struggling on a mat
// without strikes (the paired packs are throws and finishers). So each wrestler's body is physics
// - her MetaHuman's own ragdoll - with muscles (a UPhysicalAnimationComponent pulling every body
// toward a pose UGrapplePoseAnimInstance makes up from a few numbers) and a will: small pushes on
// her chest and hips toward what she is trying to do, and hands that grip the other's arms.
// Nobody animates the struggle; it is what happens when two bodies want opposite things.
//
// ONE SCRIPT FOR THE TWO OF THEM (Walt, 2026-11-13: "they look like they are having convulsions
// ... they should look like two women grappling in a wrestling match"). The first match gave each
// wrestler a mind of her own that changed several times a second and threw her at the other with
// pushes stronger than gravity: they met, bounced a metre apart through the air, and flew back in,
// every second and a half. Wrestling is the opposite - long slow strain, and now and then one
// decisive move. So the PAIR has a script (Direct), in beats that each last seconds:
//   the tie-up   - on their knees, collar and elbow, leaning in, one driving and the other giving
//                  ground, circling slowly, changing grips;
//   the shot     - the fresher one snaps the other down: forward onto her hands, then flat on her front;
//   the ground   - she sprawls on the other's shoulders; the one beneath works her knees up under her;
//   the ride     - turned over onto her back: shoulders down, and the referee counts;
//   the kick-out - a bridge, over onto her front and her knees under her, if she has it left - or
//                  the count reaches three;
//   the rise     - both back up to their knees, and the tie-up again.
// Each beat says where each wrestler's hips and chest should be and which way she faces, and she is
// CARRIED there (Carry): a damped spring to a target that itself moves smoothly, most of her weight
// taken for her - never a shove. The bodies are still physics, so the two still press, block and
// lean on each other; but nothing can throw anyone, every body is damped, and no limb can whip.
// Stamina decides who shoots, and whether the one beneath kicks out or is pinned.
//
// A SPORT, ON PURPOSE: a mat with a circle, a referee's count, a clock and falls. Two of the agents
// rolling on a floor reads as wrestling when there is a sport round it (the Steam point made to
// Walt the same day).
//
// The match lives on this actor and nothing else: AAICity spawns one on the landing pad that is
// not the premiere's, and strikes it before every flight, because the city turns under a flight
// and physics bodies would not turn with it. bAutoStart starts a match by itself (a test level).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "GrapplePoseAnimInstance.h"
#include "Math/RandomStream.h"
#include "WrestlingMat.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPhysicalAnimationComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;

UCLASS()
class SIBELIUSGAME_API AWrestlingMat : public AActor, public IInteractable
{
	GENERATED_BODY()

friend class UCrownArenaSubsystem;
public:
	AWrestlingMat();

	virtual void Tick(float DeltaSeconds) override;

	// IInteractable: [E] at the mat starts a match, or stops the one on.
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual FText GetInteractionPrompt_Implementation() const override;

	void StartBout();
	void StopBout();

	/** The next match begins by itself in this many seconds: the AI city's welcome. */
	void StartSoon(float Seconds) { AutoStartIn = FMath::Max(0.01f, Seconds); }
	bool IsBoutOn() const { return Phase != EPhase::Idle; }

	/** "Kaia vs Nyra": who wrestles next. */
	FString NextPairText() const;

	// --- components ---------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "Wrestling")
	TObjectPtr<USceneComponent> SceneRoot;

	/** The mat: a slab, its top MatThick above the actor's origin. */
	UPROPERTY(VisibleAnywhere, Category = "Wrestling")
	TObjectPtr<UStaticMeshComponent> Mat;

	/** The circle and the centre mark, in short straight pieces. */
	UPROPERTY(VisibleAnywhere, Category = "Wrestling")
	TObjectPtr<UInstancedStaticMeshComponent> Markings;

	/** Warm lamps on the wrestlers, so skin is skin under any sky (the premiere's lesson). */
	UPROPERTY(VisibleAnywhere, Category = "Wrestling")
	TArray<TObjectPtr<USpotLightComponent>> Lamps;

	/** "WRESTLING / COMING SOON", over the mat while bComingSoon. */
	UPROPERTY(VisibleAnywhere, Category = "Wrestling")
	TObjectPtr<class UTextRenderComponent> Sign;

	/** His shirt and shorts in his own bout: the Refuser's body has the skin under its outfit cut
	 *  away, so without them his arms ended at the sleeves and floated (Walt, 2026-12-05). */
	UPROPERTY(Transient)
	TObjectPtr<class USkeletalMeshComponent> HisOutfit;

	// The lab's close camera for the trailer (-WrestleCloseCam).
	TWeakObjectPtr<class ACameraActor> LabCam;
	FVector LabCamAt = FVector::ZeroVector;
	FVector LabCamLook = FVector::ZeroVector;
	float LabCamSide = 0.0f;
	float LabCamDist = 260.0f;

	// --- tuning -------------------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "Wrestling|Mat", meta = (ClampMin = "200"))
	float MatHalf = 450.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Mat", meta = (ClampMin = "100"))
	float CircleRadius = 350.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Mat", meta = (ClampMin = "1"))
	float MatThick = 8.0f;

	/** The lamps' light on the wrestlers, lux. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Mat", meta = (ClampMin = "0"))
	float LampLux = 12.0f;

	/** COMING SOON (Walt, 2026-11-14, after 2.7.0's matches read as fondling): no match - two agents
	    stand on the mat facing him and do a wrestler's gestures under a COMING SOON sign. The match
	    code stays, switched off, for the day it is redone. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Match")
	bool bComingSoon = true;

	/** THE MATCH, from the pack (2026-11-15): Walt bought RamsterZ's "Wrestler Finishers Volume 2"
	    after the physics matches read as convulsions and fondling. Its moves are hand-animated in
	    PAIRS, so two agents play the two halves together and grips land where they should; a third
	    agent referees the pins. No strikes. Takes precedence over Coming Soon. WrestlingMatch.cpp. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Match")
	bool bScriptedMatch = true;

	/** Start a match as soon as play begins, and the next when one ends (a test level). */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Match")
	bool bAutoStart = false;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Match", meta = (ClampMin = "10"))
	float BoutSeconds = 180.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Match", meta = (ClampMin = "1"))
	int32 FallsToWin = 2;

	/** Seconds between the referee's numbers. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Match", meta = (ClampMin = "0.2"))
	float CountSeconds = 0.85f;

	/** How close to the mat both shoulders must be for a pin, cm. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Match", meta = (ClampMin = "5"))
	float PinHeight = 32.0f;

	/** The muscles: how hard each body is pulled toward her pose, and how much that is damped. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float PoseStrength = 3000.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float PoseDamping = 200.0f;

	/** The will: how strongly a wrestler is carried into each move, scaled. 0 is two dolls in a heap. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float Drive = 1.0f;

	/** How firmly her hips and chest are carried to where the move puts them: the spring's rate,
	    1/s. It is critically damped, so higher is quicker and firmer, never bouncier. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "1", ClampMax = "20"))
	float Carry = 8.0f;

	/** Every body's drag, linear and angular (1/s), and the fastest any part of her may turn
	    (radians/s): what makes it strain rather than flail. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float LinearDrag = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float AngularDrag = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "1"))
	float MaxSpin = 9.0f;

	/** A HOLD (Walt, 2026-11-13: "they must grab each other"): a hand that touches the other
	    wrestler - her back, her arms, her waist, her legs - locks on with a physics joint, so the two
	    of them move as one tangle. How close counts as a touch, cm. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float GrabReach = 7.0f;

	/** The pull that tears a hold loose, in Unreal force units (kg cm/s^2). Her whole weight is
	    about 60,000: a hold survives the struggle and gives way to a real heave. */
	UPROPERTY(EditAnywhere, Category = "Wrestling|Bodies", meta = (ClampMin = "0"))
	float HoldBreak = 70000.0f;

	/** A line a second in the log: heights, moves, stamina, the count. For tuning; off in play. */
	UPROPERTY(EditAnywhere, Category = "Wrestling")
	bool bLog = false;

	/** M_GoSurface (Color x Pattern), as the AI city's pads use. */
	UPROPERTY(EditAnywhere, Category = "Wrestling")
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	enum class EPhase : uint8 { Idle, Settle, Wrestle, Fall, Won, Show, Match, PlayerBout };
	/** What the pair is doing: see the top of the file. Over is after a fall, or the bell. */
	enum class EBeat : uint8 { Tie, Shot, Ground, Ride, KickOut, Rise, Over };
	/** What one wrestler's body is doing in that beat: her posture, and her line in the log. */
	enum class EMove : uint8 { Kneel, Tie, Shoot, GoDown, Guard, Top, Flat, Bridge, Base, Back, Sit, Tall };
	/** Where a hand is sent. Collar to Arms are places on the other wrestler, and can become holds. */
	enum class EGrip : uint8 { Collar, Elbow, Shoulder, Waist, Wrist, Arms, Ready, Post, Rest, High };

	/** Where a wrestler's body should be: her hips, the way her spine runs from them, the way her
	    chest faces, and how much of her upper body's weight is taken for her. */
	struct FGoal
	{
		FVector Pelvis = FVector::ZeroVector;
		FVector Torso = FVector::UpVector;
		FVector Face = FVector::ForwardVector;
		float Support = 0.0f;
	};

	struct FHold
	{
		class UPhysicsConstraintComponent* Joint = nullptr;   // alive through Joints, below
		FName Target;
		float Age = 0.0f;
		float Keep = 6.0f;     // she lets go after this long, to take hold somewhere else
		float Cool = 0.0f;     // and waits this long before the hand grabs again
	};

	struct FWrestler
	{
		FString Name;
		AActor* Actor = nullptr;                       // alive through Actors, below
		USkeletalMeshComponent* Body = nullptr;
		UPhysicalAnimationComponent* Muscles = nullptr;
		UGrapplePoseAnimInstance* Pose = nullptr;
		USceneComponent* BodyParent = nullptr;         // where her body hangs when it is not a ragdoll
		FTransform BodyRelative;
		float KneelDrop = 45.0f;                       // how far her root goes below the mat to kneel on it
		float KneelHeight = 49.0f;                     // her hips above the mat on her knees, measured at the whistle
		float SpineLength = 21.0f;                     // hips to chest, measured then too

		// The bones whose bodies matter, each the nearest bone that HAS a body.
		FName Pelvis, Chest, Neck;
		FName Hand[2], UpperArm[2], LowerArm[2];
		TArray<FName> Holdable;      // what the other one can take hold of: back, waist, arms, legs, neck
		TArray<FName> Upper;         // every body from her hips up: what Support carries

		EMove Move = EMove::Kneel;
		float MoveAge = 0.0f;
		float Stamina = 1.0f;
		float Heart = 1.0f;          // this match's appetite: some days she has it
		float Rhythm[6] = {};        // her breathing's own phases
		EGrip Grip[2] = { EGrip::Collar, EGrip::Elbow };
		float GripIn = 0.0f;         // seconds until she changes her grips in the tie-up
		FHold Hold[2];
		FGrapplePosture Now;
		FGoal Goal1, Goal2;          // the goal, eased twice: where she is being carried right now
		bool bGoal = false;
		float FacingSign = 1.0f;
		int32 Falls = 0;
		bool bPhysics = false;
		float Tone = 1.0f;           // the muscles' strength now: soft while she rests
	};

	void BuildMat();
	void PaintMat();
	void BuildEclipse();
	void TickEclipse(float Dt);
	void AimEclipse(FVector Forward);
	void FitEclipseKit(USkeletalMeshComponent* Body, int32 Slot);
	// Her face in his bout (WrestleFace.cpp): effort, pain and joy from the struggle, breath, blinks.
	void BeginFace(AActor* Who);
	void EndFace();
	void TickFace(float Dt);
	TWeakObjectPtr<USkeletalMeshComponent> FaceMesh;
	float FaceEffort = 0.f, FacePain = 0.f, FaceJoy = 0.f;
	float FaceBlinkIn = 2.f, FaceBlinkAge = 1.f, FaceBreath = 0.f, FaceHard = 0.f, FaceLastFall = 0.f;
	int32 FaceHead = INDEX_NONE;
	float FaceSweat = 0.f, FaceSweatShown = -1.f;
	float FaceGather = 0.f;                  // her tell before a surge, 0..1
	void ShowSweat(float Wet);
	FVector FaceFwd = FVector::ZeroVector, FaceUp = FVector::ZeroVector;   // her face's forward and up, head space
	float FaceGaze = 0.f, FaceGlanceIn = 1.f, FaceGlanceAge = 1.f;
	FVector2D FaceGlance = FVector2D::ZeroVector;
	void RimLit(AActor* Who);   // the arena's two backlights (light channel 2) reach skin and clothes, not hair
	TWeakObjectPtr<class UMaterialInstanceDynamic> NightSky;
	TWeakObjectPtr<class UMaterialInstanceDynamic> NightCanvas;
	TWeakObjectPtr<class UPostProcessComponent> RingGrade;
	TWeakObjectPtr<UStaticMeshComponent> RingSky;
	TWeakObjectPtr<class UInstancedStaticMeshComponent> Motes;   // the glowing dust
	TArray<FVector4f> MoteState, MoteKind;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Beams;   // the searchlights
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> BeamLooks;
	FVector NightAxis = FVector::ZeroVector;
	float ImpactAge = 10.f;
	float NightLead = 0.f;
	float LastLowHip = 0.f;
	bool bNightPlayer = false;
	// Big moments (2026-12-11): a beat ripples the mat and flares the sky; in his own bout time
	// slows (Depth, held Hold real seconds, eased back over Ease); Glory is the eclipse's answer to
	// the fall: +1 his three (the diamond ring), -1 hers (the corona goes red). It fades by itself.
	void EclipseMoment(float Depth, float HoldSec, float EaseSec, float GloryKick = 0.f);
	void EclipseCount(const FString& Say, bool bHisPin);
	void EndEclipseSlow();
	float SlowAge = 10.f;
	float SlowDepth = 1.f;
	float SlowHold = 0.f;
	float SlowEase = 0.f;
	bool bSlowing = false;
	float Glory = 0.f;
	float GloryAge = 10.f;                   // seconds since the last three
	float LampBase[3] = {0.f, 0.f, 0.f};      // the lamps' resting intensity, flashed on impacts
	bool bLampFlash = false;
	FLinearColor LampTint[3];   // the lamps' own colours, for the wash at the three
	bool bLampWash = false, bLampBreath = false;
	float BoutSkyLift = 0.f;                 // how far his eyes are lifted to the eclipse
	float LensFocus = 0.f;                   // the lens's focus distance in cm; 0 = not focusing
	int32 BoutDipFrames = 0;
	float BoutDipAge = -1.f;                 // the dip to black into first person; <0 once done
	float ThreeSign = 0.f;                   // +1 the last three was his, -1 hers
	FVector EclipseDir() const;              // from the mat to the eclipsed sun

	bool SpawnPair();
	bool SpawnWrestler(int32 Slot, int32 Who);
	void ClearPair();
	void PlaceForStart();
	void SetPhysics(FWrestler& Wr, bool bOn);

	void Direct(float Dt);
	void SetBeat(EBeat Next);
	void BeginTie(bool bFromWhereTheyAre);
	void BeginShot();
	void SetMove(FWrestler& Wr, EMove Move);
	void SetGrips(FWrestler& Wr, EGrip Left, EGrip Right);
	double TiePress() const;
	FGoal GoalFor(int32 Me) const;
	float GoalEase() const;
	void Act(int32 Me, float Dt);
	FGrapplePosture PostureFor(const FWrestler& Wr) const;
	void AimHands(int32 Me, FGrapplePosture& P) const;
	FVector GripPoint(int32 Me, int32 Hand) const;
	void Steer(FWrestler& Wr, FName Bone, const FVector& Target, double Rate);
	void TickBout(float Dt);
	void TickLabShots(float Dt);
	void TickPin(float Dt);
	bool IsPinned(int32 Slot) const;
	void EndFall(int32 Winner, const FString& Why);
	void Restart(const FString& Why);
	bool LooksBroken(int32 Slot) const;
	void TickHolds(int32 Me, float Dt);
	void Grab(int32 Me, int32 Hand, FName Target);
	void LetGo(FWrestler& Wr, int32 Hand);
	void LetGoAll();
	int32 HoldCount(const FWrestler& Wr) const;

	// Where things are, in the world, and how high above the mat.
	FVector BonePos(const FWrestler& Wr, FName Bone) const;
	FVector MatUp() const;
	FVector MatTop() const;
	float Height(const FVector& P) const;
	FVector OnMat(const FVector& P, double AtHeight) const;
	FVector Flat(const FVector& V) const;
	FVector Facing(const FWrestler& Wr) const;
	bool ChestFrame(const FWrestler& Wr, FVector& Fwd, FVector& Wide, FVector& Tall) const;
	void Push(FWrestler& Wr, FName Bone, const FVector& Accel);

	void Announce(const FString& Text, float Seconds);
	void ShowStatus();
	void LogState();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Actors;

	// The COMING SOON stage.
	void StartShow();
	void TickShow(float Dt);
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UAnimSequence>> Gestures;
	float GestureIn[2] = { 0.0f, 0.0f };
	int32 GestureNext[2] = { 0, 0 };

	// THE MATCH (WrestlingMatch.cpp). Slots 0 and 1 are the wrestlers, 2 the referee.
	enum class EAct : uint8 { None, Once, Loop, Walk, Still };   // Still: the clip's last frame, held
	struct FAct
	{
		EAct Kind = EAct::None;
		class UAnimSequence* Anim = nullptr;   // alive through MatchAnims
		FTransform Feet;                       // Walk: where her root bone ends, in the world
		float Speed = 110.0f;                  // Walk: cm/s
	};
	// One choreography for a live bout and the two-agent exhibition. Both roles
	// are in the pack's mesh space (+Y forward). Kit holds no ownership of clips.
	struct FKitBeat
	{
		UAnimSequence* Lead = nullptr;
		UAnimSequence* Other = nullptr;
		FTransform LeadAt = FTransform::Identity;
		FTransform OtherAt = FTransform::Identity;
		FVector Corner = FVector::ZeroVector;
		float Delay = 0.f;
		float Duration = 0.f;
		bool bTower = false;
		bool bHigh = false;
	};
	int32 DrawKitMove(bool bPlayer);
	FString KitName(int32 Index) const;
	int32 KitSize() const;
	TArray<FKitBeat> KitSequence(int32 Index, FVector KitAxis);
	void SetCorner(const FKitBeat& Motion, int32 HighSlot);
	void CueReaction(USkeletalMeshComponent* Body, float Age, float Delay);
	void AuditKit();
	TArray<TWeakObjectPtr<class UStaticMeshComponent>> CornerParts;
	int32 RaisedSlot = INDEX_NONE;
	int32 NextKit = 0;
	int32 PlayerChoice = INDEX_NONE;
	int32 PlayerDraw = 0;
	int32 ActiveMove = INDEX_NONE;
	int32 WatchChoice = INDEX_NONE;
	bool bKitImpact = false;
	bool bCheckedKit = false;

	struct FStep
	{
		FAct Act[3];
		FKitBeat Kit;
		int32 Pairing = -1;     // a paired move: its row in the table of how the pack places the two
		int32 Att = 0;          // who plays the attacker's half of it
		int32 Anchor = 0;       // who stays where she is; the other is placed against her
		bool bPinSetup = false; // walk the attacker and the referee to the pin
		bool bFaceView = false; // turn everyone to face him
		bool bNextMatch = false;
		FString Say;            // the sign, from this step on
		bool bCountOnTap = false;
		float Hold = 0.0f;      // a pause: seconds
	};
	struct FPlaying
	{
		class UAnimSequence* Anim = nullptr;
		float Age = 0.0f;
		float Length = 0.0f;
		bool bLoop = false;
		bool bWalk = false;
		FTransform From, To;
		float WalkYaw = 0.0f;
		float WalkFor = 0.0f;
		float TurnFor = 0.0f;
	};
	void StartMatch();
	void TickMatch(float Dt);
	void PlanExchange();
	void PlanFinish(int32 Winner);
	void BeginStep();
	bool StepDone() const;
	void TickWalk(int32 Who, float Dt);
	void PlayOn(int32 Who, class UAnimSequence* Anim, bool bLoop);
	class USkeletalMeshComponent* MatchBody(int32 Who) const;
	AActor* MatchActor(int32 Who) const;
	FTransform FeetNow(int32 Who) const;
	void PutBody(int32 Who, const FTransform& BodyWorld);
	FTransform PairedBody(int32 Pairing, bool bVictim, const FTransform& OtherBody) const;
	FVector ViewDir() const;
	class UAnimSequence* Clip(const TCHAR* Folder, const FString& Name);
	bool SpawnReferee(int32 Who);
	int32 AimedAt() const;           // which of the three he is looking at: 0, 1, the referee 2, or -1
	void SwapAgent(int32 Who);       // [E] on one of them: the next agent takes her place
	int32 Lineup[3] = { 0, 1, 2 };     // the agents (rows of the agent table) in the match
	bool bChosen = false;            // he picked them: rematches keep them
	UPROPERTY(Transient)
	TArray<TObjectPtr<class USphereComponent>> Pickers;   // what his [E] ray hits: one on each of the three
	static void AgentInfo(int32 Who, FString& OutName, FString& OutClass);
	static void PairOf(int32 Pair, int32& OutA, int32& OutB);
	static int32 NumAgents();
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UAnimSequence>> MatchAnims;
	TMap<FString, class UAnimSequence*> ClipCache;
	class USkeletalMeshComponent* RefBody = nullptr;
	AActor* RefActor = nullptr;               // alive through Actors
	FString RefName;
	FTransform BodyInActor[3];
	FTransform RefPost;
	float GroundLift[3] = { 0.0f, 0.0f, 0.0f };   // how far each body is raised so no part sinks into the mat
	void TickGround(int32 Who, float Dt);   // where the referee waits between pins: across the mat from him
	void TickAttention();                   // heads turn to each other; in the test of strength, hands meet

	// HE WRESTLES HER HIMSELF, in first person (Walt, 2026-12-01: "the sensation of physically
	// wrestling the agent"). [X] on a wrestler. All of it is in WrestleBout.cpp.
	enum class EHold : uint8 { Squared, Closing, Struggle, Won, Lost, Moves };
	// STEP 2 (2026-12-01): takedowns. His first-person body becomes a real MetaHuman body (the
	// Refuser's) so it can play the pack's paired moves with her: the winner of the lock-up throws
	// and covers, the referee counts. A short queue of steps, each placed by the pack's pairing.
	struct FBoutStep
	{
		FKitBeat Kit;
		class UAnimSequence* Mine = nullptr;   // his body
		class UAnimSequence* Hers = nullptr;
		class UAnimSequence* Ref = nullptr;    // the referee, when she has a part
		int32 Row = -1;                        // the pairing that places them; -1: each carries on where she is
		bool bAnchorMe = true;                 // whose feet carry on; the other is placed by the pairing
		bool bHeAttacks = true;
		FString Say;                           // shown as the step ends: the count
		bool bKickable = false;                // she has him pinned: he can fight out (until the "3" shows)
		bool bHolding = false;                 // he has her pinned: she fights out unless he holds her down
		bool bEmbrace = false;                 // the embrace (the pack's back control): arms round the waist
		bool bFresh = false;                   // a new fight begins here: the meter starts empty
	};
	// THE EMBRACE (Walt, 2026-11-26 "a little embracing could add spice", built 2026-12-01): when selected
	// on a lock-up the winner slips behind and wraps the other up, arms round the waist, a word in the ear;
	// held, it drags down into the pin; the one held can break free.
	FString EmbraceLine;

	// DIFFICULTY: 0 easy, 1 normal, 2 hard (keys 1-3 in the bout, kept in GameUserSettings). Tough()
	// scales her: her push in the lock-up, her bucking under his pin, how hard she bears down on his.
	int32 Difficulty = 1;
	float Tough() const { return Difficulty == 0 ? 0.7f : Difficulty == 2 ? 1.3f : 1.0f; }
	FString LevelChoice() const
	{
		return FString::Printf(TEXT("[1] %s  [2] %s  [3] %s"), Difficulty == 0 ? TEXT("EASY") : TEXT("easy"),
			Difficulty == 1 ? TEXT("NORMAL") : TEXT("normal"), Difficulty == 2 ? TEXT("HARD") : TEXT("hard"));
	}
	void BreakFreeNow(bool bHeIsHeld);
	TArray<FBoutStep> BoutSteps;
	// STEP 3 (Walt, 2026-12-01 "Kick out yourself"): under her pin he pushes to fill this; full, he
	// kicks out. Holding fills it slowly, each fresh shove (tap) adds a burst; she presses it down.
	// Under his pin the same meter is HER escape: she bucks it up, his pushing holds it down. She is
	// fresh on his first takedown and tires with each one after.
	float KickOut = 0.0f;
	float HerEscapeRate = 0.4f;
	bool bWasShoving = false;
	void KickOutNow(bool bHeIsUnder);
	FBoutStep BoutNow;
	float BoutStepLen = 0.0f;
	bool bBoutSaid = false;
	bool bRealBody = false;                    // his first-person body is the MetaHuman, not the stand-in arms
	int32 Takedowns = 0;                       // his, this bout: the third is counted out
	FString CountText;
	FTransform HimInActor;                     // his body (the first-person mesh) relative to his actor
	class UAnimSequence* HisClip = nullptr;
	class USkeletalMesh* SavedArmsMesh = nullptr;
	bool bSavedUseYaw = true;
	bool bSavedCollision = true;
	FRotator BoutLook = FRotator::ZeroRotator;
	void PlanTakedown(bool bHeWins, bool bEmbrace);
	void BeginBoutStep();
	void PutHim(const FTransform& BodyWorld);
	FTransform HisFeet() const;
	void PlayHim(class UAnimSequence* Anim, bool bLoop);
	static int32 PairingRowOf(const TCHAR* Move);
	// THE BACK OF A HAND (Walt, 2026-12-05: "the fingers poke through the opponent's hands"): a point
	// on its skin over the knuckles and the outward normal, from the bones as last drawn.
	static bool HandBack(const class USkeletalMeshComponent* Body, int32 Side, FVector& Point, FVector& Normal);
	// How deep (cm) any finger joint or fingertip of one hand sits inside another hand; 0 = none.
	static float FingerPokeCm(const class USkeletalMeshComponent* Fingers, int32 FingersSide, const class USkeletalMeshComponent* Held, int32 HeldSide, FString* Where = nullptr);
	// Where a gripping hand should move (world) so its knuckles meet the held hand's and its fingers
	// fall in the held hand's gaps.
	static FVector InterlaceShift(const class USkeletalMeshComponent* Held, int32 HeldSide, const class USkeletalMeshComponent* Gripper, int32 GripperSide);
	FVector HerFit[2] = { FVector::ZeroVector, FVector::ZeroVector };   // first person: her hands' interlace correction
	FVector MatchFit[2] = { FVector::ZeroVector, FVector::ZeroVector }; // the match: the second wrestler's
	// A hand as a grip shape (palm block and finger capsules) from its bones as last drawn.
	static bool ReadGripHand(const class USkeletalMeshComponent* Body, int32 Side, struct FGripHand& Out);
	// Tell a gripping hand which hand it holds.
	static void AimGripAt(class UWrestleAnimInstance* Gripper, int32 Side, const class USkeletalMeshComponent* Held, int32 HeldSide, bool bOn);
	void BindWrestleKey();
	void OnWrestleKey();
	void BeginPlayerBout(int32 Who);
	void StartLockUp();
	void TickPlayerBout(float Dt);
	void EndPlayerBout();
	bool bPlayerBout = false;
	bool bWrestleKeyBound = false;
	bool bLabBout = false;          // -WrestleMe: the lab wrestles her itself, pushing in a pattern
	bool bLabBoutDone = false;
	bool bLabKeys = false;         // -WrestleKeys: the lab presses the real W key
	bool bLabWDown = false;
	int32 Foe = -1;                 // which wrestler he is wrestling
	EHold Hold = EHold::Squared;
	float HoldAge = 0.0f;
	float BoutClock = 0.0f;
	float Balance = 0.0f;           // -1: she has driven him off; +1: he has broken her
	float HisPush = 0.0f;           // his effort, smoothed, 0..1
	float FoeForce = 0.0f;          // hers
	float FoeSurge = 0.0f;
	float FoeNextSurge = 2.0f;
	float FoeStamina = 1.0f;
	float Jolt = 0.0f;              // the view's kick when she surges
	float BoutGap = 150.0f;         // feet to feet along the line
	float NextRumble = 0.0f;
	FVector BoutLine = FVector::ForwardVector;   // flat, from him to her
	FVector BoutCentre = FVector::ZeroVector;    // where the lock-up happens, on the mat
	FVector FoeFix = FVector::ZeroVector;        // her small step so her hands land on his
	class UClass* SavedArmsClass = nullptr;      // what his first-person body had, to put back
	uint8 SavedArmsMode = 0;
	FVector SavedArmsAt = FVector::ZeroVector;
	bool bSavedArmsVisible = false;
	bool bSavedArmsHidden = true;
	bool bSavedFirstPersonScale = true;
	bool bSavedFirstPersonFov = true;
	FVector SavedCamAt = FVector::ZeroVector;      // the camera's place on his head, outside a bout
	bool bSavedBlurOverride = false;
	float SavedNearClip = 10.0f;
	FVector HisFaceAxis = FVector(0.0, 1.0, 0.0);   // which way his face points, in his head bone's axes
	bool bSelfHidden = false;                       // his body hidden from his own eyes (held in her embrace)
	float SelfBlockAge = 1.0f;                      // seconds since his own body last blocked his view
	float SavedBlur = 0.5f;
	FString BoutPrompt;
	TArray<FStep> Steps;
	FStep Current;
	FPlaying Play[3];
	float StepAge = 0.0f;
	float PeakHandHeight[2] = {};
	bool bStepLive = false;
	int32 Exchange = 0;
	int32 NextAttacker = 0;
	int32 MatchWinner = -1;
	double MatZ = 0.0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UPhysicsConstraintComponent>> Joints;

	FWrestler W[2];
	EPhase Phase = EPhase::Idle;
	float PhaseAge = 0.0f;

	// The script.
	EBeat Beat = EBeat::Tie;
	float BeatAge = 0.0f;
	float BeatFor = 0.0f;                              // how long this beat is meant to last
	int32 Top = 0;                                     // who shot, and is on top
	FVector Centre = FVector::ZeroVector;              // the tie-up: the point between them,
	FVector Axis = FVector::ForwardVector;             // and the line from wrestler 0 to wrestler 1
	float Sway[3] = {};                                // the tie-up's own phases
	FVector GroundAt = FVector::ZeroVector;            // the ground: where the one beneath knelt,
	FVector GroundAlong = FVector::ForwardVector;      // the way she lies from there, hips to head,
	FVector GroundSide = FVector::RightVector;         // and the side she is turned over by
	bool bGround = false;                              // those three mean something
	bool bEscape = false;                              // she has a kick-out left in her
	float EffortAt = 0.0f;                             // how far into the count she makes it
	float Clock = 0.0f;
	int32 PairIndex = 0;
	int32 PinnedSlot = -1;
	float PinHeld = 0.0f;
	float PinBroken = 0.0f;
	float ApartFor = 0.0f;
	int32 Count = 0;
	int32 WinnerSlot = -1;
	FString Note;                // the line under the score: the count, a restart
	float NoteFor = 0.0f;
	float LogAge = 0.0f;
	float AutoStartIn = -1.0f;
	float LabShotEvery = -1.0f;   // -1: not read from the command line yet
	float LabShotIn = 0.0f;
	int32 LabShotIndex = 0;
	bool bLabCamera = false;
	FRandomStream Rng;
};
