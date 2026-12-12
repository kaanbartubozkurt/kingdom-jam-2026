#include "ScapegoatKing.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKingAnimation.h"
#include "UObject/ConstructorHelpers.h"

AScapegoatKing::AScapegoatKing()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->InitCapsuleSize(37.f, 89.f);
	// Body-blocking cannot prevent the king from getting to his demonstration.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->MaxWalkSpeed = 255.f;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->BrakingDecelerationWalking = 1800.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	PresentationRoot = CreateDefaultSubobject<USceneComponent>(TEXT("KingPresentation"));
	PresentationRoot->SetupAttachment(GetRootComponent());
	PresentationRoot->ComponentTags.Add(TEXT("ScapegoatImpactVisual"));

	auto AddShape = [this](const FName Name, UStaticMesh* StaticMesh, const FVector& Offset, const FVector& Scale)
	{
		UStaticMeshComponent* Shape = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Shape->SetupAttachment(PresentationRoot);
		Shape->SetCollisionProfileName(TEXT("NoCollision"));
		Shape->SetRelativeLocation(Offset);
		Shape->SetRelativeScale3D(Scale);
		Shape->SetStaticMesh(StaticMesh);
		Shape->SetMaterial(0, Material.Object);
	};
	AddShape(TEXT("RoyalRobe"), Cube.Object, FVector(0.f, 0.f, -31.f), FVector(0.55f, 0.77f, 1.12f));
	AddShape(TEXT("RoyalHead"), Sphere.Object, FVector(0.f, 0.f, 48.f), FVector(0.5f));
	AddShape(TEXT("Crown"), Cylinder.Object, FVector(0.f, 0.f, 76.f), FVector(0.52f, 0.52f, 0.2f));
}

void AScapegoatKing::StartDemonstrating(AScapegoatGameMode& GameMode)
{
	Prototype = &GameMode;
	LaneCenterX = GetActorLocation().X;
	if (Prototype->UsesSpatialDemonstrations())
	{
		GetCharacterMovement()->MaxWalkSpeed = 320.f;
		ApproachTimeout = 8.f;
	}
	LastApproachTarget = Prototype->GetKingApproachGoal();
	TInlineComponentArray<UStaticMeshComponent*> Shapes(this);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (UMaterialInstanceDynamic* Material = Shape->CreateAndSetMaterialInstanceDynamic(0))
		{
			const FLinearColor Color = Shape->GetFName() == TEXT("RoyalRobe")
				? FLinearColor(0.74f, 0.41f, 0.035f) : FLinearColor(1.f, 0.78f, 0.21f);
			Material->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
	EnterState(EScapegoatKingState::Approach, ApproachTimeout);
}

void AScapegoatKing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateRoyalPhysics();
	if (!Prototype || Prototype->GetRoundState() != EScapegoatRound::Playing || Prototype->DrivesKingForSequence())
	{
		return;
	}
	if (IsRoyalRagdoll() || GetWorld()->GetTimeSeconds() < RoyalWalkLockedUntil)
	{
		return;
	}
	if ((State == EScapegoatKingState::Approach || State == EScapegoatKingState::Recover) && Prototype->IsCharacterDown(*this))
	{
		return;
	}

	const FVector Hazard = Prototype->GetKingApproachGoal();
	if (Prototype->UsesSpatialDemonstrations() && (State == EScapegoatKingState::Approach
		|| (!Detour.IsEmpty() && (!Prototype->UsesOrganicFestival() || State == EScapegoatKingState::Recover)))
		&& !LastApproachTarget.Equals(Hazard))
	{
		LastApproachTarget = Hazard;
		Detour.Reset();
		EnterState(EScapegoatKingState::Approach, ApproachTimeout);
	}

	const bool bStateElapsed = GetStateTimeRemaining() <= 0.f;
	switch (State)
	{
	case EScapegoatKingState::Approach:
	{
		if (IsApproachDelayed())
		{
			break;
		}
		if (!Prototype->CanApproachStation())
		{
			StateEndsAt = GetWorld()->GetTimeSeconds() + ApproachTimeout;
			NextProgressCheck = 0.0;
			break;
		}
		const FVector ToHazard = Hazard - GetActorLocation();
		const bool bAtStation = ToHazard.SizeSquared2D() <= FMath::Square(Prototype->GetKingApproachStopDistance());
		if (GetCharacterMovement()->IsMovingOnGround() && (bAtStation || Prototype->CanWarnAwayFromStation()))
		{
			GetCharacterMovement()->StopMovementImmediately();
			if (Prototype->CanBeginWarning())
			{
				EnterState(EScapegoatKingState::Telegraph, TelegraphDuration);
			}
		}
		else if (bStateElapsed || (GetCharacterMovement()->IsMovingOnGround() && IsMovementBlocked(Hazard)))
		{
			bAdvanceAfterRecovery = false;
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
			PlanDetour();
			UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT approach blocked at %s; %d recovery waypoints toward %s"),
				*GetActorLocation().ToCompactString(), Detour.Num(), Prototype->GetHazardName());
		}
		else
		{
			AddMovementInput(ToHazard.GetSafeNormal2D());
		}
		break;
	}
	case EScapegoatKingState::Telegraph:
		if (bStateElapsed)
		{
			EnterState(EScapegoatKingState::Demonstrate, DemonstrationFollowThrough);
			Prototype->FireHazard(*this);
		}
		else if (Prototype->ShouldApproachDuringWarning() && !IsApproachDelayed()
			&& GetCharacterMovement()->IsMovingOnGround() && !Prototype->IsCharacterDown(*this))
		{
			const FVector TowardFire = Hazard - GetActorLocation();
			if (TowardFire.SizeSquared2D() > FMath::Square(Prototype->GetKingApproachStopDistance()))
			{
				if (!Detour.IsEmpty() && FVector::DistSquared2D(Detour[0], GetActorLocation()) <= FMath::Square(18.f))
				{
					Detour.RemoveAt(0);
				}
				const FVector Heading = Detour.IsEmpty() ? TowardFire : Detour[0] - GetActorLocation();
				AddMovementInput(Heading.GetSafeNormal2D(), .62f);
			}
		}
		break;
	case EScapegoatKingState::Demonstrate:
		if (bStateElapsed)
		{
			bAdvanceAfterRecovery = true;
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
		}
		break;
	case EScapegoatKingState::Interrupted:
		if (bStateElapsed)
		{
			bAdvanceAfterRecovery = true;
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
		}
		break;
	case EScapegoatKingState::Recover:
		if (IsApproachDelayed())
		{
			break;
		}
		if (!Detour.IsEmpty())
		{
			if (Prototype->UsesOrganicFestival() && GetCharacterMovement()->IsMovingOnGround() && Prototype->CanWarnAwayFromStation())
			{
				GetCharacterMovement()->StopMovementImmediately();
				EnterState(EScapegoatKingState::Telegraph, TelegraphDuration);
				break;
			}
			if (FVector::DistSquared2D(Detour[0], GetActorLocation()) <= FMath::Square(18.f))
			{
				Detour.RemoveAt(0);
				NextProgressCheck = 0.0;
			}
			if (!Detour.IsEmpty())
			{
				if (GetCharacterMovement()->IsMovingOnGround() && IsMovementBlocked(Detour[0]))
				{
					PlanDetour();
				}
				if (!Detour.IsEmpty())
				{
					AddMovementInput((Detour[0] - GetActorLocation()).GetSafeNormal2D());
				}
				break;
			}
		}
		if (bStateElapsed)
		{
			if (bAdvanceAfterRecovery)
			{
				Prototype->AdvanceHazard();
			}
			EnterState(EScapegoatKingState::Approach, ApproachTimeout);
		}
		break;
	}
}

float AScapegoatKing::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	return CanBeDamaged() && Prototype
		? Prototype->TransferKingDamage(*this, DamageAmount, EventInstigator, DamageCauser) : 0.f;
}

bool AScapegoatKing::ReceiveHeadbutt(const FVector& LaunchVelocity)
{
	if (Prototype && Prototype->UsesSpatialDemonstrations())
	{
		const FVector Shove = State == EScapegoatKingState::Telegraph && !Prototype->DrivesKingForSequence() ? LaunchVelocity
			: LaunchVelocity * FVector(FreeShoveHorizontalScale, FreeShoveHorizontalScale, FreeShoveLiftScale);
		return ApplyPhysicalImpact(Shove);
	}
	if (TryInterrupt(false))
	{
		PresentRoyalAction(EScapegoatKingAction::LightHit);
		LaunchCharacter(LaunchVelocity, true, true);
		return true;
	}

	// Glancing hits keep their impact without relaunching the king or stopping his walk.
	PresentRoyalAction(EScapegoatKingAction::LightHit);
	const float Bump = IsStaggerResistant() ? GlancingKnockback * 0.4f : GlancingKnockback;
	GetCharacterMovement()->AddImpulse(LaunchVelocity.GetSafeNormal2D() * Bump, true);
	return false;
}

bool AScapegoatKing::ApplyPhysicalImpact(const FVector& LaunchVelocity)
{
	if (bOnScriptedRide)
	{
		return false;
	}
	if (IsStaggerResistant())
	{
		if (!IsRoyalRagdoll())
		{
			PresentRoyalAction(EScapegoatKingAction::LightHit);
		}
		GetCharacterMovement()->AddImpulse(LaunchVelocity.GetSafeNormal2D() * (GlancingKnockback * 0.4f), true);
		return false;
	}

	// Physical staggering does not cancel the encounter or reset any of its timers.
	StaggerResistanceEndsAt = GetWorld()->GetTimeSeconds() + StaggerResistanceDuration;
	NextProgressCheck = 0.0;
	PresentRoyalAction(EScapegoatKingAction::LightHit);
	LaunchCharacter(LaunchVelocity, true, true);
	return true;
}

void AScapegoatKing::SetScriptedRide(bool bRiding)
{
	if (bRiding && IsRoyalRagdoll())
	{
		FinishRoyalRagdoll(false, true);
	}
	if (bRiding)
	{
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance()))
		{
			Animation->CancelRecovery();
		}
	}
	bOnScriptedRide = bRiding;
	SetActorEnableCollision(!bRiding);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	if (bRiding)
	{
		Movement->DisableMovement();
	}
	else
	{
		Movement->SetMovementMode(MOVE_Walking);
		StaggerResistanceEndsAt = 0.0;
	}
}

bool AScapegoatKing::TryInterrupt(bool bHitGuard)
{
	if (State != EScapegoatKingState::Telegraph || IsStaggerResistant() || Prototype->UsesSpatialDemonstrations()
		|| Prototype->IsGuardDemonstration() != bHitGuard)
	{
		return false;
	}

	StaggerResistanceEndsAt = GetWorld()->GetTimeSeconds() + StaggerResistanceDuration;
	return CancelWarning();
}

bool AScapegoatKing::CancelWarning()
{
	if (State != EScapegoatKingState::Telegraph)
	{
		return false;
	}
	EnterState(EScapegoatKingState::Interrupted, InterruptedDuration);
	return true;
}

bool AScapegoatKing::TryDelayApproach()
{
	const bool bMovingToEvent = State == EScapegoatKingState::Approach
		|| (State == EScapegoatKingState::Recover && !Detour.IsEmpty());
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextApproachDelayAt || (!bMovingToEvent
		&& !(State == EScapegoatKingState::Telegraph && Prototype->ShouldApproachDuringWarning())))
	{
		return false;
	}

	constexpr double Delay = 1.55;
	ApproachDelayedUntil = Now + Delay;
	NextApproachDelayAt = Now + 3.1;
	NextProgressCheck = 0.0;
	if (State == EScapegoatKingState::Approach)
	{
		StateEndsAt += Delay;
	}
	return true;
}

bool AScapegoatKing::IsApproachDelayed() const
{
	return GetWorld()->GetTimeSeconds() < ApproachDelayedUntil;
}

bool AScapegoatKing::IsStaggerResistant() const
{
	return GetWorld()->GetTimeSeconds() < StaggerResistanceEndsAt;
}

float AScapegoatKing::GetStateTimeRemaining() const
{
	return FMath::Max(0.f, static_cast<float>(StateEndsAt - GetWorld()->GetTimeSeconds()));
}

float AScapegoatKing::GetWarningFraction() const
{
	return State == EScapegoatKingState::Telegraph ? GetStateTimeRemaining() / TelegraphDuration : 0.f;
}

void AScapegoatKing::EnterState(EScapegoatKingState NewState, float Duration)
{
	State = NewState;
	if (Prototype->UsesOrganicFestival() && (NewState == EScapegoatKingState::Demonstrate || NewState == EScapegoatKingState::Interrupted))
	{
		Detour.Reset();
	}
	if (NewState == EScapegoatKingState::Telegraph)
	{
		PresentRoyalAction(EScapegoatKingAction::Speech);
	}
	else if (NewState == EScapegoatKingState::Demonstrate)
	{
		PresentRoyalAction(EScapegoatKingAction::Celebration);
	}
	StateEndsAt = GetWorld()->GetTimeSeconds() + Duration;
	NextProgressCheck = 0.0;
	Prototype->OnKingPhaseChanged();
}

bool AScapegoatKing::IsMovementBlocked(const FVector& Destination)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextProgressCheck)
	{
		return false;
	}

	const float Distance = FVector::Dist2D(GetActorLocation(), Destination);
	const bool bBlocked = NextProgressCheck > 0.0 && DistanceAtLastCheck - Distance < 25.f;
	DistanceAtLastCheck = Distance;
	NextProgressCheck = Now + 0.5;
	return bBlocked;
}

void AScapegoatKing::PlanDetour()
{
	Detour.Reset();
	NextProgressCheck = 0.0;
	const FVector Here = GetActorLocation();
	const FVector Hazard = Prototype->GetKingApproachGoal();
	const FVector Pad(Hazard.X, Hazard.Y, Here.Z);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatRecoveryPath), false, this);
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(
		Capsule->GetScaledCapsuleRadius() - 4.f, Capsule->GetScaledCapsuleHalfHeight() - 14.f);
	const FCollisionResponseParams PawnResponses(Capsule->GetCollisionResponseToChannels());
	const auto IsClear = [&](const FVector& From, const FVector& To)
	{
		// Query the same blocking responses as walking. The arena columns are over the template floor.
		return From.Equals(To, 1.f) || !GetWorld()->SweepTestByChannel(From, To, FQuat::Identity,
			Capsule->GetCollisionObjectType(), Clearance, Query, PawnResponses);
	};

	// Try complete routes around the obstruction before committing to a turn.
	// The columns sit in and alongside the prototype's open east lane.
	double BestScore = TNumericLimits<double>::Max();
	for (const float Column : { 0.f, -220.f, 220.f, -320.f, 320.f, -420.f, 420.f })
	{
		const double SideX = LaneCenterX + Column;
		const FVector Exit(SideX, Pad.Y, Here.Z);
		if (!IsClear(Exit, Pad))
		{
			continue;
		}
		for (const float Retreat : { 0.f, -120.f, 120.f, -240.f, 240.f })
		{
			const FVector Back(Here.X, Here.Y + Retreat, Here.Z);
			const FVector Entry(SideX, Back.Y, Here.Z);
			const double Score = FMath::Abs(Retreat) + FVector::Dist2D(Back, Entry)
				+ FVector::Dist2D(Entry, Exit) + FVector::Dist2D(Exit, Pad);
			if (Score < BestScore && IsClear(Here, Back) && IsClear(Back, Entry) && IsClear(Entry, Exit))
			{
				BestScore = Score;
				Detour = { Back, Entry, Exit, Pad };
			}
		}
	}

	if (Detour.IsEmpty() && Prototype->UsesSpatialDemonstrations())
	{
		// A displaced prop can block the whole row through the station. Look for a bend off that row.
		const FVector TowardPad = (Pad - Here).GetSafeNormal2D();
		for (const float Distance : { 210.f, 335.f, 455.f })
		{
			for (const float Angle : { 35.f, -35.f, 60.f, -60.f, 90.f, -90.f, 125.f, -125.f })
			{
				const FVector Turn = Here + TowardPad.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
				const double Score = Distance + FVector::Dist2D(Turn, Pad);
				if (Score < BestScore && IsClear(Here, Turn) && IsClear(Turn, Pad))
				{
					BestScore = Score;
					Detour = { Turn, Pad };
				}
			}
		}
	}

	if (Detour.IsEmpty())
	{
		// A corner can rule out both straight axes. Try a short diagonal exit and re-evaluate from there.
		const FVector Away = (Here - Pad).GetSafeNormal2D();
		for (const float Angle : { 0.f, 45.f, -45.f, 90.f, -90.f })
		{
			const FVector Exit = Here + Away.RotateAngleAxis(Angle, FVector::UpVector) * 175.f;
			if (IsClear(Here, Exit))
			{
				Detour.Add(Exit);
				break;
			}
		}
	}
}
