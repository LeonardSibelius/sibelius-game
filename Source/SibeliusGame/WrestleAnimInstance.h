// WrestleAnimInstance.h
//
// THE WRESTLERS SEE EACH OTHER, AND THEIR HANDS MEET (Walt, 2026-11-26: "the hands of the
// opponents don't really grip, the opponents don't really see or react normally to each other").
//
// The match plays the bought pack's mocap on each MetaHuman with Unreal's single-node player,
// and nothing at run time ties one body to the other. This is that same player (a subclass, so
// SetAnimation / Play / SetPosition / GetPosition on the mesh still work exactly as before) with
// two small touches added after the clip's pose is sampled:
//
//   LOOK  - the neck and head turn toward a point the match gives (the other wrestler's head,
//           or for the referee the pair), limited to 55 degrees and eased in and out.
//   REACH - a two-bone reach (upper arm, forearm, hand) pulls a hand toward a point the match
//           gives (in the test of strength: just short of the other wrestler's hand).
//
// Both are weights the match sets every frame; at zero the pose is the clip's, untouched. The
// match also reads back where the clip itself puts each hand (before any reach), so it can judge
// a grip from the animation and not from its own adjustment.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "WrestleAnimInstance.generated.h"

/** The hand a grip holds, as its bones were last drawn: what the gripping fingers must not pass
 *  into (Walt, 2026-12-05: "the fingers poke through the opponent's hands"). */
struct FGripHand
{
	bool bValid = false;
	FVector Wrist = FVector::ZeroVector;
	FVector Knuckle = FVector::ZeroVector;     // the middle finger's root
	FVector Along = FVector::ForwardVector;    // wrist to knuckles
	FVector Across = FVector::RightVector;     // toward the index finger
	FVector Back = FVector::UpVector;          // out of the back of the hand
	FVector Finger[4][4];                      // index..little: knuckle, middle joint, end joint, tip

	/** How deep (cm) a point on a finger's bone line is inside this hand - in its palm (a block from
	 *  the wrist to just past the knuckles, back skin to palm skin) or in one of its fingers - with
	 *  both fingers' thickness counted. Negative: clear of it by that much. */
	double Inside(const FVector& P) const
	{
		constexpr double BackSkin = 1.2, Thick = 3.2, FingerR = 0.85, Web = 1.0, HalfWidth = 4.5;
		double Depth = -1.0e9;
		const double Out = FVector::DotProduct(P - (Knuckle + Back * BackSkin), Back);
		const double Al = FVector::DotProduct(P - Wrist, Along);
		const double Kn = FVector::DotProduct(Knuckle - Wrist, Along);
		const double Lat = FVector::DotProduct(P - Knuckle, Across);
		if (Out < FingerR && Out > -Thick - FingerR && Al > -1.0 && Al < Kn + Web && FMath::Abs(Lat) < HalfWidth)
		{
			Depth = FMath::Min(FMath::Min(FingerR - Out, Out + Thick + FingerR), FMath::Min(Kn + Web - Al, HalfWidth - FMath::Abs(Lat)));
		}
		for (int32 G = 0; G < 4; ++G)
		{
			for (int32 S = 0; S < 3; ++S)
			{
				Depth = FMath::Max(Depth, 2.0 * FingerR - FMath::PointDistToSegment(P, Finger[G][S], Finger[G][S + 1]));
			}
		}
		return Depth;
	}

	/** This hand seen from a body: world to that body's component space. */
	FGripHand InSpace(const FTransform& ToWorld) const
	{
		FGripHand Out = *this;
		Out.Wrist = ToWorld.InverseTransformPosition(Wrist);
		Out.Knuckle = ToWorld.InverseTransformPosition(Knuckle);
		Out.Along = ToWorld.InverseTransformVectorNoScale(Along);
		Out.Across = ToWorld.InverseTransformVectorNoScale(Across);
		Out.Back = ToWorld.InverseTransformVectorNoScale(Back);
		for (int32 G = 0; G < 4; ++G)
		{
			for (int32 S = 0; S < 4; ++S)
			{
				Out.Finger[G][S] = ToWorld.InverseTransformPosition(Finger[G][S]);
			}
		}
		return Out;
	}
};

UCLASS(Transient, NotBlueprintable)
class SIBELIUSGAME_API UWrestleAnimInstance : public UAnimSingleNodeInstance
{
	GENERATED_BODY()

public:
	UWrestleAnimInstance(const FObjectInitializer& ObjectInitializer);

	/** Game thread, every frame. Weight 0 lets the clip's head be. */
	void SetLook(const FVector& WorldTarget, float Weight)
	{
		LookTarget = WorldTarget;
		LookWant = FMath::Clamp(Weight, 0.0f, 1.0f);
	}

	/** Side 0 = hand_l, 1 = hand_r. Weight 0 lets the clip's arm be. */
	void SetReach(int32 Side, const FVector& WorldTarget, float Weight)
	{
		if (Side == 0 || Side == 1)
		{
			ReachTarget[Side] = WorldTarget;
			ReachWant[Side] = FMath::Clamp(Weight, 0.0f, 1.0f);
		}
	}

	/** Side 0 = hand_l, 1 = hand_r: turn the hand so its fingers point along Fingers and its index
	 *  finger lies towards IndexSide (world directions) - e.g. fingers up, palm forward. */
	void SetHandAim(int32 Side, const FVector& Fingers, const FVector& IndexSide, float Weight)
	{
		if (Side == 0 || Side == 1)
		{
			AimFingers[Side] = Fingers;
			AimIndexSide[Side] = IndexSide;
			AimWant[Side] = FMath::Clamp(Weight, 0.0f, 1.0f);
		}
	}

	/** Side 0 = hand_l, 1 = hand_r: the interlocked grip (Walt, 2026-12-05: "the fingers are not
	 *  interlocked ... two sets of clawed fingers that flail"). The clip's fingers give way to a
	 *  still hand, fingers a little spread and curled over the back of the other's hand. */
	void SetGrip(int32 Side, float Weight)
	{
		if (Side == 0 || Side == 1)
		{
			GripWant[Side] = FMath::Clamp(Weight, 0.0f, 1.0f);
		}
	}

	/** Side 0 = hand_l, 1 = hand_r: the hand this one grips, in the world. Each finger then bends as
	 *  far as it can without passing into that hand's palm or fingers. */
	void SetGripHand(int32 Side, const FGripHand& Held)
	{
		if (Side == 0 || Side == 1)
		{
			GripHand[Side] = Held;
		}
	}

	/** Where the clip itself had this hand, in the world, a frame or two ago (before any reach). */
	FVector GetClipHand(int32 Side) const { return ClipHand[Side == 1 ? 1 : 0]; }

	/** True once the clip hands have been measured at least once. */
	bool HasClipHands() const { return bClipHands; }

	/** Her face (2026-12-11): MetaHuman controls (CTRL_expressions_*) set on the body's pose. The
	    face's own rig copies the body's curves and turns them into a real expression. */
	void SetFaceCurve(FName Curve, float Value) { FaceCurves.Add(Curve, Value); }
	void ClearFaceCurves() { FaceCurves.Reset(); }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	FVector LookTarget = FVector::ZeroVector;
	float LookWant = 0.0f;
	FVector ReachTarget[2] = { FVector::ZeroVector, FVector::ZeroVector };
	float ReachWant[2] = { 0.0f, 0.0f };
	FVector ClipHand[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bClipHands = false;
	FVector AimFingers[2] = { FVector::UpVector, FVector::UpVector };
	FVector AimIndexSide[2] = { FVector::RightVector, FVector::RightVector };
	float AimWant[2] = { 0.0f, 0.0f };
	float GripWant[2] = { 0.0f, 0.0f };
	FGripHand GripHand[2];
	TMap<FName, float> FaceCurves;

	friend struct FWrestleProxy;
};
