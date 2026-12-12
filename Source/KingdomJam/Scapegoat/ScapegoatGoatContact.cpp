#include "ScapegoatGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatGoatAnimation.h"

namespace
{
	struct FContactProbe
	{
		FName Bone;
		float Radius;
	};

	const FContactProbe ContactProbes[] =
	{
		{ TEXT("contact_horn_l"), 5.f }, { TEXT("contact_horn_r"), 5.f },
		{ TEXT("contact_brow_l"), 4.f }, { TEXT("contact_brow_r"), 4.f }, { TEXT("horn_contact"), 3.5f },
		{ TEXT("contact_muzzle"), 5.f }
	};
	// Clearance is enforced during anticipation. Impact opens when the
	// forehead and horn arc comes forward in the authored clip.
	constexpr double StrikeBegins = .075;
	constexpr double LowContactBegins = .045;
	constexpr double LungeEnds = .125;
	constexpr double StrikeEnds = .15;
	constexpr double GuardEnds = .25;
	constexpr double ContactClearance = .35;

	bool IsStrikeTarget(const FHitResult& Hit)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		// The finale's visible levers are query-only PhysicsBody targets.
		return Cast<ACharacter>(Hit.GetActor())
			|| (Component && (Component->GetCollisionObjectType() == ECC_PhysicsBody || Component->IsSimulatingPhysics(Hit.BoneName)));
	}

	bool TraceContact(const UWorld& World, const AActor& Goat, const FVector& Start, const FVector& End,
		const FVector& Forward, float Radius, FHitResult& Contact)
	{
		FCollisionObjectQueryParams Objects(ECC_Pawn);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGoatContact), false, &Goat);
		TArray<FHitResult> Hits;
		World.SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Query);
		for (const FHitResult& Hit : Hits)
		{
			const UPrimitiveComponent* Component = Hit.GetComponent();
			if (!Component || (!IsStrikeTarget(Hit) && Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block))
			{
				continue;
			}
			const FVector Normal = Hit.ImpactNormal.GetSafeNormal2D();
			if (FVector::DotProduct(Normal, Forward) > -.18 || (!Hit.bStartPenetrating && FVector::DotProduct(End - Start, Normal) >= 0.0))
			{
				continue;
			}
			if (!Contact.GetComponent() || Hit.Time < Contact.Time
				|| (FMath::IsNearlyEqual(Hit.Time, Contact.Time) && !IsStrikeTarget(Hit)))
			{
				Contact = Hit;
			}
		}
		return Contact.GetComponent() != nullptr;
	}
}

bool AScapegoatGameMode::StartGoatHeadbutt(const FRotator& Aim, const FVector& ApproachVelocity)
{
	if (!bRequestedGoatPresentation || !Cast<UScapegoatGoatAnimation>(Goat->GetMesh()->GetAnimInstance()))
	{
		return false;
	}
	USkeletalMeshComponent& Mesh = *Goat->GetMesh();
	for (const FContactProbe& Probe : ContactProbes)
	{
		if (!Mesh.DoesSocketExist(Probe.Bone))
		{
			return false;
		}
	}
	UCharacterMovementComponent& Movement = *Goat->GetCharacterMovement();
	const bool bRestoreOrientation = GoatHeadbutt.StartedAt < 0.0
		? Movement.bOrientRotationToMovement : GoatHeadbutt.bOrientToMovement;
	GoatHeadbutt = FGoatHeadbutt{};
	GoatHeadbutt.Aim = Aim;
	GoatHeadbutt.Approach = ApproachVelocity;
	GoatHeadbutt.StartedAt = GetWorld()->GetTimeSeconds();
	GoatHeadbutt.bOrientToMovement = bRestoreOrientation;
	Movement.bOrientRotationToMovement = false;
	Goat->SetActorRotation(Aim);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ContactProbes); ++Index)
	{
		GoatHeadbutt.Previous[Index] = Mesh.GetSocketLocation(ContactProbes[Index].Bone);
	}
	UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Headbutt);
	return true;
}

const AActor* AScapegoatGameMode::FindGoatHeadbuttFocus(const FRotator& Aim) const
{
	// Preview the swept envelope at the authored strike height. Gameplay contact
	// is still confirmed against the evaluated pose and the live collision scene.
	const FVector Forward = Aim.Vector();
	const FVector Right = Aim.RotateVector(FVector::RightVector);
	const float Lunge = UsesSpatialDemonstrations() && Goat->GetCharacterMovement()->IsMovingOnGround()
		? FMath::Min(HeadbuttLungeDistance, 90.f) : 0.f;
	const FVector Origin = Goat->GetActorLocation();
	FHitResult Nearest;
	// The lowered muzzle can meet props such as the toast table below the horn lanes.
	const FVector2D ProbeOffsets[] = { { -17.f, 19.f }, { 0.f, 8.f }, { 17.f, 19.f }, { 0.f, -10.f } };
	for (const FVector2D& Offset : ProbeOffsets)
	{
		const FVector Line = Origin + Right * Offset.X + FVector(0, 0, Offset.Y);
		FHitResult Hit;
		if (TraceContact(*GetWorld(), *Goat, Line + Forward * 46.f,
			Line + Forward * FMath::Min(HeadbuttRange, 73.f + Lunge), Forward, 7.f, Hit)
			&& (!Nearest.GetComponent() || Hit.Time < Nearest.Time))
		{
			Nearest = Hit;
		}
	}
	return IsStrikeTarget(Nearest) ? Nearest.GetActor() : nullptr;
}

void AScapegoatGameMode::UpdateGoatHeadbutt()
{
	if (GoatHeadbutt.StartedAt < 0.0 || !IsValid(Goat))
	{
		return;
	}
	UCharacterMovementComponent& Movement = *Goat->GetCharacterMovement();
	const double Age = GetWorld()->GetTimeSeconds() - GoatHeadbutt.StartedAt;
	if (Age > GuardEnds || RoundState != EScapegoatRound::Playing)
	{
		Movement.bOrientRotationToMovement = GoatHeadbutt.bOrientToMovement;
		GoatHeadbutt.StartedAt = -1.0;
		return;
	}
	const FVector Forward = GoatHeadbutt.Aim.Vector();
	const FVector From = Goat->GetActorLocation();
	const USkeletalMeshComponent& Mesh = *Goat->GetMesh();
	const float Travel = !GoatHeadbutt.bCommitted && UsesSpatialDemonstrations() && Movement.IsMovingOnGround()
		? FMath::Min(HeadbuttLungeDistance, 90.f) * FMath::SmoothStep(.027, LungeEnds, Age) : GoatHeadbutt.PlannedTravel;
	const double Step = Travel - GoatHeadbutt.PlannedTravel;
	FVector Positions[FGoatHeadbutt::ProbeCount];
	static_assert(UE_ARRAY_COUNT(ContactProbes) == FGoatHeadbutt::ProbeCount);
	FHitResult Nearest;
	double Allowed = Step;
	int32 ContactIndex = INDEX_NONE;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ContactProbes); ++Index)
	{
		const FContactProbe& Probe = ContactProbes[Index];
		Positions[Index] = Mesh.GetSocketLocation(Probe.Bone);
		const FVector End = Positions[Index] + Forward * Step;
		FHitResult Hit;
		if (!TraceContact(*GetWorld(), *Goat, GoatHeadbutt.Previous[Index], End, Forward, Probe.Radius, Hit))
		{
			continue;
		}
		const FVector Normal = Hit.ImpactNormal.GetSafeNormal2D();
		const double Incidence = -FVector::DotProduct(Normal, Forward);
		const FVector Surface = Hit.bStartPenetrating
			? Hit.Location + Normal * Hit.PenetrationDepth : Hit.Location;
		UPrimitiveComponent* Body = Hit.GetComponent();
		const double Inbound = Body->IsSimulatingPhysics(Hit.BoneName)
			? FMath::Clamp(FVector::DotProduct(Body->GetPhysicsLinearVelocity(Hit.BoneName), Normal)
				* GetWorld()->GetDeltaSeconds(), 0.0, 2.0) : 0.0;
		const double Needed = (FVector::DotProduct(Surface - End, Normal) + ContactClearance + Inbound) / Incidence;
		// Cap the correction to the contact plane, including advance contributed by
		// walking or sprinting since the last pose. The root capsule still sweeps normally.
		const double Limit = Step - Needed;
		if (Limit < Allowed)
		{
			Allowed = Limit;
			Nearest = Hit;
			ContactIndex = Index;
		}
	}
	if (!FMath::IsNearlyZero(Allowed))
	{
		Movement.MoveUpdatedComponent(Forward * Allowed, Goat->GetActorQuat(), true);
	}
	const FVector Actual = Goat->GetActorLocation() - From;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ContactProbes); ++Index)
	{
		GoatHeadbutt.Previous[Index] = Positions[Index] + Actual;
	}
	GoatHeadbutt.PlannedTravel = Travel;
	if (ContactIndex == INDEX_NONE)
	{
		return;
	}
	const FVector Normal = Nearest.ImpactNormal.GetSafeNormal2D();
	const double InwardVelocity = FVector::DotProduct(Movement.Velocity, Normal);
	if (InwardVelocity < 0.0)
	{
		Movement.Velocity -= Normal * InwardVelocity;
	}
	// A low prop meets the muzzle below the horn arc. Resolve that actual
	// contact without waiting for the horns to pass above it.
	const UPrimitiveComponent* ContactBody = Nearest.GetComponent();
	const double FootHeight = From.Z - Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bLowProp = ContactBody->IsSimulatingPhysics(Nearest.BoneName)
		&& ContactBody->Bounds.GetBox().Max.Z - FootHeight < 72.f;
	if (GoatHeadbutt.bCommitted || Age < (bLowProp ? LowContactBegins : StrikeBegins) || Age > StrikeEnds)
	{
		return;
	}
	const FVector Surface = Nearest.bStartPenetrating
		? Nearest.Location + Normal * Nearest.PenetrationDepth : Nearest.Location;
	const double Gap = FVector::DotProduct(GoatHeadbutt.Previous[ContactIndex] - Surface, Normal);
	if (Gap > 4.0)
	{
		return;
	}
	GoatHeadbutt.bCommitted = true;
	UE_LOG(LogKingdomJam, Display, TEXT("SG21A contact %s with %s at %.0f ms, clearance %.2f cm"),
		*GetNameSafe(Nearest.GetActor()), *ContactProbes[ContactIndex].Bone.ToString(), Age * 1000, Gap);
	if (IsStrikeTarget(Nearest))
	{
		ResolveHeadbutt({ Nearest }, Goat->GetActorLocation(), Forward, GoatHeadbutt.Approach, true);
	}
	else
	{
		RoundAudio->PlayEffect(EScapegoatCue::Headbutt, .78f, .9f);
		ShowFeedback(TEXT("CLONK!"), FLinearColor(0.9f, .67f, .32f));
	}
}
