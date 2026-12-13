#include "ScapegoatCourtyard.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "ScapegoatGuard.h"
#include "ScapegoatRagdoll.h"

namespace
{
	const FName CourtyardBoundaryTag(TEXT("CourtyardBoundary"));
	constexpr double ReturnProbeInterval = .25;
	constexpr double BlockedRouteWait = 1.15;
	constexpr double WalkingReturnLimit = 7.5;
	constexpr double AirborneReturnLimit = 2.5;
	constexpr double WaypointReach = 28.;
}

TOptional<FVector> AScapegoatCourtyard::FindGuardReturnWaypoint(const ACharacter& Attacker) const
{
	const UCapsuleComponent& Capsule = *Attacker.GetCapsuleComponent();
	const FVector Here = Attacker.GetActorLocation();
	const double Inset = Capsule.GetScaledCapsuleRadius() + 65.;
	const FBox2D Inside = GuardRingBounds.ExpandBy(-Inset);
	const FVector2D Near = Inside.GetClosestPointTo(FVector2D(Here));
	const FVector Direct(Near.X, Near.Y, Here.Z);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight() - 6.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardReturn), false, &Attacker);
	const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
	// Give the walk probe part of the movement component's step height so a
	// shallow change in the landscape does not look like a vertical fence.
	const FVector StepAllowance(0., 0., Attacker.GetCharacterMovement()->MaxStepHeight * .5);
	const auto Clear = [&](const FVector& From, const FVector& To)
	{
		return ScapegoatRagdoll::HasCourtyardFloor(Attacker, To)
			&& !GetWorld()->SweepTestByChannel(From + StepAllowance, To + StepAllowance, FQuat::Identity,
				Capsule.GetCollisionObjectType(), Shape, Query, Responses);
	};
	if (Clear(Here, Direct))
	{
		return Direct;
	}

	// Follow the outside of the nearest fence run, then cross only at a capsule-clear gap.
	const FVector2D Beyond = FVector2D(Here) - GuardRingBounds.GetClosestPointTo(FVector2D(Here));
	if (Beyond.IsNearlyZero())
	{
		return {};
	}
	const bool bSideFence = FMath::Abs(Beyond.X) >= FMath::Abs(Beyond.Y);
	const FVector Along = bSideFence ? FVector::RightVector : FVector::ForwardVector;
	for (double Detour = 110.; Detour <= 990.; Detour += 110.)
	{
		for (double Side : { -1., 1. })
		{
			const FVector Approach = Here + Along * (Side * Detour);
			const FVector2D Across = Inside.GetClosestPointTo(FVector2D(Approach));
			const FVector Entry(Across.X, Across.Y, Here.Z);
			if (Clear(Here, Approach) && Clear(Approach, Entry))
			{
				return Approach;
			}
		}
	}
	return {};
}

bool AScapegoatCourtyard::TryReturnGuardToClearFloor(ACharacter& Attacker, const FVector& Post) const
{
	const FBox2D Inside = GuardRingBounds.ExpandBy(-125.);
	const FVector2D Near = Inside.GetClosestPointTo(FVector2D(Attacker.GetActorLocation()));
	const FVector2D Center = Inside.GetCenter();
	const FVector Nearby(Near.X, Near.Y, Post.Z);
	for (const FVector& Candidate : { Nearby, Post, FVector(Center.X, Center.Y, Post.Z),
		Post + FVector(175., 0., 0.), Post - FVector(175., 0., 0.),
		Post + FVector(0., 175., 0.), Post - FVector(0., 175., 0.),
		FVector(Center.X, Center.Y - 420., Post.Z), FVector(Center.X, Center.Y + 420., Post.Z) })
	{
		FVector Spot;
		if (ScapegoatRagdoll::FindStandingSpot(Attacker, Candidate, Spot)
			&& GuardRingBounds.ExpandBy(-75.).IsInsideOrOn(FVector2D(Spot))
			&& ScapegoatRagdoll::HasCourtyardFloor(Attacker, Spot))
		{
			Attacker.GetCharacterMovement()->StopMovementImmediately();
			Attacker.TeleportTo(Spot, Attacker.GetActorRotation(), false, true);
			Attacker.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			return true;
		}
	}
	return false;
}

bool AScapegoatCourtyard::UpdateGuardReturn(ACharacter& Attacker, const FVector& Post)
{
	if (!GuardRingBounds.bIsValid)
	{
		return false;
	}
	const UCharacterMovementComponent& Movement = *Attacker.GetCharacterMovement();
	const AActor* Floor = Movement.CurrentFloor.HitResult.GetActor();
	const bool bOnFence = Movement.IsMovingOnGround() && Floor && Floor->ActorHasTag(CourtyardBoundaryTag);
	const FVector Here = Attacker.GetActorLocation();
	const TWeakObjectPtr<ACharacter> Key(&Attacker);
	if ((!bOnFence && GuardRingBounds.IsInsideOrOn(FVector2D(Here))) || IsCharacterDown(Attacker)
		|| IsGuardWindingUp(Attacker))
	{
		ReturningGuards.Remove(Key);
		return false;
	}

	// Let the existing hit and get-up play out before overriding patrol or pursuit input.
	const bool bGrounded = Movement.IsMovingOnGround();
	const double Now = GetWorld()->GetTimeSeconds();
	FGuardReturn* State = ReturningGuards.Find(Key);
	if (!State)
	{
		State = &ReturningGuards.Add(Key);
		State->StartedAt = Now;
		State->LastClearRouteAt = Now;
	}
	if (bGrounded)
	{
		Attacker.ConsumeMovementInputVector();
	}
	if (Now >= State->NextProbeAt)
	{
		State->NextProbeAt = Now + ReturnProbeInterval;
		State->Waypoint = bGrounded ? FindGuardReturnWaypoint(Attacker) : TOptional<FVector>();
		if (State->Waypoint.IsSet())
		{
			State->LastClearRouteAt = Now;
		}
		const double Age = Now - State->StartedAt;
		const bool bTimedOut = bGrounded
			? Age >= WalkingReturnLimit || Now - State->LastClearRouteAt >= BlockedRouteWait
			: Age >= AirborneReturnLimit;
		if (bTimedOut && TryReturnGuardToClearFloor(Attacker, Post))
		{
			UE_LOG(LogKingdomJam, Display, TEXT("Guard %s returned from outside along a clearance-checked reset"),
				*Attacker.GetName());
			ReturningGuards.Remove(Key);
			return true;
		}
	}
	if (State->Waypoint.IsSet() && FVector::DistSquared2D(Here, *State->Waypoint) > FMath::Square(WaypointReach))
	{
		const FVector Direction = (*State->Waypoint - Here).GetSafeNormal2D();
		if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Attacker))
		{
			Skeletal->FaceBetweenAttacks(Direction * 100.);
		}
		Attacker.AddMovementInput(Direction);
	}
	return true;
}
