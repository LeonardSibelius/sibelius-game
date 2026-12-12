// WrestleAnimInstance.cpp - see header.

#include "WrestleAnimInstance.h"
#include "Animation/AnimNodeBase.h"                 // FPoseContext
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "BoneContainer.h"
#include "Math/RotationMatrix.h"
#include "TwoBoneIK.h"                              // AnimationCore::SolveTwoBoneIK

namespace WrestleAnimNS
{
	/** A bone's transform in component space: its local transform carried up through each parent. */
	FTransform ComponentSpace(const FCompactPose& Pose, FCompactPoseBoneIndex Bone)
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		FTransform T = Pose[Bone];
		for (FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone); Parent.IsValid(); Parent = Bones.GetParentBoneIndex(Parent))
		{
			T = T * Pose[Parent];
		}
		return T;
	}

	/** Put a bone where a component-space transform says, by rewriting its local transform. */
	void SetComponentSpace(FCompactPose& Pose, FCompactPoseBoneIndex Bone, const FTransform& Wanted)
	{
		const FCompactPoseBoneIndex Parent = Pose.GetBoneContainer().GetParentBoneIndex(Bone);
		FTransform Local = Parent.IsValid() ? Wanted.GetRelativeTransform(ComponentSpace(Pose, Parent)) : Wanted;
		Local.NormalizeRotation();
		Pose[Bone] = Local;
	}

	constexpr float MaxLookDeg = 55.0f;     // past this the turn stops: a neck, not an owl
	constexpr float BehindDeg = 110.0f;     // the target further round than this: leave the head be
	constexpr float NeckShare = 0.4f;       // the neck takes this much of the turn, the head the rest
}

/* The worker-thread half, as in UDanceRemixAnimInstance: PreUpdate is the game-thread handshake,
   so the match's targets are copied in there and the clip-hand readings copied out. */
struct FWrestleProxy : public FAnimSingleNodeInstanceProxy
{
	explicit FWrestleProxy(UAnimInstance* Instance) : FAnimSingleNodeInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override
	{
		FAnimSingleNodeInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
		DeltaT = DeltaSeconds;
		UWrestleAnimInstance* Owner = CastChecked<UWrestleAnimInstance>(InAnimInstance);

		if (bMeasured)
		{
			Owner->ClipHand[0] = ClipHand[0];
			Owner->ClipHand[1] = ClipHand[1];
			Owner->bClipHands = true;
		}

		// Eased, so a look or a reach never snaps on or off between two frames.
		LookTarget = Owner->LookTarget;
		LookWeight = FMath::FInterpConstantTo(LookWeight, Owner->LookWant, DeltaSeconds, 2.5f);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			ReachTarget[Side] = Owner->ReachTarget[Side];
			ReachWeight[Side] = FMath::FInterpConstantTo(ReachWeight[Side], Owner->ReachWant[Side], DeltaSeconds, 5.0f);
			AimFingers[Side] = Owner->AimFingers[Side];
			AimIndexSide[Side] = Owner->AimIndexSide[Side];
			AimWeight[Side] = FMath::FInterpConstantTo(AimWeight[Side], Owner->AimWant[Side], DeltaSeconds, 5.0f);
			GripWeight[Side] = FMath::FInterpConstantTo(GripWeight[Side], Owner->GripWant[Side], DeltaSeconds, 5.0f);
			GripHand[Side] = Owner->GripHand[Side];
		}
		FaceCurves = Owner->FaceCurves;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		FAnimSingleNodeInstanceProxy::Evaluate(Output);

		FCompactPose& Pose = Output.Pose;
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		if (!bCached || CachedSerial != Bones.GetSerialNumber())
		{
			Cache(Bones);
		}
		const FTransform& ToWorld = GetComponentTransform();

		// The clip's own hands, before anything here moves them.
		bool bAll = true;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Hand[Side].IsValid())
			{
				ClipHand[Side] = ToWorld.TransformPosition(WrestleAnimNS::ComponentSpace(Pose, Hand[Side]).GetLocation());
			}
			else
			{
				bAll = false;
			}
		}
		bMeasured = bAll;

		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (ReachWeight[Side] > 0.01f)
			{
				Reach(Pose, Side, ToWorld.InverseTransformPosition(ReachTarget[Side]), ReachWeight[Side]);
			}
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (AimWeight[Side] > 0.01f)
			{
				Aim(Pose, Side, ToWorld.InverseTransformVectorNoScale(AimFingers[Side]),
					ToWorld.InverseTransformVectorNoScale(AimIndexSide[Side]), AimWeight[Side]);
			}
		}
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (GripWeight[Side] > 0.01f)
			{
				const FGripHand Local = GripHand[Side].InSpace(ToWorld);
				Grip(Pose, Side, GripWeight[Side], GripHand[Side].bValid ? &Local : nullptr);
			}
		}
		if (LookWeight > 0.01f)
		{
			Look(Pose, ToWorld.InverseTransformPosition(LookTarget), LookWeight);
		}
		// Her face's controls ride on the body's pose: the face rig copies the body's curves.
		for (const TPair<FName, float>& Curve : FaceCurves)
		{
			Output.Curve.Set(Curve.Key, Curve.Value);
		}
		return true;
	}

private:
	void Cache(const FBoneContainer& Bones)
	{
		auto Find = [&Bones](const TCHAR* Name)
		{
			const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(FName(Name));
			return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE)
				: Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		};
		Neck = Find(TEXT("neck_01"));
		Head = Find(TEXT("head"));
		Upper[0] = Find(TEXT("upperarm_l"));
		Lower[0] = Find(TEXT("lowerarm_l"));
		Hand[0] = Find(TEXT("hand_l"));
		Upper[1] = Find(TEXT("upperarm_r"));
		Lower[1] = Find(TEXT("lowerarm_r"));
		Hand[1] = Find(TEXT("hand_r"));
		MiddleRoot[0] = Find(TEXT("middle_01_l"));
		MiddleRoot[1] = Find(TEXT("middle_01_r"));
		IndexRoot[0] = Find(TEXT("index_01_l"));
		IndexRoot[1] = Find(TEXT("index_01_r"));
		PinkyRoot[0] = Find(TEXT("pinky_01_l"));
		PinkyRoot[1] = Find(TEXT("pinky_01_r"));
		static const TCHAR* FingerNames[5] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (int32 F = 0; F < 5; ++F)
			{
				for (int32 S = 0; S < 3; ++S)
				{
					FingerAt[Side][F][S] = Find(*FString::Printf(TEXT("%s_%02d_%s"), FingerNames[F], S + 1, Side == 0 ? TEXT("l") : TEXT("r"))).GetInt();
				}
			}
		}

		/* WHICH WAY THE FACE POINTS, in the head bone's own axes. A skeletal mesh faces +Y in its
		   own space, so in the reference pose the face looks along +Y; carried into the head's
		   frame, that is the face's direction whatever pose the clip puts the head in. */
		HeadFace = FVector(0.0, 1.0, 0.0);
		const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
		int32 Index = Ref.FindBoneIndex(TEXT("head"));
		if (Index != INDEX_NONE)
		{
			FTransform HeadRef = FTransform::Identity;
			for (; Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
			{
				HeadRef = HeadRef * Ref.GetRefBonePose()[Index];
			}
			HeadFace = HeadRef.GetRotation().Inverse().RotateVector(FVector(0.0, 1.0, 0.0)).GetSafeNormal();
		}

		CachedSerial = Bones.GetSerialNumber();
		bCached = true;
	}

	void Look(FCompactPose& Pose, const FVector& Target, float Weight)
	{
		using namespace WrestleAnimNS;
		if (!Neck.IsValid() || !Head.IsValid())
		{
			return;
		}
		const FTransform HeadNow = ComponentSpace(Pose, Head);
		const FVector Face = HeadNow.TransformVectorNoScale(HeadFace).GetSafeNormal();
		const FVector Want = (Target - HeadNow.GetLocation()).GetSafeNormal();
		if (Face.IsNearlyZero() || Want.IsNearlyZero())
		{
			return;
		}
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Face, Want), -1.0, 1.0)));
		if (Angle < 1.0 || Angle > BehindDeg)
		{
			return;
		}
		const double Share = Weight * FMath::Min(1.0, MaxLookDeg / Angle);
		const FQuat Turn = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Face, Want), Share);
		const FVector Goal = Turn.RotateVector(Face);

		// The neck first, part of the way.
		FTransform NeckCS = ComponentSpace(Pose, Neck);
		NeckCS.SetRotation(FQuat::Slerp(FQuat::Identity, Turn, NeckShare) * NeckCS.GetRotation());
		SetComponentSpace(Pose, Neck, NeckCS);

		// Then the head, the rest of the way to the same goal.
		FTransform HeadCS = ComponentSpace(Pose, Head);
		const FVector FaceNow = HeadCS.TransformVectorNoScale(HeadFace).GetSafeNormal();
		HeadCS.SetRotation(FQuat::FindBetweenNormals(FaceNow, Goal) * HeadCS.GetRotation());
		SetComponentSpace(Pose, Head, HeadCS);
	}

	void Reach(FCompactPose& Pose, int32 Side, const FVector& Target, float Weight)
	{
		using namespace WrestleAnimNS;
		if (!Upper[Side].IsValid() || !Lower[Side].IsValid() || !Hand[Side].IsValid())
		{
			return;
		}
		FTransform UpperCS = ComponentSpace(Pose, Upper[Side]);
		FTransform LowerCS = ComponentSpace(Pose, Lower[Side]);
		FTransform HandCS = ComponentSpace(Pose, Hand[Side]);
		const FVector Effector = FMath::Lerp(HandCS.GetLocation(), Target, static_cast<double>(Weight));

		// The elbow keeps bending the way the clip bends it: aim it further out along its own bend.
		const FVector Elbow = LowerCS.GetLocation();
		const FVector JointTarget = Elbow + (Elbow - 0.5 * (UpperCS.GetLocation() + HandCS.GetLocation()));

		AnimationCore::SolveTwoBoneIK(UpperCS, LowerCS, HandCS, JointTarget, Effector, false, 1.0, 1.0);
		SetComponentSpace(Pose, Upper[Side], UpperCS);
		SetComponentSpace(Pose, Lower[Side], LowerCS);
		SetComponentSpace(Pose, Hand[Side], HandCS);
	}

	/* TURN A HAND: the frame its fingers and knuckles make now (fingers from the wrist to the
	   middle finger's root, the knuckle line from the little finger's root to the index finger's)
	   is turned onto the wanted one. Measured from the bones, so it needs no knowledge of how
	   this skeleton's hand bone happens to be oriented. */
	void Aim(FCompactPose& Pose, int32 Side, const FVector& FingersCS, const FVector& IndexSideCS, float Weight)
	{
		using namespace WrestleAnimNS;
		if (!Hand[Side].IsValid() || !MiddleRoot[Side].IsValid() || !IndexRoot[Side].IsValid() || !PinkyRoot[Side].IsValid())
		{
			return;
		}
		FTransform HandCS = ComponentSpace(Pose, Hand[Side]);
		const FVector Fingers = (ComponentSpace(Pose, MiddleRoot[Side]).GetLocation() - HandCS.GetLocation()).GetSafeNormal();
		FVector Knuckles = ComponentSpace(Pose, IndexRoot[Side]).GetLocation() - ComponentSpace(Pose, PinkyRoot[Side]).GetLocation();
		Knuckles = (Knuckles - Fingers * FVector::DotProduct(Knuckles, Fingers)).GetSafeNormal();
		const FVector WantFingers = FingersCS.GetSafeNormal();
		FVector WantKnuckles = IndexSideCS - WantFingers * FVector::DotProduct(IndexSideCS, WantFingers);
		WantKnuckles = WantKnuckles.GetSafeNormal();
		if (Fingers.IsNearlyZero() || Knuckles.IsNearlyZero() || WantFingers.IsNearlyZero() || WantKnuckles.IsNearlyZero())
		{
			return;
		}
		const FQuat Now = FRotationMatrix::MakeFromXY(Fingers, Knuckles).ToQuat();
		const FQuat Want = FRotationMatrix::MakeFromXY(WantFingers, WantKnuckles).ToQuat();
		const FQuat Turn = FQuat::Slerp(FQuat::Identity, Want * Now.Inverse(), Weight);
		HandCS.SetRotation((Turn * HandCS.GetRotation()).GetNormalized());
		SetComponentSpace(Pose, Hand[Side], HandCS);
	}

	/* THE INTERLOCKED GRIP. First the clip's fingers give way to the skeleton's own still pose (so
	   they stop flexing as the wrestlers strain); then, from the hand's frame as it is now, each
	   finger fans a little and curls into the palm, joint by joint, over the back of the hand it
	   holds. Which side the palm is on follows from the hand: with the fingers' line F and the
	   knuckle line K (little finger to index), F x K points into a right palm and out of a left. */
	void Grip(FCompactPose& Pose, int32 Side, float Weight, const FGripHand* Held)
	{
		using namespace WrestleAnimNS;
		if (!Hand[Side].IsValid() || !MiddleRoot[Side].IsValid() || !IndexRoot[Side].IsValid() || !PinkyRoot[Side].IsValid())
		{
			return;
		}
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		for (int32 F = 0; F < 5; ++F)
		{
			for (int32 S = 0; S < 3; ++S)
			{
				const FCompactPoseBoneIndex B(FingerAt[Side][F][S]);
				if (B.IsValid())
				{
					Pose[B].SetRotation(FQuat::Slerp(Pose[B].GetRotation(), Bones.GetRefPoseTransform(B).GetRotation(), Weight).GetNormalized());
				}
			}
		}
		const FTransform HandCS = ComponentSpace(Pose, Hand[Side]);
		const FVector Fing = (ComponentSpace(Pose, MiddleRoot[Side]).GetLocation() - HandCS.GetLocation()).GetSafeNormal();
		FVector Knuck = ComponentSpace(Pose, IndexRoot[Side]).GetLocation() - ComponentSpace(Pose, PinkyRoot[Side]).GetLocation();
		Knuck = (Knuck - Fing * FVector::DotProduct(Knuck, Fing)).GetSafeNormal();
		if (Fing.IsNearlyZero() || Knuck.IsNearlyZero())
		{
			return;
		}
		const FVector Across = FVector::CrossProduct(Fing, Knuck).GetSafeNormal();
		const FVector Palm = Side == 1 ? Across : -Across;
		const FVector CurlAxis = FVector::CrossProduct(Fing, Palm).GetSafeNormal();   // + turns a finger into the palm
		// Spread wide enough for the other hand's fingers to fit between.
		static const float SpreadDeg[4] = { 11.0f, 4.0f, -4.0f, -11.0f };   // index, middle, ring, little: + toward the index side
		const float Ease = FMath::Min(1.0f, DeltaT * 10.0f);
		for (int32 F = 0; F < 4; ++F)
		{
			const FCompactPoseBoneIndex B0(FingerAt[Side][F][0]), B1(FingerAt[Side][F][1]), B2(FingerAt[Side][F][2]);
			if (!B0.IsValid() || !B1.IsValid() || !B2.IsValid())
			{
				continue;
			}
			FTransform C0 = ComponentSpace(Pose, B0);
			C0.SetRotation((FQuat(Across, FMath::DegreesToRadians(SpreadDeg[F] * Weight)) * C0.GetRotation()).GetNormalized());
			SetComponentSpace(Pose, B0, C0);

			/* THE FIT. With no hand to hold, the fixed curl. Holding one: try knuckle bends 0-90 and
			   middle-joint bends 0-90 (the end joint follows at 0.6), and keep the one that wraps
			   furthest without any part of the finger inside the held hand's palm or fingers. All
			   three joints turn about the same axis, so where the finger lands is exact. */
			double Want0 = 75.0, Want1 = 60.0;
			if (Held)
			{
				const FVector J0 = ComponentSpace(Pose, B0).GetLocation();
				const FVector X1 = ComponentSpace(Pose, B1).GetLocation();
				const FVector X2 = ComponentSpace(Pose, B2).GetLocation();
				const FVector Tip = X2 + (X2 - X1) * 0.85;
				double BestCost = 1.0e9;
				// A grip, never a fist (Walt, 2026-12-05: in the video both hands closed into fists and
				// he held "some severed fingers"): the knuckle bends 35-85, the middle joint 15-60.
				for (double A0 = 35.0; A0 <= 85.0; A0 += 10.0)
				{
					const FQuat Q0(CurlAxis, FMath::DegreesToRadians(A0));
					const FVector P1 = J0 + Q0.RotateVector(X1 - J0);
					for (double A1 = 15.0; A1 <= 60.0; A1 += 15.0)
					{
						const FVector P2 = P1 + FQuat(CurlAxis, FMath::DegreesToRadians(A0 + A1)).RotateVector(X2 - X1);
						const FVector P3 = P2 + FQuat(CurlAxis, FMath::DegreesToRadians(A0 + 1.6 * A1)).RotateVector(Tip - X2);
						const FVector Points[6] = { (J0 + P1) * 0.5, P1, (P1 + P2) * 0.5, P2, (P2 + P3) * 0.5, P3 };
						double Pen = 0.0;
						for (const FVector& P : Points)
						{
							Pen += FMath::Max(0.0, Held->Inside(P));
						}
						const double Cost = Pen * 100.0 - (A0 + A1) * 0.05;
						if (Cost < BestCost)
						{
							BestCost = Cost;
							Want0 = A0;
							Want1 = A1;
						}
					}
				}
			}
			Bend[Side][F][0] = FMath::Lerp(Bend[Side][F][0], static_cast<float>(Want0), Ease);   // eased: no flicker between frames
			Bend[Side][F][1] = FMath::Lerp(Bend[Side][F][1], static_cast<float>(Want1), Ease);
			const float Turns[3] = { Bend[Side][F][0], Bend[Side][F][1], 0.6f * Bend[Side][F][1] };
			const FCompactPoseBoneIndex Chain[3] = { B0, B1, B2 };
			for (int32 S = 0; S < 3; ++S)
			{
				FTransform CS = ComponentSpace(Pose, Chain[S]);
				CS.SetRotation((FQuat(CurlAxis, FMath::DegreesToRadians(Turns[S] * Weight)) * CS.GetRotation()).GetNormalized());
				SetComponentSpace(Pose, Chain[S], CS);
			}
		}
		// The thumb: a light curl in, along the edge of the other's hand.
		for (int32 S = 1; S < 3; ++S)
		{
			const FCompactPoseBoneIndex B(FingerAt[Side][4][S]);
			if (B.IsValid())
			{
				FTransform CS = ComponentSpace(Pose, B);
				CS.SetRotation((FQuat(CurlAxis, FMath::DegreesToRadians(20.0f * Weight)) * CS.GetRotation()).GetNormalized());
				SetComponentSpace(Pose, B, CS);
			}
		}
	}

	FGripHand GripHand[2];
	float Bend[2][4][2] = {};
	float DeltaT = 0.016f;
	TMap<FName, float> FaceCurves;
	int32 FingerAt[2][5][3] = {};   // compact pose indices, INDEX_NONE where the skeleton lacks the bone
	float GripWeight[2] = { 0.0f, 0.0f };

	FVector LookTarget = FVector::ZeroVector;
	float LookWeight = 0.0f;
	FVector AimFingers[2] = { FVector::UpVector, FVector::UpVector };
	FVector AimIndexSide[2] = { FVector::RightVector, FVector::RightVector };
	float AimWeight[2] = { 0.0f, 0.0f };
	FVector ReachTarget[2] = { FVector::ZeroVector, FVector::ZeroVector };
	float ReachWeight[2] = { 0.0f, 0.0f };
	FVector ClipHand[2] = { FVector::ZeroVector, FVector::ZeroVector };
	bool bMeasured = false;

	bool bCached = false;
	uint16 CachedSerial = 0;
	FCompactPoseBoneIndex Neck = FCompactPoseBoneIndex(INDEX_NONE);
	FCompactPoseBoneIndex Head = FCompactPoseBoneIndex(INDEX_NONE);
	FCompactPoseBoneIndex Upper[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FCompactPoseBoneIndex Lower[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FCompactPoseBoneIndex Hand[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FCompactPoseBoneIndex MiddleRoot[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FCompactPoseBoneIndex IndexRoot[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FCompactPoseBoneIndex PinkyRoot[2] = { FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE) };
	FVector HeadFace = FVector(0.0, 1.0, 0.0);
};

UWrestleAnimInstance::UWrestleAnimInstance(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FAnimInstanceProxy* UWrestleAnimInstance::CreateAnimInstanceProxy()
{
	return new FWrestleProxy(this);
}
