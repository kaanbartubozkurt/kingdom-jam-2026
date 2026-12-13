#include "ScapegoatFullGame.h"

#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"

namespace
{
	constexpr float SlamRadius = 115.f;
	constexpr float FartRadius = 180.f;
	constexpr double FartCooldown = 10.0;
	const FLinearColor PuffFeedback(0.58f, 0.83f, 0.32f);
	const FLinearColor SlamFeedback(0.96f, 0.72f, 0.33f);
}

double AScapegoatFullGame::GetRoyalFartCooldownRemaining() const
{
	return bRoyalFartEnabled ? FMath::Max(0.0, NextRoyalFartAt - GetWorld()->GetTimeSeconds()) : 0.0;
}

void AScapegoatFullGame::TryRoyalFart()
{
	if (!bRoyalFartEnabled || !IsValid(Goat) || GetRoundState() != EScapegoatRound::Playing
		|| Goat->IsGoatcatcherStunned() || GetTimeRemaining() <= 0.f || GetWorld()->IsPaused() || GetRoyalFartCooldownRemaining() > 0.0)
	{
		return;
	}
	NextRoyalFartAt = GetWorld()->GetTimeSeconds() + FartCooldown;
	const FVector Origin = Goat->GetActorLocation() - FVector(0, 0, 13);
	const FVector Rear = -Goat->GetActorForwardVector();
	static const FName Tail(TEXT("tail"));
	const USkeletalMeshComponent* Mesh = Goat->GetMesh();
	const FVector Rump = Mesh && Mesh->DoesSocketExist(Tail) ? Mesh->GetSocketLocation(Tail) : Origin + Rear * 32.;
	const FVector Gas = Rump + Rear * 8. - FVector(0, 0, 4);
	PresentBurst(EScapegoatBurst::RoyalGas, Gas, Rear);
	RoundAudio->PlayRoyalPuff(Gas);
	ApplyComedyPulse(Origin, FartRadius, 620.f, nullptr);
	ShowFeedback(TEXT("ROYAL FART!"), PuffFeedback);
}

void AScapegoatFullGame::OnAirSlamImpact(const FHitResult& Hit)
{
	const FVector Origin = Hit.ImpactPoint + FVector(0, 0, 24);
	PresentBurst(EScapegoatBurst::Slam, Hit.ImpactPoint + Hit.ImpactNormal * 4.);
	RoundAudio->PlayAirSlamImpact(Hit.ImpactPoint);
	ApplyComedyPulse(Origin, SlamRadius, 720.f, &Hit);
	ShowFeedback(TEXT("AIR SLAM!"), SlamFeedback);
	UE_LOG(LogKingdomJam, Display, TEXT("SG35 air slam contact %s at %.2fs: point %s normal %s"),
		*GetNameSafe(Hit.GetActor()), GetElapsed(), *Hit.ImpactPoint.ToCompactString(), *Hit.ImpactNormal.ToCompactString());
}

void AScapegoatFullGame::ApplyComedyPulse(const FVector& Origin, float Radius, float PropSpeed, const FHitResult* SlamHit)
{
	FCollisionObjectQueryParams Targets(ECC_PhysicsBody);
	if (!SlamHit)
	{
		Targets.AddObjectTypesToQuery(ECC_Pawn);
	}
	const FCollisionQueryParams AreaQuery(SCENE_QUERY_STAT(ScapegoatComedyPulse), false, Goat);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, Targets,
		FCollisionShape::MakeSphere(Radius), AreaQuery);
	FCollisionObjectQueryParams Cover(ECC_WorldStatic);
	Cover.AddObjectTypesToQuery(ECC_WorldDynamic);
	Cover.AddObjectTypesToQuery(ECC_PhysicsBody);
	TSet<AActor*, DefaultKeyFuncs<AActor*>, TInlineSetAllocator<8>> Pushed;
	int32 Bodies = 0;
	int32 Characters = 0;

	const auto Push = [&](UPrimitiveComponent* Body, bool bDirect)
	{
		AActor* Actor = IsValid(Body) ? Body->GetOwner() : nullptr;
		if (!IsValid(Actor) || Actor == Goat || Pushed.Contains(Actor)
			|| !Actor->GetActorEnableCollision() || !Body->IsQueryCollisionEnabled())
		{
			return;
		}
		ACharacter* Character = Cast<ACharacter>(Actor);
		const bool bProp = !Character && Body->GetCollisionObjectType() == ECC_PhysicsBody
			&& Body->IsSimulatingPhysics();
		if (!bProp)
		{
			if (!Character || Body != Character->GetCapsuleComponent()
				|| (Character != King.Get() && Character != Guard.Get() && Character != PatrolGuard.Get() && Character != Goatcatcher.Get())
				|| (Character == King.Get() && DrivesKingForSequence())
				|| IsCharacterBraced(*Character) || !Character->GetCharacterMovement()->IsMovingOnGround())
			{
				return;
			}
		}

		FVector Closest = Body->GetComponentLocation();
		FVector Surface;
		const float SurfaceDistance = Body->GetClosestPointOnCollision(Origin, Surface);
		if (SurfaceDistance > 0.f)
		{
			Closest = Surface;
		}
		const float Distance = SurfaceDistance >= 0.f ? SurfaceDistance : FVector::Dist(Origin, Closest);
		const float Weight = bDirect ? 1.f : FMath::Clamp(1.f - Distance / Radius, 0.f, 1.f);
		if (Weight <= .02f)
		{
			return;
		}
		FCollisionQueryParams Sight = AreaQuery;
		Sight.AddIgnoredActor(Actor);
		if (!bDirect && GetWorld()->LineTraceTestByObjectType(Origin, Closest, Cover, Sight))
		{
			return;
		}
		FVector Direction = (Body->GetComponentLocation() - Origin).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = Goat->GetActorForwardVector().GetSafeNormal2D();
		}
		Pushed.Add(Actor);
		if (Character)
		{
			// A shuffle through the ordinary movement component leaves the warning and recovery state in control.
			const float Existing = FVector::DotProduct(Character->GetVelocity(), Direction);
			const float Speed = FMath::Clamp(270.f - FMath::Max(0.f, Existing), 0.f, 260.f * FMath::Sqrt(Weight));
			if (Speed > 0.f)
			{
				InterruptGoatcatcher(*Character, TEXT("Royal Fart"));
				Character->GetCharacterMovement()->AddImpulse(Direction * Speed, true);
				if (Character != King.Get() || King->GetDemonstrationState() != EScapegoatKingState::Telegraph)
				{
					PlayVisualImpact(*Character, Direction, .45f);
				}
				++Characters;
			}
			return;
		}

		const float MassScale = FMath::Clamp(FMath::Sqrt(14.f / FMath::Max(1.f, Body->GetMass())), .28f, 1.2f);
		const float Existing = FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Direction);
		const float Speed = FMath::Clamp(790.f - FMath::Max(0.f, Existing), 0.f, PropSpeed * Weight * MassScale);
		if (Speed > 0.f)
		{
			ApplyPropHeadbuttImpulse(*Body, (Direction + FVector(0, 0, SlamHit ? .18 : .12)) * Speed, NAME_None);
			++Bodies;
		}
	};

	if (SlamHit)
	{
		Push(SlamHit->GetComponent(), true);
	}
	for (const FOverlapResult& Overlap : Overlaps)
	{
		Push(Overlap.GetComponent(), false);
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG35 %s pulse at %.2fs: %d bodies, %d characters"),
		SlamHit ? TEXT("slam") : TEXT("fart"), GetElapsed(), Bodies, Characters);
}
