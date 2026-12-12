#pragma once

#include "Math/Vector.h"

class ACharacter;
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
	bool HasCourtyardFloor(const ACharacter& Character, const FVector& Point);
	void ConstrainBodies(USkeletalMeshComponent& Visual, FName Pelvis, const FVector& Correction,
		float SpeedLimit, double LiftLimit);
}
