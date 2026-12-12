#pragma once

#include "Math/Vector.h"

class ACharacter;

namespace ScapegoatRagdoll
{
	bool FindStandingSpot(const ACharacter& Character, const FVector& BodyPoint, FVector& Spot);
}
