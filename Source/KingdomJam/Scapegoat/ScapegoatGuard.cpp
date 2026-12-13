#include "ScapegoatGuard.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ScapegoatGuardAnimation.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatRagdoll.h"

namespace
{
	const FName GuardRagdollPelvisBone(TEXT("pelvis"));
	const FName Chest(TEXT("chest"));
	const FName GuardRagdollHeadBone(TEXT("head"));
	const FName NoCollision(TEXT("NoCollision"));
	constexpr float SpearReturnSeconds = .28f;
}

const FName AScapegoatGuard::SpearSocket(TEXT("SpearGrip"));

AScapegoatGuard::AScapegoatGuard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SpearBody = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CosmeticSpearBody"));
	SpearBody->SetupAttachment(GetCapsuleComponent());
	SpearBody->InitCapsuleSize(6.f, 138.f);
	SpearBody->SetAbsolute(false, false, true);
	SpearBody->SetCollisionObjectType(ECC_WorldDynamic);
	SpearBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpearBody->SetCollisionResponseToAllChannels(ECR_Ignore);
	SpearBody->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	SpearBody->SetGenerateOverlapEvents(false);
	SpearBody->SetNotifyRigidBodyCollision(true);
	SpearBody->OnComponentHit.AddDynamic(this, &AScapegoatGuard::HandleSpearHit);
	SpearBody->SetCanEverAffectNavigation(false);
	SpearBody->BodyInstance.bUseCCD = true;
	SpearBody->SetLinearDamping(.72f);
	SpearBody->SetAngularDamping(1.7f);
	SpearMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GuardSpear"));
	SpearMesh->SetupAttachment(SpearBody);
	SpearMesh->SetMobility(EComponentMobility::Movable);
	SpearMesh->SetCollisionProfileName(NoCollision);
	SpearMesh->SetGenerateOverlapEvents(false);
	SpearMesh->SetCanEverAffectNavigation(false);
}

bool AScapegoatGuard::EnableGuardPresentation(bool bArmed)
{
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/Guardian/Rig/SK_Guard.SK_Guard"));
	UClass* Blueprint = LoadClass<UScapegoatGuardAnimation>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/Guardian/Animation/ABP_Guard.ABP_Guard_C"));
	UStaticMesh* Spear = bArmed ? LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/GuardSpear/Meshes/SM_GuardSpear.SM_GuardSpear")) : nullptr;
	if (!Asset || !Blueprint || (bArmed && (!Spear || !Asset->FindSocket(SpearSocket))))
	{
		UE_LOG(LogKingdomJam, Error, TEXT("SG-23 missing guard mesh, animation Blueprint, spear, or grip socket."));
		return false;
	}
	USkeletalMeshComponent& Visual = *GetMesh();
	Visual.SetSkeletalMeshAsset(Asset);
	Visual.SetAnimInstanceClass(Blueprint);
	if (!GetGuardAnimation())
	{
		Visual.SetSkeletalMeshAsset(nullptr);
		return false;
	}
	Visual.SetCollisionProfileName(NoCollision);
	Visual.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Visual.bComponentUseFixedSkelBounds = true;
	Visual.SetBoundsScale(1.4f);
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	// Fit the 181 cm presentation and retain the established floor and pursuit marks.
	GetCapsuleComponent()->SetCapsuleSize(40.f, 91.f);
	AddActorWorldOffset(FVector(0, 0, 91.f - HalfHeight), true);
	MeshRest = FTransform(FRotator(0, -90, 0), FVector(0, 0, -91));
	Visual.SetRelativeTransform(MeshRest);
	Visual.RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(
		this, &AScapegoatGuard::GroundRecoveryPose));
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	FTransform ChestBind = FTransform::Identity;
	for (int32 Index = Ref.FindBoneIndex(Chest); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
	{
		ChestBind *= Ref.GetRefBonePose()[Index];
	}
	ChestFront = ChestBind.InverseTransformVectorNoScale(FVector::RightVector);
	if (bArmed)
	{
		SpearMesh->SetStaticMesh(Spear);
		RestoreSpear();
		UE_LOG(LogKingdomJam, Display, TEXT("SG-23 fitted skeletal guard %s with hand socket"), *GetName());
	}
	return true;
}

UScapegoatGuardAnimation* AScapegoatGuard::GetGuardAnimation() const
{
	return Cast<UScapegoatGuardAnimation>(GetMesh()->GetAnimInstance());
}

bool AScapegoatGuard::HasGuardPresentation() const
{
	return GetGuardAnimation() != nullptr;
}

void AScapegoatGuard::SetWindingUp(bool bWindingUp, float Duration)
{
	if (bWinding == bWindingUp)
	{
		return;
	}
	bWinding = bWindingUp;
	if (bWinding)
	{
		ConsumeMovementInputVector();
		GlanceEndsAt = 0.;
		PatrolWalkEndsAt = 0.;
	}
	if (UScapegoatGuardAnimation* Animation = GetGuardAnimation())
	{
		if (bWinding)
		{
			// A new warning can overlap the tail of an animated get-up.
			AnimatedGetUpAt = -1.;
			if (IsSpearLoose())
			{
				RegripAt = GetWorld()->GetTimeSeconds();
			}
			Animation->Present(EScapegoatGuardAction::Windup, Duration);
		}
		else
		{
			Animation->EndWindup();
		}
	}
}

void AScapegoatGuard::PresentAttack()
{
	AttackSettlesAt = GetWorld()->GetTimeSeconds() + .30;
	if (UScapegoatGuardAnimation* Animation = GetGuardAnimation())
	{
		Animation->Present(EScapegoatGuardAction::Attack);
	}
}

void AScapegoatGuard::PresentLightHit()
{
	// A glance that does not interrupt the actual strike keeps its warning pose.
	if (UScapegoatGuardAnimation* Animation = GetGuardAnimation(); Animation && !bWinding)
	{
		Animation->Present(EScapegoatGuardAction::LightHit);
	}
}

bool AScapegoatGuard::CanPursueKing(const FVector& Post, const FVector& KingLocation, bool bPursuitRequested)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bPursuitRequested || FVector::DistSquared2D(Post, KingLocation) > FMath::Square(1650.))
	{
		PursuitEndsAt = 0.;
		return false;
	}
	if (Now < PursuitResumesAt || Now < AttackSettlesAt)
	{
		return false;
	}
	if (PursuitEndsAt <= 0.)
	{
		PursuitEndsAt = Now + 4.;
	}
	if (Now >= PursuitEndsAt)
	{
		PursuitEndsAt = 0.;
		PursuitResumesAt = Now + 1.15;
		return false;
	}
	PatrolWalkEndsAt = 0.;
	GlanceEndsAt = 0.;
	return true;
}

void AScapegoatGuard::Patrol(const FVector& Post, const FVector& Axis, const ACharacter* Goat, const FVector& KingLocation)
{
	UCharacterMovementComponent& Movement = *GetCharacterMovement();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Movement.IsMovingOnGround() || Now < AttackSettlesAt)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector ToPost = Post - Here;
	const bool bNearPost = ToPost.SizeSquared2D() <= FMath::Square(175.);
	const FVector TowardGoat = Goat ? Goat->GetActorLocation() - Here : FVector::ZeroVector;
	if (bNearPost && Goat && Now >= NextGlanceAt && TowardGoat.SizeSquared2D() <= FMath::Square(345.)
		&& TowardGoat.SizeSquared2D() >= FMath::Square(75.) && FMath::Abs(TowardGoat.Z) <= 95.
		&& Goat->GetVelocity().SizeSquared2D() >= FMath::Square(95.))
	{
		const FCollisionQueryParams Sight(SCENE_QUERY_STAT(ScapegoatGuardAttention), false, this);
		if (!GetWorld()->LineTraceTestByObjectType(Here, Goat->GetActorLocation(),
			FCollisionObjectQueryParams(ECC_WorldStatic), Sight))
		{
			GlanceDirection = TowardGoat;
			GlanceEndsAt = Now + .62;
			NextGlanceAt = Now + 2.8;
		}
	}
	if (Now < GlanceEndsAt)
	{
		FaceBetweenAttacks(GlanceDirection);
		return;
	}

	if (PatrolAt < 0.)
	{
		PatrolAt = Now + .8;
	}
	if (PatrolWalkEndsAt > Now && FVector::DistSquared2D(PatrolGoal, Here) > FMath::Square(25.))
	{
		const FVector Heading = (PatrolGoal - Here).GetSafeNormal2D();
		FaceBetweenAttacks(Heading * 100.);
		if (FVector::DotProduct(Heading, GetActorForwardVector()) >= .55)
		{
			AddMovementInput(Heading, .38f);
		}
		return;
	}
	PatrolWalkEndsAt = 0.;

	if (Now >= PatrolAt)
	{
		const bool bAtPost = ToPost.SizeSquared2D() <= FMath::Square(34.);
		const FVector Destination = bAtPost ? Post + Axis * (105. * PatrolSide) : Post;
		const UCapsuleComponent& Capsule = *GetCapsuleComponent();
		const FVector Start = Here + FVector(0, 0, 5);
		const FVector End(Destination.X, Destination.Y, Start.Z);
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(),
			Capsule.GetScaledCapsuleHalfHeight() - 6.f);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardPatrol), false, this);
		const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
		FHitResult Floor;
		if (!GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, Capsule.GetCollisionObjectType(), Shape, Query, Responses)
			&& GetWorld()->LineTraceSingleByObjectType(Floor, End, End - FVector(0, 0, 140),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query)
			&& Movement.IsWalkable(Floor))
		{
			PatrolGoal = Destination;
			PatrolWalkEndsAt = Now + FMath::Clamp(FVector::Dist2D(Here, Destination) / 85., 1.5, 6.);
			PatrolAt = PatrolWalkEndsAt + .65;
		}
		else
		{
			PatrolAt = Now + 1.2;
		}
		if (bAtPost)
		{
			PatrolSide *= -1.f;
		}
	}
	FaceBetweenAttacks(KingLocation - Here);
}

void AScapegoatGuard::FaceBetweenAttacks(const FVector& Direction)
{
	if (bWinding || !GetCharacterMovement()->IsMovingOnGround() || Direction.SizeSquared2D() < FMath::Square(24.))
	{
		return;
	}
	GetCharacterMovement()->bOrientRotationToMovement = false;
	const double Yaw = Direction.Rotation().Yaw;
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Yaw)) > 5.)
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0., Yaw, 0.),
			GetWorld()->GetDeltaSeconds(), 300.f));
	}
}

bool AScapegoatGuard::IsPhysicallyDown() const
{
	return IsGuardRagdoll() || GetWorld()->GetTimeSeconds() < PhysicsStandUntil;
}

bool AScapegoatGuard::TryStartGuardRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
	const ScapegoatRagdoll::FKnockdownTuning* Tuning)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const UPhysicsAsset* Physics = Visual.GetPhysicsAsset();
	if (!HasGuardPresentation() || !Physics || Physics->FindBodyIndex(GuardRagdollPelvisBone) == INDEX_NONE
		|| IsPhysicallyDown()
		|| !ScapegoatRagdoll::FindStandingSpot(*this, GetActorLocation(), StandingAnchor))
	{
		return false;
	}
	const float SpeedScale = Tuning ? Tuning->SpeedScale : 1.f;
	const FVector Planar = LaunchVelocity.GetSafeNormal2D() * FMath::Min(LaunchVelocity.Size2D(), 315. * SpeedScale);
	const FVector From = StandingAnchor + FVector(0, 0, 8);
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obstacles.AddObjectTypesToQuery(ECC_PhysicsBody);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardBodyClearance), false, this);
	if (ImpactSource && FVector::DotProduct(ImpactSource->GetActorLocation() - From, Planar) < 0.)
	{
		Query.AddIgnoredActor(ImpactSource);
	}
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(Tuning ? 64.f : 55.f, 85.f);
	const FVector Direction = Planar.GetSafeNormal2D();
	const FVector End = From + (Tuning ? Direction * (140.f * SpeedScale) : Planar * .42);
	if (GetWorld()->SweepTestByObjectType(From, End, FQuat::Identity, Obstacles, Clearance, Query)
		|| (Tuning && !ScapegoatRagdoll::HasCourtyardFloor(*this, End)))
	{
		return false;
	}
	DropSpear(LaunchVelocity / SpeedScale);
	RecoveryFloorOffset = 0.;
	RagdollOrigin = Visual.GetSocketLocation(GuardRagdollPelvisBone);
	LastRenderedRagdollPelvis = RagdollOrigin;
	RagdollDirection = Direction;
	TArray<FTransform, TInlineAllocator<4>> Poses;
	for (const USkeletalBodySetup* Body : Physics->SkeletalBodySetups)
	{
		Poses.Add(Visual.GetSocketTransform(Body->BoneName));
	}
	Visual.DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Visual.SetCollisionProfileName(TEXT("Ragdoll"));
	Visual.SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Visual.SetCollisionResponseToAllChannels(ECR_Ignore);
	Visual.SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Visual.SetSimulatePhysics(true);
	if (!Visual.IsSimulatingPhysics(GuardRagdollPelvisBone))
	{
		Visual.SetSimulatePhysics(false);
		Visual.SetCollisionProfileName(NoCollision);
		Visual.AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
		Visual.SetRelativeTransform(MeshRest);
		return false;
	}
	Visual.SetAllBodiesPhysicsBlendWeight(1.f);
	for (int32 Index = 0; Index < Poses.Num(); ++Index)
	{
		if (FBodyInstance* Body = Visual.GetBodyInstance(Physics->SkeletalBodySetups[Index]->BoneName))
		{
			// Start at the displayed pose after movement or a teleport. Discard
			// the stale kinematic velocity of the standing collision bodies.
			Body->SetBodyTransform(Poses[Index], ETeleportType::ResetPhysics);
			Body->SetAngularVelocityInRadians(FVector::ZeroVector, false);
			Body->SetMaxDepenetrationVelocity(230.f);
			Body->SetMaxAngularVelocityInRadians(7.f, false);
		}
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RagdollSpeedScale = SpeedScale;
	RagdollLiftScale = Tuning ? Tuning->LiftScale : 1.f;
	Visual.SetAllPhysicsLinearVelocity(Planar + FVector(0, 0, FMath::Clamp(LaunchVelocity.Z * .48, 0., 95. * RagdollLiftScale)));
	const FVector Spin = FVector::CrossProduct(FVector::UpVector, Direction) * 2.8 * (Tuning ? Tuning->SpinScale : 1.f)
		+ FVector(0, 0, Tuning ? (Tuning->SpinScale - 1.f) * 2.f : 0.f);
	Visual.AddAngularImpulseInRadians(Spin, Chest, true);
	const double Now = GetWorld()->GetTimeSeconds();
	SimEndsAt = Now + (Tuning ? Tuning->DownSeconds : .58);
	FallbackAt = Tuning ? SimEndsAt + .33 : Now + .91;
	bWaitingForClearance = false;
	UE_LOG(LogKingdomJam, Display, TEXT("SG-23 %s entered ragdoll; planar %.0f cm/s"), *GetName(), Planar.Size());
	return true;
}

void AScapegoatGuard::BeginKnockdown(const FVector& LaunchVelocity, float Duration, bool bDropSpear, bool bComedy)
{
	bComedyKnockdown = bComedy;
	FallCueAt = GetWorld()->GetTimeSeconds() + (bComedy ? .15 : Duration * .20);
	if (bDropSpear)
	{
		DropSpear(LaunchVelocity);
	}
	if (UScapegoatGuardAnimation* Animation = GetGuardAnimation())
	{
		// During physics the clip supplies limb animation below the simulated torso.
		Animation->Present(EScapegoatGuardAction::Knockdown, bComedy ? .78f : Duration);
		if (!IsGuardRagdoll())
		{
			AnimatedGetUpAt = GetWorld()->GetTimeSeconds() + Duration;
		}
	}
}

bool AScapegoatGuard::TryRecoverFromPhysics(double Now)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const FVector BodyPoint = Visual.GetSocketLocation(GuardRagdollPelvisBone);
	const bool bFaceDown = Visual.GetSocketQuaternion(Chest).RotateVector(ChestFront).Z < 0.f;
	UScapegoatGuardAnimation* Animation = GetGuardAnimation();
	const EScapegoatGuardAction Action = bFaceDown ? EScapegoatGuardAction::RecoveryFront : EScapegoatGuardAction::RecoveryBack;
	FVector Spot;
	FRotator Yaw;
	const bool bAllowFallback = Now >= FallbackAt;
	bool bClear = ScapegoatRagdoll::FindGetUpSpot(*this, Animation ? Animation->Actions.FindRef(Action) : nullptr,
		MeshRest, GuardRagdollPelvisBone, GuardRagdollHeadBone, bFaceDown, bAllowFallback ? &StandingAnchor : nullptr, Spot, Yaw);
	if (!bClear && bAllowFallback)
	{
		// The point where the guard fell may have been occupied by a newly moved prop.
		for (const FVector& Offset : { FVector(115., 0., 0.), FVector(-115., 0., 0.),
			FVector(0., 115., 0.), FVector(0., -115., 0.) })
		{
			if (ScapegoatRagdoll::FindStandingSpot(*this, StandingAnchor + Offset, Spot)
				&& ScapegoatRagdoll::HasCourtyardFloor(*this, Spot))
			{
				bClear = true;
				break;
			}
		}
	}
	if (!bClear)
	{
		if (bAllowFallback && !bWaitingForClearance)
		{
			bWaitingForClearance = true;
			UE_LOG(LogKingdomJam, Display, TEXT("SG-23 %s waiting for standing clearance"), *GetName());
		}
		return false;
	}
	if (Animation)
	{
		const FTransform MeshWorld = MeshRest * FTransform(Yaw, Spot);
		// Floor projection may move the simulated presentation during this tick.
		// Start the blend at the pelvis position shown on the preceding frame.
		const FVector WorldOffset = (LastRenderedRagdollPelvis - BodyPoint).GetClampedToMaxSize(48.);
		Animation->BeginRecovery(bFaceDown, bComedyKnockdown, &MeshWorld, WorldOffset);
	}
	Visual.SetSimulatePhysics(false);
	Visual.SetAllBodiesPhysicsBlendWeight(0.f);
	Visual.SetCollisionProfileName(NoCollision);
	SetActorLocationAndRotation(Spot, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	Visual.AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	Visual.SetRelativeTransform(MeshRest);
	RecoveryFloorOffset = 0.;
	SimEndsAt = -1.0;
	PhysicsStandUntil = Now + (bComedyKnockdown ? UScapegoatGuardAnimation::ComedyRecoverySeconds : UScapegoatGuardAnimation::RecoverySeconds);
	RegripAt = Now + .27;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (Animation)
	{
		Visual.TickAnimation(0.f, false);
		Visual.RefreshBoneTransforms();
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG-23 %s physical recovery, clearance offset %.0f cm"),
		*GetName(), FVector::Dist2D(BodyPoint, Spot));
	return true;
}

bool AScapegoatGuard::IsSpearLoose() const
{
	return SpearBody->IsSimulatingPhysics();
}

double AScapegoatGuard::GetPresentedFloorZ() const
{
	return ScapegoatRagdoll::GetLowestMeshPoint(*GetMesh());
}

void AScapegoatGuard::GroundRecoveryPose()
{
	if (!IsGuardRagdoll())
	{
		const UScapegoatGuardAnimation* Animation = GetGuardAnimation();
		ScapegoatRagdoll::GroundGetUpPose(*this, MeshRest, Animation ? Animation->GetGroundingWeight() : 0.f,
			RecoveryFloorOffset);
	}
}

void AScapegoatGuard::DropSpear(const FVector& LaunchVelocity)
{
	if (IsSpearLoose() || !SpearMesh->GetStaticMesh())
	{
		return;
	}
	RegripAt = -1.;
	SpearReturnStartedAt = -1.;
	bSpearLandCuePlayed = false;
	SpearBody->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	// Physics only, with static world response. Headbutt, prop and bond queries
	// never see this detached component and it can't impart momentum to a pawn or prop.
	SpearBody->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	SpearBody->SetSimulatePhysics(true);
	if (!IsSpearLoose())
	{
		RestoreSpear();
		return;
	}
	const FVector Planar = LaunchVelocity.GetSafeNormal2D() * FMath::Min(LaunchVelocity.Size2D() * .28, 245.);
	const FVector Spin = FVector::CrossProduct(FVector::UpVector, Planar.GetSafeNormal2D());
	SpearBody->SetPhysicsLinearVelocity(FVector::ZeroVector);
	SpearBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	SpearBody->AddImpulse(Planar + FVector(0, 0, 115), NAME_None, true);
	SpearBody->SetPhysicsMaxAngularVelocityInRadians(7.f);
	SpearBody->AddAngularImpulseInRadians(Spin * 4.2 + FVector(0, 0, 1.8), NAME_None, true);
	UE_LOG(LogKingdomJam, Display, TEXT("SG-23 %s detached spear"), *GetName());
}

void AScapegoatGuard::HandleSpearHit(UPrimitiveComponent*, AActor*, UPrimitiveComponent* OtherComponent,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (bSpearLandCuePlayed || !IsSpearLoose() || !OtherComponent
		|| OtherComponent->GetCollisionObjectType() != ECC_WorldStatic || Hit.ImpactNormal.Z < .55
		|| NormalImpulse.Z <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	bSpearLandCuePlayed = true;
	if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
	{
		Mode->PresentSpearLanding(Hit.ImpactPoint);
	}
}

void AScapegoatGuard::RestoreSpear()
{
	SpearBody->SetSimulatePhysics(false);
	SpearBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpearBody->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SpearSocket);
	SpearBody->SetRelativeLocation(FVector(0, 0, ShaftGripOffset), false, nullptr, ETeleportType::TeleportPhysics);
	SpearBody->SetWorldScale3D(FVector::OneVector);
	RegripAt = -1.0;
	SpearReturnStartedAt = -1.0;
}

void AScapegoatGuard::UpdateSpearReturn(double Now)
{
	if (RegripAt >= 0. && Now >= RegripAt)
	{
		RegripAt = -1.;
		if (IsSpearLoose())
		{
			SpearBody->SetSimulatePhysics(false);
			SpearBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			SpearReturnStart = SpearBody->GetComponentTransform();
			SpearReturnStartedAt = Now;
		}
	}
	if (SpearReturnStartedAt < 0.)
	{
		return;
	}
	const float Progress = (Now - SpearReturnStartedAt) / SpearReturnSeconds;
	if (Progress >= 1.f)
	{
		RestoreSpear();
		return;
	}
	const FTransform Grip = GetMesh()->GetSocketTransform(SpearSocket);
	const FTransform Target(Grip.GetRotation(), Grip.TransformPosition(FVector(0, 0, ShaftGripOffset)));
	FTransform Frame;
	Frame.Blend(SpearReturnStart, Target, FMath::SmoothStep(0.f, 1.f, Progress));
	// Lift the shaft along the return so its ends clear the ground while turning.
	const double Arc = 4. * Progress * (1. - Progress);
	const double TipAllowance = 138. * FMath::Abs(Frame.GetUnitAxis(EAxis::Z).Z);
	const double Ground = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Clearance = FMath::Max(0., Ground + TipAllowance - Frame.GetLocation().Z);
	Frame.AddToTranslation(FVector(0, 0, 18. * Arc + Clearance * FMath::Min(1., 5. * Arc)));
	SpearBody->SetWorldTransform(Frame, false, nullptr, ETeleportType::TeleportPhysics);
}

void AScapegoatGuard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsGuardRagdoll())
	{
		// Let the simulated torso settle on its collision shapes. Floor projection for the animated limbs is visual only.
		USkeletalMeshComponent& Visual = *GetMesh();
		const FVector Displacement = Visual.GetBodyInstance(GuardRagdollPelvisBone)->GetUnrealWorldTransform().GetLocation() - RagdollOrigin;
		const FVector SideAxis = FVector::CrossProduct(FVector::UpVector, RagdollDirection);
		const double Ahead = FVector::DotProduct(Displacement, RagdollDirection);
		const double Across = FVector::DotProduct(Displacement, SideAxis);
		const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const double Floor = StandingAnchor.Z - HalfHeight - 2.;
		const double PresentedFloor = GetPresentedFloorZ();
		// In a prone pose the animated limbs can extend well below the simulated torso.
		const double Lift = FMath::Clamp(Floor + .5 - PresentedFloor, 0., 2. * HalfHeight);
		if (FallCueAt >= 0. && Now >= FallCueAt && (Lift > 0. || Now >= SimEndsAt
			|| (bComedyKnockdown && PresentedFloor <= Floor + 4.)))
		{
			if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
			{
				Mode->PresentGroundImpact(*this, Visual.GetSocketLocation(GuardRagdollPelvisBone));
			}
			FallCueAt = -1.;
		}
		// Move the articulated pose together when a contact kicks it outside
		// the knockdown envelope and absorb the velocity into the boundary.
		const FVector Correct = RagdollDirection * (FMath::Clamp(Ahead, -24., 140. * RagdollSpeedScale) - Ahead)
			+ SideAxis * (FMath::Clamp(Across, -40., 40.) - Across)
			+ FVector(0, 0, FMath::Min(Displacement.Z, 43. * RagdollLiftScale) - Displacement.Z);
		ScapegoatRagdoll::ConstrainBodies(Visual, GuardRagdollPelvisBone, Correct, 385.f * RagdollSpeedScale, 115. * RagdollLiftScale);
		if (Lift > 0.)
		{
			// The body update feeds the next physics step. Correct this rendered
			// pose now without moving the bodies a second time.
			Visual.MoveComponent(FVector(0, 0, Lift), Visual.GetComponentQuat(), false, nullptr,
				MOVECOMP_SkipPhysicsMove, ETeleportType::TeleportPhysics);
		}
		if (Now >= SimEndsAt && !TryRecoverFromPhysics(Now))
		{
			SimEndsAt = Now + .10;
		}
		if (IsGuardRagdoll())
		{
			LastRenderedRagdollPelvis = Visual.GetSocketLocation(GuardRagdollPelvisBone);
		}
	}
	if (!IsGuardRagdoll() && FallCueAt >= 0. && Now >= FallCueAt && GetCharacterMovement()->IsMovingOnGround())
	{
		if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
		{
			Mode->PresentGroundImpact(*this, GetActorLocation());
		}
		FallCueAt = -1.;
	}
	if (AnimatedGetUpAt >= 0.0 && Now >= AnimatedGetUpAt && GetCharacterMovement()->IsMovingOnGround())
	{
		if (UScapegoatGuardAnimation* Animation = GetGuardAnimation())
		{
			Animation->BeginRecovery(false, bComedyKnockdown);
		}
		if (bComedyKnockdown)
		{
			PhysicsStandUntil = Now + UScapegoatGuardAnimation::ComedyRecoverySeconds;
		}
		AnimatedGetUpAt = -1.0;
		RegripAt = Now + .27;
	}
	UpdateSpearReturn(Now);
}

void AScapegoatGuard::EndPlay(const EEndPlayReason::Type Reason)
{
	SpearBody->SetSimulatePhysics(false);
	SpearBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Super::EndPlay(Reason);
}
