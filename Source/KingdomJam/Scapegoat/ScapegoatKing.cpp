#include "ScapegoatKing.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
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
	if (!Prototype || Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		return;
	}
	UCharacterMovementComponent& Movement = *GetCharacterMovement();
	const bool bSequence = Prototype->DrivesKingForSequence();
	Movement.bOrientRotationToMovement = bSequence;
	if (bSequence)
	{
		return;
	}
	if (IsRoyalRagdoll() || GetWorld()->GetTimeSeconds() < RoyalWalkLockedUntil)
	{
		return;
	}
	const bool bTravelState = State == EScapegoatKingState::Approach || State == EScapegoatKingState::Recover;
	const bool bGrounded = Movement.IsMovingOnGround();
	if (bTravelState && (!bGrounded || Prototype->IsCharacterDown(*this)))
	{
		NextProgressCheck = 0.0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bTravelState && Now < ResumeAfterImpactAt)
	{
		return;
	}

	const FVector Hazard = Prototype->GetKingApproachGoal();
	if (Prototype->UsesSpatialDemonstrations() && (State == EScapegoatKingState::Approach
		|| (!Detour.IsEmpty() && (!Prototype->UsesOrganicFestival() || State == EScapegoatKingState::Recover)))
		&& !LastApproachTarget.Equals(Hazard))
	{
		Detour.Reset();
		BlockedAttempts = 0;
		EnterState(EScapegoatKingState::Approach, ApproachTimeout);
	}

	const bool bStateElapsed = GetStateTimeRemaining() <= 0.f;
	switch (State)
	{
	case EScapegoatKingState::Approach:
	{
		if (IsApproachDelayed() || Now < ApproachReadyAt)
		{
			Face(Hazard - GetActorLocation(), DeltaSeconds);
			break;
		}
		if (!Prototype->CanApproachStation())
		{
			StateEndsAt = Now + ApproachTimeout;
			NextProgressCheck = 0.0;
			WatchStation(Hazard, DeltaSeconds);
			break;
		}
		const FVector ToHazard = Hazard - GetActorLocation();
		const bool bAtStation = ToHazard.SizeSquared2D() <= FMath::Square(Prototype->GetKingApproachStopDistance());
		if (bAtStation || Prototype->CanWarnAwayFromStation())
		{
			BlockedAttempts = 0;
			Movement.StopMovementImmediately();
			if (Prototype->CanBeginWarning())
			{
				EnterState(EScapegoatKingState::Telegraph, TelegraphDuration);
			}
			else
			{
				WatchStation(Hazard, DeltaSeconds);
			}
		}
		else if (bStateElapsed || IsMovementBlocked(Hazard))
		{
			Movement.StopMovementImmediately();
			bAdvanceAfterRecovery = false;
			PlanDetour();
			BlockedAttempts = FMath::Min(BlockedAttempts + 1, 3);
			const float Wait = Detour.IsEmpty() ? RecoveryDuration + .5f * BlockedAttempts : ApproachTimeout;
			EnterState(EScapegoatKingState::Recover, Wait);
			if (BlockedAttempts == 1)
			{
				PresentRoyalAction(EScapegoatKingAction::Angry);
			}
			UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT approach blocked at %s; %d recovery waypoints toward %s"),
				*GetActorLocation().ToCompactString(), Detour.Num(), Prototype->GetHazardName());
		}
		else
		{
			WalkToward(Hazard, Prototype->GetKingApproachStopDistance(), DeltaSeconds);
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
				const FVector Goal = Detour.IsEmpty() ? Hazard : Detour[0];
				WalkToward(Goal, Detour.IsEmpty() ? Prototype->GetKingApproachStopDistance() : 18.f, DeltaSeconds, .62f);
			}
		}
		else if (bGrounded)
		{
			Face(Hazard - GetActorLocation(), DeltaSeconds);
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
		if (bStateElapsed && bGrounded && !Prototype->IsCharacterDown(*this) && Now >= ResumeAfterImpactAt)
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
				if (Detour.IsEmpty())
				{
					EnterState(EScapegoatKingState::Approach, ApproachTimeout);
					break;
				}
			}
			if (!Detour.IsEmpty())
			{
				if (bStateElapsed || IsMovementBlocked(Detour[0]))
				{
					Movement.StopMovementImmediately();
					Detour.Reset();
					StateEndsAt = Now + RecoveryDuration;
				}
				else
				{
					WalkToward(Detour[0], 18.f, DeltaSeconds, .82f);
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
		else
		{
			WatchStation(Hazard, DeltaSeconds);
		}
		break;
	}
}

void AScapegoatKing::Face(const FVector& Direction, float DeltaSeconds)
{
	if (Direction.SizeSquared2D() < FMath::Square(20.f))
	{
		return;
	}
	const double Yaw = Direction.Rotation().Yaw;
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Yaw)) > 4.)
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0., Yaw, 0.), DeltaSeconds, 275.f));
	}
}

void AScapegoatKing::WalkToward(const FVector& Goal, float StopDistance, float DeltaSeconds, float Pace)
{
	const FVector Direction = Goal - GetActorLocation();
	Face(Direction, DeltaSeconds);
	const FVector Heading = Direction.GetSafeNormal2D();
	const float Alignment = FMath::Max(.28, FVector::DotProduct(GetActorForwardVector(), Heading));
	const float Arrival = FMath::GetMappedRangeValueClamped(FVector2f(0.f, 115.f), FVector2f(.36f, 1.f),
		static_cast<float>(Direction.Size2D()) - StopDistance);
	AddMovementInput(Heading, Alignment * FMath::Min(Arrival, Pace));
}

void AScapegoatKing::WatchStation(const FVector& Station, float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextIdleGlanceAt)
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		const APawn* Goat = Player ? Player->GetPawn() : nullptr;
		const FVector TowardGoat = Goat ? Goat->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
		if (TowardGoat.SizeSquared2D() > FMath::Square(80.) && TowardGoat.SizeSquared2D() < FMath::Square(310.)
			&& FMath::Abs(TowardGoat.Z) < 70.)
		{
			IdleGlanceDirection = TowardGoat;
			IdleGlanceEndsAt = Now + .9;
			NextIdleGlanceAt = Now + 3.2;
		}
	}
	Face(Now < IdleGlanceEndsAt ? IdleGlanceDirection : Station - GetActorLocation(), DeltaSeconds);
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
	if (bOnScriptedRide || IsRoyalRagdoll() || IsImpactRecoveryLocked())
	{
		return false;
	}
	if (IsStaggerResistant())
	{
		PresentRoyalAction(EScapegoatKingAction::LightHit);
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
	if (!Prototype || State != EScapegoatKingState::Telegraph || IsStaggerResistant() || Prototype->UsesSpatialDemonstrations()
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
	if (NewState == EScapegoatKingState::Interrupted
		|| (Prototype->UsesOrganicFestival() && NewState == EScapegoatKingState::Demonstrate))
	{
		Detour.Reset();
	}
	if (NewState == EScapegoatKingState::Approach)
	{
		LastApproachTarget = Prototype->GetKingApproachGoal();
		ApproachReadyAt = GetWorld()->GetTimeSeconds() + .22;
	}
	else if (NewState == EScapegoatKingState::Interrupted)
	{
		GetCharacterMovement()->StopMovementImmediately();
		ConsumeMovementInputVector();
	}
	else if (NewState == EScapegoatKingState::Telegraph)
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
	const bool bBlocked = NextProgressCheck > 0.0 && DistanceAtLastCheck - Distance < 13.f;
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
	const FVector TowardStation = (Hazard - Here).GetSafeNormal2D();
	const FVector Pad = FVector(Hazard.X, Hazard.Y, Here.Z) - TowardStation * Prototype->GetKingApproachStopDistance() * .75;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatRecoveryPath), false, this);
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(
		Capsule->GetScaledCapsuleRadius() + 2.f, Capsule->GetScaledCapsuleHalfHeight() - 12.f);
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

	if (Detour.IsEmpty() && !Prototype->UsesSpatialDemonstrations() && BlockedAttempts == 0)
	{
		// The legacy lane can require backing out before it exposes a complete route.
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
