#include "ScapegoatFullGame.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatGuard.h"
#include "ScapegoatKing.h"

namespace
{
	constexpr float CatchReach = 144.f;
	struct FCatchCadence
	{
		float Windup;
		float AcquireRadius;
		float PursuitSpeed;
		double PursuitDuration;
		double PursuitRetry;
		double MissRetry;
		double SuccessCooldown;
	};

	constexpr FCatchCadence StandardDay{0.82f, 660.f, 300.f, 3.3, 3.0, 7.0, 7.0};
	constexpr FCatchCadence StandardChaos{0.82f, 850.f, 385.f, 4.5, 1.8, 5.0, 5.0};
	constexpr FCatchCadence TunedDay{0.70f, 740.f, 335.f, 3.9, 2.15, 3.4, 5.0};
	constexpr FCatchCadence TunedChaos{0.70f, 915.f, 415.f, 4.9, 1.65, 2.8, 4.4};
	constexpr float PursuitLeash = 1060.f;
	constexpr float CatchAlignment = 0.80f;
	const FLinearColor CatchGold(1.f, 0.72f, 0.25f);
	const FLinearColor CatchMint(0.38f, 0.97f, 0.78f);
}

double AScapegoatFullGame::GetCatchWindupRemaining() const
{
	return CatchWindupEndsAt > 0.0 ? FMath::Max(0.0, CatchWindupEndsAt - GetWorld()->GetTimeSeconds()) : 0.0;
}

void AScapegoatFullGame::RetireGoatcatcher()
{
	RoundAudio->StopCatchAnticipation();
	if (IsValid(Goatcatcher))
	{
		Goatcatcher->Destroy();
		Goatcatcher = nullptr;
	}
	CatchWindupEndsAt = 0.0;
	CatchPursuitEndsAt = 0.0;
}

bool AScapegoatFullGame::IsCatchPathClear(const ACharacter& Catcher) const
{
	FCollisionObjectQueryParams Cover(ECC_WorldStatic);
	Cover.AddObjectTypesToQuery(ECC_WorldDynamic);
	Cover.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatCatchCover), false, &Catcher);
	Query.AddIgnoredActor(Goat);
	return !GetWorld()->SweepTestByObjectType(Catcher.GetActorLocation() - FVector(0, 0, 48),
		Goat->GetActorLocation() - FVector(0, 0, 12), FQuat::Identity, Cover, FCollisionShape::MakeSphere(12.f), Query);
}

void AScapegoatFullGame::EndCatchAttempt(double Cooldown)
{
	RoundAudio->StopCatchAnticipation();
	if (AScapegoatGuard* Catcher = Cast<AScapegoatGuard>(Goatcatcher))
	{
		Catcher->SetWindingUp(false, 0.f);
	}
	CatchWindupEndsAt = 0.0;
	CatchPursuitEndsAt = 0.0;
	NextCatchAt = FMath::Max(NextCatchAt, GetWorld()->GetTimeSeconds() + Cooldown);
}

void AScapegoatFullGame::InterruptGoatcatcher(const ACharacter& Attacker, const TCHAR* Counter)
{
	if (&Attacker != Goatcatcher.Get())
	{
		return;
	}
	const bool bWasAttempting = CatchWindupEndsAt > 0.0 || CatchPursuitEndsAt > 0.0;
	EndCatchAttempt(2.4);
	if (bWasAttempting)
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG38 catcher countered by %s at %.2fs"), Counter, GetElapsed());
	}
}

void AScapegoatFullGame::UpdateGoatcatcher()
{
	if (FestivalDay < 2)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bChaos = FestivalDay == 4;
	const FCatchCadence& Cadence = bChaosCatcherTuning ? (bChaos ? TunedChaos : TunedDay)
		: (bChaos ? StandardChaos : StandardDay);
	if (!bCatcherDeployed)
	{
		bCatcherDeployed = true;
		const float HalfHeight = GetDefault<AScapegoatGuard>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		CatcherPost = AtFloor(FindAnchor(TEXT("GoatStart")) + FVector(-210, 460, 0), HalfHeight + 3.f);
		CatcherFirePost = AtFloor(FindAnchor(TEXT("FireStation")) + FVector(-450, -390, 0), HalfHeight + 3.f);
		UStaticMeshComponent* Armor = nullptr;
		Goatcatcher = SpawnGuard(CatcherPost, Armor, true);
		if (IsValid(Goatcatcher))
		{
			Goatcatcher->Tags.Add(TEXT("ScapegoatGoatcatcher"));
			EnablePropContacts(*Goatcatcher);
			NextCatchAt = Now + (bChaosCatcherTuning ? 0.85 : 1.4);
			ShowFeedback(TEXT("ROYAL GOATCATCHER  /  KEEP MOVING"), CatchGold);
			UE_LOG(LogKingdomJam, Display, TEXT("SG38 catcher arrived at %.2fs: %s"), GetElapsed(),
				*Goatcatcher->GetActorLocation().ToCompactString());
		}
	}

	AScapegoatGuard* Catcher = Cast<AScapegoatGuard>(Goatcatcher);
	if (!IsValid(Catcher) || !IsValid(Goat))
	{
		return;
	}

	const FVector Post = FestivalDay >= 3 ? CatcherFirePost : CatcherPost;
	if (UpdateGuardReturn(*Catcher, Post))
	{
		Catcher->GetCharacterMovement()->MaxWalkSpeed = 235.f;
		if (CatchWindupEndsAt > 0.0 || CatchPursuitEndsAt > 0.0)
		{
			EndCatchAttempt(2.4);
		}
		return;
	}

	const bool bCanMove = !IsCharacterDown(*Catcher) && !IsGuardDistracted(*Catcher)
		&& Catcher->GetCharacterMovement()->IsMovingOnGround();
	if (!bCanMove)
	{
		if (CatchWindupEndsAt > 0.0 || CatchPursuitEndsAt > 0.0)
		{
			EndCatchAttempt(2.4);
		}
		return;
	}

	const FVector Position = Catcher->GetActorLocation();
	const FVector ToGoat = Goat->GetActorLocation() - Position;
	const FVector Heading = ToGoat.GetSafeNormal2D();
	const EScapegoatKingState RoyalState = King->GetDemonstrationState();
	const double ActEndsAt = FestivalDay == 2 ? GuardEndsAt : bChaos ? GetCombinedEndTime() : FireEndsAt;
	const bool bCatchWindow = RoyalState != EScapegoatKingState::Telegraph
		&& RoyalState != EScapegoatKingState::Demonstrate && GetElapsed() + 1.05 < ActEndsAt;
	const bool bInReach = ToGoat.SizeSquared2D() <= FMath::Square(CatchReach) && FMath::Abs(ToGoat.Z) <= 68.f;
	if (CatchWindupEndsAt > 0.0)
	{
		if (!bCatchWindow)
		{
			RoundAudio->StopCatchAnticipation();
		}
		if (Now < CatchWindupEndsAt)
		{
			return;
		}
		const bool bClear = bInReach && IsCatchPathClear(*Catcher);
		const bool bAligned = FVector::DotProduct(CatchHeading, Heading) >= CatchAlignment;
		const bool bCaught = bCatchWindow && bClear && bAligned && Goat->TryApplyGoatcatcherStun();
		EndCatchAttempt(bCaught ? Cadence.SuccessCooldown : Cadence.MissRetry);
		Catcher->PresentAttack();
		if (bCaught)
		{
			ShowFeedback(TEXT("CAUGHT!  /  STUNNED FOR 1 SECOND"), CatchGold);
			UE_LOG(LogKingdomJam, Display, TEXT("SG38 catch at %.2fs in Act %d, health %.0f"),
				GetElapsed(), FestivalDay, Goat->GetScapegoatHealth());
		}
		else
		{
			ShowFeedback(TEXT("CATCH EVADED"), CatchMint);
			UE_LOG(LogKingdomJam, Display, TEXT("SG38 catch missed at %.2fs: reach=%d clear=%d aligned=%d window=%d"),
				GetElapsed(), bInReach, bClear, bAligned, bCatchWindow);
		}
		return;
	}

	const bool bWithinLeash = FVector::DistSquared2D(Post, Position) < FMath::Square(PursuitLeash)
		&& FVector::DistSquared2D(Post, Goat->GetActorLocation()) < FMath::Square(PursuitLeash);
	if (CatchPursuitEndsAt > 0.0 && (Now >= CatchPursuitEndsAt || !bWithinLeash))
	{
		EndCatchAttempt(Cadence.PursuitRetry);
	}
	if (CatchPursuitEndsAt <= 0.0 && Now >= NextCatchAt && bWithinLeash
		&& ToGoat.SizeSquared2D() <= FMath::Square(Cadence.AcquireRadius) && !Goat->IsGoatcatcherImmune())
	{
		CatchPursuitEndsAt = Now + Cadence.PursuitDuration;
		UE_LOG(LogKingdomJam, Verbose, TEXT("SG38 pursuit at %.2fs in Act %d"), GetElapsed(), FestivalDay);
	}

	UCharacterMovementComponent& Movement = *Catcher->GetCharacterMovement();
	if (CatchPursuitEndsAt > 0.0)
	{
		Movement.MaxWalkSpeed = Cadence.PursuitSpeed;
		const bool bClearFromHere = bInReach && IsCatchPathClear(*Catcher);
		if (bClearFromHere && bCatchWindow && !Goat->IsGoatcatcherImmune()
			&& Goat->GetCharacterMovement()->IsMovingOnGround())
		{
			CatchHeading = Heading.IsNearlyZero() ? Catcher->GetActorForwardVector() : Heading;
			Catcher->SetActorRotation(CatchHeading.Rotation());
			Movement.StopMovementImmediately();
			Catcher->SetWindingUp(true, Cadence.Windup);
			CatchWindupEndsAt = Now + Cadence.Windup;
			RoundAudio->PlayCatchAnticipation(*Catcher->GetRootComponent());
			UE_LOG(LogKingdomJam, Display, TEXT("SG38 catch windup at %.2fs in Act %d"), GetElapsed(), FestivalDay);
			return;
		}
		if (ToGoat.SizeSquared2D() > FMath::Square(103.f) || !bClearFromHere)
		{
			SteerGuard(*Catcher, Heading, 105.f, Goat);
		}
		else
		{
			Catcher->FaceBetweenAttacks(ToGoat);
		}
		return;
	}

	const FVector ToPost = Post - Position;
	Movement.MaxWalkSpeed = 235.f;
	if (ToPost.SizeSquared2D() > FMath::Square(62.f))
	{
		SteerGuard(*Catcher, ToPost.GetSafeNormal2D(), 105.f, nullptr);
	}
}
