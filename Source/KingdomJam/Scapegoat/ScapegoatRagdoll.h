#pragma once

#include "Math/Transform.h"

class ACharacter;
class UAnimInstance;
class UAnimSequence;
class UAnimMontage;
class FName;
class USkeletalMeshComponent;

namespace ScapegoatRagdoll
{
	struct FKnockdownTuning
	{
		float DownSeconds;
		float SpeedScale;
		float LiftScale;
		float SpinScale;
	};

	bool FindStandingSpot(const ACharacter& Character, const FVector& BodyPoint, FVector& Spot);
	bool FindGetUpSpot(const ACharacter& Character, const UAnimSequence* Sequence, const FTransform& MeshRest,
		FName PelvisBone, FName HeadBone, bool bFaceDown, const FVector* Fallback, FVector& Spot, FRotator& Yaw);
	void CaptureGetUpPose(UAnimInstance& Animation, FName SnapshotName, const FTransform& MeshWorld,
		const FVector& WorldOffset = FVector::ZeroVector);
	double GetLowestMeshPoint(USkeletalMeshComponent& Visual, const FVector& Normal = FVector::UpVector);
	float GetGroundingWeight(const UAnimInstance& Animation, const UAnimMontage* Montage, float SnapshotWeight);
	void GroundGetUpPose(ACharacter& Character, const FTransform& MeshRest, float Weight, double& PreviousOffset,
		double FloorTolerance = 1.);
	bool HasCourtyardFloor(const ACharacter& Character, const FVector& Point);
	void ConstrainBodies(USkeletalMeshComponent& Visual, FName Pelvis, const FVector& Correction,
		float SpeedLimit, double LiftLimit);
}
