#include "ScapegoatPlayground.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"

namespace
{
	const FLinearColor CleanImpact(0.39f, 0.97f, 0.77f);
	const FLinearColor BracedImpact(0.98f, 0.69f, 0.20f);
	constexpr float MinimumRunout = 78.f;
}

bool AScapegoatPlayground::IsCharacterDown(const ACharacter& Character) const
{
	const FRecovery* State = Recovery.Find(&Character);
	return State && GetWorld()->GetTimeSeconds() < State->DownUntil;
}

bool AScapegoatPlayground::IsCharacterBraced(const ACharacter& Character) const
{
	const FRecovery* State = Recovery.Find(&Character);
	return State && GetWorld()->GetTimeSeconds() < State->BracedUntil;
}

bool AScapegoatPlayground::ResolveFocusedCharacterHit(ACharacter& Target, const FVector& Direction,
	float ClosingSpeed, float Alignment, bool& bGuardInterrupted)
{
	const float Directness = FMath::GetMappedRangeValueClamped(FVector2f(0.74f, 1.f), FVector2f(0.32f, 1.f), Alignment);
	const float Power = ClosingSpeed * Directness;
	const bool bGlancing = Alignment < 0.93f;
	return ResolveDynamicHit(Target, Direction, Power, Goat, !bGlancing || Power >= 350.f, true, bGuardInterrupted, bGlancing);
}

bool AScapegoatPlayground::ResolvePropCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, const AActor* Prop)
{
	if (!bFocusedHeadbutt)
	{
		return false;
	}
	const float Relative = FMath::Max(0.f, ClosingSpeed - static_cast<float>(FVector::DotProduct(Target.GetVelocity(), Direction)));
	bool bInterrupted = false;
	ResolveDynamicHit(Target, Direction, Relative, Prop, Relative >= 390.f, false, bInterrupted);
	if (bInterrupted)
	{
		RoundAudio->PlayInterruption(true);
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG20 prop contact: %s to %s, relative %.0f cm/s, interrupted=%d"),
		*GetNameSafe(Prop), *Target.GetName(), Relative, bInterrupted);
	return true;
}

bool AScapegoatPlayground::ResolveDynamicHit(ACharacter& Target, const FVector& Direction, float Power, const AActor* Source,
	bool bCanInterrupt, bool bCanRelay, bool& bInterrupted, bool bGlancing)
{
	const double Now = GetWorld()->GetTimeSeconds();
	UCharacterMovementComponent* Movement = Target.GetCharacterMovement();
	if (IsCharacterBraced(Target) || !Movement->IsMovingOnGround())
	{
		ShowFeedback(IsCharacterDown(Target) ? TEXT("DOWN ALREADY") : TEXT("BRACED"), BracedImpact);
		UE_LOG(LogKingdomJam, Display, TEXT("SG20 impact resisted by %s"), *Target.GetName());
		return false;
	}

	const bool bGuard = GetGuardIndex(Target) != INDEX_NONE;
	const bool bGuardRelay = Source == Guard.Get() || Source == PatrolGuard.Get();
	const float TransferScale = bGuardRelay ? 0.64f : 1.f;
	bInterrupted = bGuard && bCanInterrupt && TryInterruptGuard(Target);
	const float Strength = FMath::Clamp(Power / FullMomentumSpeed, 0.f, 1.f);
	if (Power < KnockdownClosingSpeed)
	{
		Movement->AddImpulse(Direction * FMath::Lerp(115.f, 380.f, Strength) * TransferScale, true);
		PlayVisualImpact(Target, Direction, 0.48f + Strength * 0.40f);
		if (bInterrupted)
		{
			Recovery.FindOrAdd(&Target).BracedUntil = Now + RecoveryGraceSeconds;
		}
		const TCHAR* HitMessage = bInterrupted ? TEXT("STRIKE INTERRUPTED")
			: bGlancing ? TEXT("GLANCING BUMP") : Power < 270.f ? TEXT("LIGHT SHOVE") : TEXT("CLEAN SHOVE");
		ShowFeedback(HitMessage, CleanImpact);
		UE_LOG(LogKingdomJam, Display, TEXT("SG20 shove: %s, closing power %.0f"), *Target.GetName(), Power);
		return false;
	}

	const UCapsuleComponent* Capsule = Target.GetCapsuleComponent();
	const FVector From = Target.GetActorLocation() + FVector(0.f, 0.f, 6.f);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() - 3.f,
		Capsule->GetScaledCapsuleHalfHeight() - 5.f);
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obstacles.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatImpactClearance), false, &Target);
	if (Source)
	{
		Query.AddIgnoredActor(Source);
	}
	FHitResult Hit;
	const bool bObstructed = GetWorld()->SweepSingleByObjectType(Hit, From, From + Direction * ObstacleProbe,
		FQuat::Identity, Obstacles, Body, Query);
	const float Runout = bObstructed ? Hit.Distance : ObstacleProbe;
	const bool bChecked = bObstructed && Runout < MinimumRunout;
	const float Speed = FMath::Lerp(520.f, 1050.f, Strength)
		* FMath::GetMappedRangeValueClamped(FVector2f(0.f, ObstacleProbe), FVector2f(0.14f, 1.f), Runout) * TransferScale;
	const float Lift = bChecked ? 0.f : FMath::Lerp(90.f, 175.f, Strength) * TransferScale;

	FRecovery& State = Recovery.FindOrAdd(&Target);
	State.DownUntil = Now + KnockdownSeconds;
	State.BracedUntil = State.DownUntil + RecoveryGraceSeconds;
	Movement->StopMovementImmediately();
	if (bChecked)
	{
		Movement->AddImpulse(Direction * FMath::Min(Speed, 225.f), true);
	}
	else
	{
		if (bCanRelay && bGuard)
		{
			GuardFlights.Add({ &Target, Target.GetActorLocation(), Now });
		}
		Target.LaunchCharacter(Direction * Speed + FVector(0.f, 0.f, Lift), true, true);
	}
	PlayVisualImpact(Target, Direction, 1.f, 0.f, KnockdownSeconds);
	ShowFeedback(bChecked ? TEXT("IMPACT CHECKED BY COVER") : bInterrupted ? TEXT("GUARD DOWN!  STRIKE STOPPED") : TEXT("KNOCKDOWN!"), CleanImpact);
	UE_LOG(LogKingdomJam, Display, TEXT("SG20 knockdown: %s, closing power %.0f, runout %.0f cm, shove %.0f cm/s, lift %.0f cm/s, checked=%d"),
		*Target.GetName(), Power, Runout, bChecked ? FMath::Min(Speed, 225.f) : Speed, Lift, bChecked);
	return true;
}
