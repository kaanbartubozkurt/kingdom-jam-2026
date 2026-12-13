#include "ScapegoatCourtyard.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatGuard.h"
#include "ScapegoatKing.h"
#include "ScapegoatRagdoll.h"

namespace
{
	const FLinearColor CleanImpact(0.39f, 0.97f, 0.77f);
	const FLinearColor BracedImpact(0.98f, 0.69f, 0.20f);
	const FLinearColor DynamicRelayColor(0.38f, 0.96f, 0.78f);
	constexpr float MinimumRunout = 78.f;
}

void AScapegoatCourtyard::ConfigureDynamicImpacts()
{
	HeadbuttRadius = 42.f;
	ImpactDirectionBlend = 0.18f;
	MaxMomentumPropImpulse = 2050.f;
	PropImpulseLift = 0.10f;
	bShowPropRelay = true;
}

bool AScapegoatCourtyard::IsCharacterDown(const ACharacter& Character) const
{
	if (const AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Character); Skeletal && Skeletal->IsPhysicallyDown())
	{
		return true;
	}
	const FRecovery* State = Recovery.Find(&Character);
	return State && GetWorld()->GetTimeSeconds() < State->DownUntil;
}

bool AScapegoatCourtyard::IsCharacterBraced(const ACharacter& Character) const
{
	if (bComedyPhysics && &Character == King.Get() && (King->IsRoyalRagdoll() || King->IsImpactRecoveryLocked()))
	{
		return true;
	}
	const FRecovery* State = Recovery.Find(&Character);
	return (State && GetWorld()->GetTimeSeconds() < State->BracedUntil) || IsCharacterDown(Character);
}

bool AScapegoatCourtyard::ResolveFocusedCharacterHit(ACharacter& Target, const FVector& Direction,
	float ClosingSpeed, float Alignment, bool bFastApproach, bool& bGuardInterrupted)
{
	const float Directness = FMath::GetMappedRangeValueClamped(FVector2f(0.74f, 1.f), FVector2f(0.32f, 1.f), Alignment);
	const float Power = ClosingSpeed * Directness;
	const bool bGlancing = Alignment < .86f;
	// Closing speed already measures approach towards the actual target. The
	// additional angle penalty still controls transferred force and shallow clips.
	const float KnockdownSpeed = bGlancing ? Power : ClosingSpeed;
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG26 focused hit %s: closing=%.0f alignment=%.3f power=%.0f knockdown speed=%.0f"),
		*Target.GetName(), ClosingSpeed, Alignment, Power, KnockdownSpeed);
	return ResolveDynamicHit(Target, Direction, Power, KnockdownSpeed, Goat,
		Alignment >= .93f || Power >= 350.f, true, bGuardInterrupted, bGlancing, bFastApproach);
}

bool AScapegoatCourtyard::ResolvePropCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, const AActor* Prop)
{
	if (!bFocusedHeadbutt || (&Target == King.Get() && DrivesKingForSequence()))
	{
		return false;
	}
	const float Relative = FMath::Max(0.f, ClosingSpeed - static_cast<float>(FVector::DotProduct(Target.GetVelocity(), Direction)));
	bool bInterrupted = false;
	ResolveDynamicHit(Target, Direction, Relative, Relative, Prop, Relative >= 390.f, false, bInterrupted);
	if (bInterrupted)
	{
		RoundAudio->PlayInterruption(true);
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG20 prop contact: %s to %s, relative %.0f cm/s, interrupted=%d"),
		*GetNameSafe(Prop), *Target.GetName(), Relative, bInterrupted);
	return true;
}

bool AScapegoatCourtyard::ResolveDynamicHit(ACharacter& Target, const FVector& Direction, float Power, float KnockdownSpeed, const AActor* Source,
	bool bCanInterrupt, bool bCanRelay, bool& bInterrupted, bool bGlancing, bool bFastApproach)
{
	const double Now = GetWorld()->GetTimeSeconds();
	UCharacterMovementComponent* Movement = Target.GetCharacterMovement();
	if (IsCharacterBraced(Target) || !Movement->IsMovingOnGround())
	{
		ShowFeedback(IsCharacterDown(Target) ? TEXT("DOWN ALREADY") : TEXT("BRACED"), BracedImpact);
		UE_LOG(LogKingdomJam, Display, TEXT("SG20 impact resisted by %s"), *Target.GetName());
		return false;
	}

	const bool bGuard = &Target == Guard.Get() || &Target == PatrolGuard.Get();
	const bool bGuardRelay = Source == Guard.Get() || Source == PatrolGuard.Get();
	const float TransferScale = bGuardRelay ? 0.64f : 1.f;
	const bool bKnockdown = KnockdownSpeed >= KnockdownClosingSpeed;
	const EScapegoatFestivalSave Save = Source != Goat ? EScapegoatFestivalSave::Prop
		: bKnockdown ? EScapegoatFestivalSave::Knockdown : EScapegoatFestivalSave::Headbutt;
	bInterrupted = bGuard && bCanInterrupt && StopGuardWarning(Target, Save);
	if (bFestivalDepth)
	{
		if (bGuard && (bCanInterrupt || bKnockdown))
		{
			OnGuardDisrupted(Target);
		}
		else if (&Target == King.Get() && bCanInterrupt)
		{
			TrackFestivalDisplacement(Source);
		}
	}
	const bool bRoyalSetback = bOrganicFestival && &Target == King.Get() && !DrivesKingForSequence()
		&& bCanInterrupt && Power >= 270.f && King->TryDelayApproach();
	if (bRoyalSetback)
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG28A king approach delayed by %s at %.2fs"),
			Source == Goat ? TEXT("headbutt") : TEXT("prop"), GetElapsed());
	}
	if (bGuard && (bInterrupted || bKnockdown))
	{
		RoundAudio->PlayPhysicalEffect(EScapegoatCue::GuardSurprise, Target.GetActorLocation(), .48f);
	}
	else if (&Target == King.Get() && Source != Goat && Power >= 270.f)
	{
		RoundAudio->PlayPhysicalEffect(EScapegoatCue::KingGrunt, Target.GetActorLocation(), .62f);
	}
	const float Strength = FMath::Clamp(Power / FullMomentumSpeed, 0.f, 1.f);
	if (!bKnockdown)
	{
		Movement->AddImpulse(Direction * FMath::Lerp(115.f, 380.f, Strength) * TransferScale, true);
		PlayVisualImpact(Target, Direction, 0.48f + Strength * 0.40f);
		if (bInterrupted)
		{
			Recovery.FindOrAdd(&Target).BracedUntil = Now + RecoveryGraceSeconds;
		}
		const TCHAR* HitMessage = bInterrupted ? TEXT("STRIKE INTERRUPTED") : bRoyalSetback ? TEXT("KING SIDETRACKED")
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
	AScapegoatKing* Royal = Cast<AScapegoatKing>(&Target);
	const bool bControlledRoyal = Royal && Royal->HasRoyalPresentation() && (bChecked || bGlancing);
	const bool bGroundedShove = bChecked || bControlledRoyal;
	const float Speed = FMath::Lerp(520.f, 1050.f, Strength)
		* FMath::GetMappedRangeValueClamped(FVector2f(0.f, ObstacleProbe), FVector2f(0.14f, 1.f), Runout) * TransferScale;
	const float Lift = bGroundedShove ? 0.f : FMath::Lerp(90.f, 175.f, Strength) * TransferScale;
	const FVector BaseLaunch = Direction * Speed + FVector(0.f, 0.f, Lift);
	AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Target);
	const bool bDropSpear = !bGroundedShove && !bGlancing;
	const bool bComedyDown = bComedyPhysics && (Skeletal || Royal) && bDropSpear
		&& !(Royal && IsFireWindingUp());
	const bool bBoost = bComedyDown && Source == Goat && bFastApproach;
	const float DownSeconds = bComedyDown ? ComedyDownSeconds : KnockdownSeconds;
	const ScapegoatRagdoll::FKnockdownTuning Comedy{
		DownSeconds, bBoost ? ComedyStrength : 1.f, bBoost ? ComedyLift : 1.f, bBoost ? ComedySpin : 1.f};
	const FVector RagdollLaunch = Direction * (Speed * Comedy.SpeedScale) + FVector(0, 0, Lift * Comedy.LiftScale);
	FVector Launch = BaseLaunch;
	if (bBoost)
	{
		// Check the longer capsule arc before falling back to it. The separate
		// ragdoll checks use the wider body shape and its shorter travel envelope.
		const float Gravity = FMath::Max(1.f, FMath::Abs(Movement->GetGravityZ()));
		const float Apex = FMath::Square(RagdollLaunch.Z) / (2.f * Gravity);
		const float Flight = 2.f * RagdollLaunch.Z / Gravity;
		const FVector ArcStart = From + FVector(0, 0, Apex * .5f);
		const FVector ArcEnd = ArcStart + Direction * (RagdollLaunch.Size2D() * (Flight + .14f));
		const FCollisionShape ArcBody = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() + 5.f,
			Capsule->GetScaledCapsuleHalfHeight() - 3.f + Apex * .5f);
		if (!GetWorld()->SweepTestByObjectType(ArcStart, ArcEnd, FQuat::Identity, Obstacles, ArcBody, Query)
			&& ScapegoatRagdoll::HasCourtyardFloor(Target, ArcEnd))
		{
			Launch = RagdollLaunch;
		}
	}

	FRecovery& State = Recovery.FindOrAdd(&Target);
	State.DownUntil = Now + DownSeconds;
	State.BracedUntil = State.DownUntil + RecoveryGraceSeconds;
	Movement->StopMovementImmediately();
	bool bRagdoll = false;
	if (bGroundedShove)
	{
		Movement->AddImpulse(Direction * FMath::Min(Speed, 225.f), true);
	}
	else
	{
		// In an existing relay lane the guard's capsule carries the original
		// momentum into the second guard. The skeletal fall still drops the spear.
		const ACharacter* Receiver = &Target == Guard.Get() ? PatrolGuard.Get() : Guard.Get();
		bool bRelayLane = false;
		if (bCanRelay && bGuard && IsValid(Receiver))
		{
			const FVector Delta = Receiver->GetActorLocation() - Target.GetActorLocation();
			const float Along = FVector::DotProduct(Delta, Direction);
			const float RelaySpeed = bBoost ? Launch.Size2D() : Speed;
			const float RelayLift = bBoost ? Launch.Z : Lift;
			const float RelayRange = RelaySpeed * (2.f * RelayLift / FMath::Abs(GetWorld()->GetGravityZ()) + .12f);
			const float RelayWidth = Capsule->GetScaledCapsuleRadius() + Receiver->GetCapsuleComponent()->GetScaledCapsuleRadius();
			bRelayLane = Along > 0.f && Along <= RelayRange + RelayWidth
				&& (Delta - Direction * Along).Size2D() <= RelayWidth + 24.f;
		}
		if (Skeletal && bDropSpear && !bRelayLane)
		{
			// A relay keeps its original capsule response when the second guard
			// is still in contact with the first.
			bRagdoll = Skeletal->TryStartGuardRagdoll(bComedyDown ? RagdollLaunch : Launch, Source == Goat ? Source : nullptr,
				bComedyDown ? &Comedy : nullptr);
		}
		// The fire warning checks the king's position at the burst. Keep the
		// established launch distance so the same sprint can clear the hazard.
		if (Royal && Source == Goat && !bGlancing && !IsFireWindingUp())
		{
			bRagdoll = Royal->TryStartRoyalRagdoll(bComedyDown ? RagdollLaunch : Launch, Source, bComedyDown ? &Comedy : nullptr);
		}
		if (!bRagdoll)
		{
			if (bCanRelay && bGuard)
			{
				TrackGuardFlight(Target);
			}
			Target.LaunchCharacter(Launch, true, true);
		}
	}
	if (Skeletal)
	{
		Skeletal->BeginKnockdown(BaseLaunch, DownSeconds, bDropSpear, bComedyDown);
	}
	if (!bRagdoll)
	{
		if (Royal && bComedyDown)
		{
			Royal->BeginComedyKnockdown(DownSeconds);
		}
		else
		{
			PlayVisualImpact(Target, Direction, 1.f, 0.f, bControlledRoyal ? 0.f : DownSeconds);
		}
	}
	ShowFeedback(bChecked ? TEXT("IMPACT CHECKED BY COVER") : bControlledRoyal ? TEXT("GLANCING BUMP")
		: bInterrupted ? TEXT("GUARD DOWN!  STRIKE STOPPED") : TEXT("KNOCKDOWN!"), CleanImpact);
	UE_LOG(LogKingdomJam, Display, TEXT("SG20 knockdown: %s, closing power %.0f, runout %.0f cm, shove %.0f cm/s, lift %.0f cm/s, checked=%d"),
		*Target.GetName(), Power, Runout, bGroundedShove ? FMath::Min(Speed, 225.f) : Launch.Size2D(), Launch.Z, bChecked);
	if (bComedyDown)
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG28B %s held %.2fs; ragdoll=%d capsule speed %.0f cm/s"),
			*Target.GetName(), DownSeconds, bRagdoll, bRagdoll ? 0. : Launch.Size2D());
	}
	return true;
}

void AScapegoatCourtyard::TrackGuardFlight(ACharacter& GuardTarget)
{
	GuardFlights.Add({ &GuardTarget, GuardTarget.GetActorLocation(), GetWorld()->GetTimeSeconds() });
}

void AScapegoatCourtyard::UpdateGuardFlights()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = GuardFlights.Num() - 1; Index >= 0; --Index)
	{
		FGuardFlight& Flight = GuardFlights[Index];
		ACharacter* Source = Flight.Source.Get();
		const double Age = Now - Flight.StartedAt;
		if (!IsValid(Source) || Age > 1.35 || (Age > 0.10 && !Source->GetCharacterMovement()->IsFalling()))
		{
			GuardFlights.RemoveAtSwap(Index);
			continue;
		}
		const FVector Previous = Flight.PreviousPosition;
		const FVector Current = Source->GetActorLocation();
		// At an unrestricted frame rate a fast guard can move less than 1 cm per tick.
		// Retain the last swept position so that short steps do not leave unswept gaps.
		if (FVector::DistSquared2D(Previous, Current) < FMath::Square(0.25))
		{
			continue;
		}
		Flight.PreviousPosition = Current;
		if (TryRelayGuardImpact(*Source, Previous, Current))
		{
			GuardFlights.RemoveAtSwap(Index);
		}
	}
}

bool AScapegoatCourtyard::TryRelayGuardImpact(ACharacter& Source, const FVector& From, const FVector& To)
{
	ACharacter* Receiver = &Source == Guard.Get() ? PatrolGuard.Get() : Guard.Get();
	const float MinimumSpeed = bFocusedHeadbutt ? 400.f : 620.f;
	if (!IsValid(Receiver) || !Receiver->GetCharacterMovement()->IsMovingOnGround()
		|| Source.GetVelocity().SizeSquared2D() < FMath::Square(MinimumSpeed))
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Source.GetCapsuleComponent();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardRelay), false, &Source);
	const FCollisionObjectQueryParams Pawns(ECC_Pawn);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, Pawns, Body, Query);
	const bool bContact = Hits.ContainsByPredicate([Receiver](const FHitResult& Hit)
	{
		return Hit.GetActor() == Receiver && Hit.GetComponent() == Receiver->GetCapsuleComponent();
	});
	FCollisionObjectQueryParams Blocking(ECC_WorldStatic);
	Blocking.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FVector Direction = (To - From).GetSafeNormal2D();
	if (!bContact || FVector::DotProduct(Receiver->GetActorLocation() - From, Direction) <= 0.f
		|| GetWorld()->LineTraceTestByObjectType(From, Receiver->GetActorLocation(), Blocking, Query))
	{
		return false;
	}
	return ResolveGuardRelay(Source, *Receiver, Direction);
}

bool AScapegoatCourtyard::ResolveGuardRelay(ACharacter& Source, ACharacter& Receiver, const FVector& Direction)
{
	const float Closing = FVector::DotProduct(Source.GetVelocity() - Receiver.GetVelocity(), Direction);
	if (Closing < 360.f)
	{
		return false;
	}
	// The recipient gets one smaller shove and cannot become a relay source.
	bool bInterrupted = false;
	const float RelayPower = Closing * 0.72f;
	ResolveDynamicHit(Receiver, Direction, RelayPower, RelayPower, &Source, true, false, bInterrupted);
	PresentBurst(bComedyPhysics ? EScapegoatBurst::Chain : EScapegoatBurst::Heavy,
		Receiver.GetActorLocation() - Direction * 33., Direction, true);
	Source.GetCharacterMovement()->Velocity *= FVector(0.64f, 0.64f, 1.f);
	ShowFeedback(bInterrupted ? TEXT("GUARD COLLISION STOPPED THE STRIKE") : TEXT("GUARD COLLISION!"), DynamicRelayColor);
	RoundAudio->PlayEffect(EScapegoatCue::PropCrash, 0.72f, 0.89f);
	UE_LOG(LogKingdomJam, Display, TEXT("SG20 guard contact: %s to %s, closing %.0f cm/s"), *Source.GetName(), *Receiver.GetName(), Closing);
	return true;
}
