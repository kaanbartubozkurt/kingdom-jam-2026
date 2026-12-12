#include "ScapegoatKing.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKingAnimation.h"

namespace
{
	const FName RoyalPelvis(TEXT("pelvis"));
	const FName RoyalChest(TEXT("chest"));
	const FName RoyalHead(TEXT("head"));
	const FName RoyalRagdollProfile(TEXT("Ragdoll"));
	const FName RoyalNoCollisionProfile(TEXT("NoCollision"));
}

bool AScapegoatKing::EnableRoyalPresentation()
{
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/King/Rig/SK_King.SK_King"));
	UClass* Blueprint = LoadClass<UScapegoatKingAnimation>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/King/Animation/ABP_King.ABP_King_C"));
	if (!Asset || !Blueprint)
	{
		UE_LOG(LogKingdomJam, Error, TEXT("SG-22 king Visual or animation Blueprint missing. Using the comparison pawn."));
		return false;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const int32 ChestIndex = Ref.FindBoneIndex(RoyalChest);
	if (ChestIndex == INDEX_NONE)
	{
		return false;
	}
	FTransform ChestBind = Ref.GetRefBonePose()[ChestIndex];
	for (int32 Index = Ref.GetParentIndex(ChestIndex); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
	{
		ChestBind *= Ref.GetRefBonePose()[Index];
	}
	// The exporter uses +Y for the king's front in skeletal component space.
	RoyalChestFront = ChestBind.InverseTransformVectorNoScale(FVector::RightVector);
	USkeletalMeshComponent& Visual = *GetMesh();
	Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepRelativeTransform);
	Visual.SetSkeletalMeshAsset(Asset);
	Visual.SetAnimInstanceClass(Blueprint);
	Visual.SetCollisionProfileName(RoyalNoCollisionProfile);
	Visual.bComponentUseFixedSkelBounds = true;
	Visual.SetBoundsScale(1.40f);
	Visual.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	// Fit the 80 cm torso while keeping the established floor and catapult marks.
	GetCapsuleComponent()->SetCapsuleSize(40.f, HalfHeight);
	RoyalMeshRest = FTransform(FRotator(0, -90, 0), FVector(0, 0, -HalfHeight));
	Visual.SetRelativeTransform(RoyalMeshRest);
	TInlineComponentArray<UStaticMeshComponent*> Shapes(this);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (Shape->GetAttachParent() == PresentationRoot)
		{
			Shape->SetVisibility(false);
		}
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG-22 using the DevB skeletal king"));
	return true;
}

bool AScapegoatKing::HasRoyalPresentation() const
{
	return Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance()) != nullptr;
}

void AScapegoatKing::PresentRoyalAction(EScapegoatKingAction Action, float Duration)
{
	if (!IsRoyalRagdoll())
	{
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance()))
		{
			Animation->Present(Action, Duration);
		}
	}
}

bool AScapegoatKing::TryStartRoyalRagdoll(const FVector& LaunchVelocity)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	if (!HasRoyalPresentation() || !Visual.GetPhysicsAsset() || Visual.GetPhysicsAsset()->FindBodyIndex(RoyalPelvis) == INDEX_NONE
		|| bOnScriptedRide || IsRoyalRagdoll() || RoyalBlendStartedAt >= 0.0)
	{
		return false;
	}
	FVector Anchor;
	if (!FindRoyalRecoverySpot(GetActorLocation(), Anchor))
	{
		return false;
	}
	const FVector Planar = FVector(LaunchVelocity.X, LaunchVelocity.Y, 0).GetClampedToMaxSize(365.f);
	const FVector FromClearance = Anchor + FVector(0, 0, 8);
	const FCollisionShape BodyClearance = FCollisionShape::MakeCapsule(57.f,
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 3.f);
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obstacles.AddObjectTypesToQuery(ECC_PhysicsBody);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatRoyalBodyClearance), false, this);
	// The robe, cape and splayed arms sweep wider than the standing capsule.
	// Use the animated reaction in a narrow lane even when the normal launch fits.
	if (GetWorld()->SweepTestByObjectType(FromClearance, FromClearance + Planar * .44,
		FQuat::Identity, Obstacles, BodyClearance, Query))
	{
		return false;
	}
	RoyalStandingAnchor = Anchor;
	const FTransform From = Visual.GetComponentTransform();
	Visual.DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	Visual.SetCollisionProfileName(RoyalRagdollProfile);
	Visual.SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Visual.SetSimulatePhysics(true);
	if (!Visual.IsSimulatingPhysics(RoyalPelvis))
	{
		Visual.SetSimulatePhysics(false);
		Visual.SetCollisionProfileName(RoyalNoCollisionProfile);
		Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepWorldTransform);
		Visual.SetRelativeTransform(RoyalMeshRest);
		return false;
	}
	Visual.SetAllBodiesPhysicsBlendWeight(1.f);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Visual.SetAllPhysicsLinearVelocity(Planar + FVector(0, 0, FMath::Clamp(LaunchVelocity.Z * .48, 0., 95.)));
	const FVector PitchAxis = FVector::CrossProduct(FVector::UpVector, Planar.GetSafeNormal2D());
	Visual.AddAngularImpulseInRadians(PitchAxis * 3.4f, RoyalChest, true);
	const double Now = GetWorld()->GetTimeSeconds();
	RoyalSimEndsAt = Now + .62;
	RoyalSimTimeout = Now + .94;
	UE_LOG(LogKingdomJam, Display, TEXT("SG-22 physical reaction at %s, planar %.0f cm/s"),
		*From.GetLocation().ToCompactString(), Planar.Size());
	return true;
}

bool AScapegoatKing::FindRoyalRecoverySpot(const FVector& Pelvis, FVector& Spot) const
{
	const UCapsuleComponent& Capsule = *GetCapsuleComponent();
	const FCollisionShape Standing = FCollisionShape::MakeCapsule(
		Capsule.GetScaledCapsuleRadius() - 1.f, Capsule.GetScaledCapsuleHalfHeight() - 1.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatRoyalRecovery), false, this);
	const FCollisionObjectQueryParams FloorTypes(ECC_WorldStatic);
	FCollisionObjectQueryParams Obstacles = FloorTypes;
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obstacles.AddObjectTypesToQuery(ECC_PhysicsBody);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	for (const FVector& Offset : { FVector(0, 0, 0), FVector(24, 0, 0), FVector(-24, 0, 0),
		FVector(0, 24, 0), FVector(0, -24, 0), FVector(49, 0, 0), FVector(-49, 0, 0),
		FVector(0, 49, 0), FVector(0, -49, 0), FVector(49, 49, 0), FVector(-49, 49, 0),
		FVector(49, -49, 0), FVector(-49, -49, 0) })
	{
		const FVector Point = Pelvis + Offset;
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Point + FVector(0, 0, 55),
				Point - FVector(0, 0, 175), FloorTypes, Query) && Floor.ImpactNormal.Z > .70)
		{
			const FVector Candidate = Floor.ImpactPoint + FVector(0, 0, Capsule.GetScaledCapsuleHalfHeight() + 2.0);
			if (!GetWorld()->OverlapAnyTestByObjectType(Candidate, FQuat::Identity, Obstacles, Standing, Query))
			{
				Spot = Candidate;
				return true;
			}
		}
	}
	return false;
}

void AScapegoatKing::UpdateRoyalPhysics()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (IsRoyalRagdoll() && Now >= RoyalSimEndsAt)
	{
		FinishRoyalRagdoll(true, Now >= RoyalSimTimeout);
	}
	if (RoyalBlendStartedAt >= 0.0)
	{
		const float Age = (Now - RoyalBlendStartedAt) / UScapegoatKingAnimation::RecoveryBlendSeconds;
		FTransform Frame;
		Frame.Blend(RoyalRecoveryStart, RoyalMeshRest, FMath::SmoothStep(0.f, 1.f, Age));
		GetMesh()->SetRelativeTransform(Frame);
		if (Age >= 1.f)
		{
			RoyalBlendStartedAt = -1.0;
		}
	}
}

void AScapegoatKing::FinishRoyalRagdoll(bool bPlayGetUp, bool bAllowFallback)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const FVector Pelvis = Visual.GetSocketLocation(RoyalPelvis);
	FVector Spot;
	if (!FindRoyalRecoverySpot(Pelvis, Spot))
	{
		if (!bAllowFallback)
		{
			return;
		}
		if (!FindRoyalRecoverySpot(RoyalStandingAnchor, Spot))
		{
			// Keep the encounter recoverable if new geometry blocks every sampled spot.
			Spot = RoyalStandingAnchor;
			UE_LOG(LogKingdomJam, Warning, TEXT("SG-22 recovery found no clear standing spot around the body or takeoff point."));
		}
	}
	const FVector ChestFront = Visual.GetSocketQuaternion(RoyalChest).RotateVector(RoyalChestFront);
	const bool bOnFront = ChestFront.Z < 0.f;
	const FVector LieAxis = (Visual.GetSocketLocation(RoyalHead) - Pelvis).GetSafeNormal2D();
	const FVector Facing = bOnFront ? LieAxis : -LieAxis;
	const FRotator Yaw = Facing.IsNearlyZero() ? GetActorRotation() : Facing.Rotation();
	const FTransform Visible = Visual.GetComponentTransform();
	if (bPlayGetUp)
	{
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(Visual.GetAnimInstance()))
		{
			Animation->BeginRecovery(bOnFront ? EScapegoatKingAction::GetUpFront : EScapegoatKingAction::GetUpBack);
		}
	}
	Visual.SetSimulatePhysics(false);
	Visual.SetAllBodiesPhysicsBlendWeight(0.f);
	Visual.SetCollisionProfileName(RoyalNoCollisionProfile);
	Visual.SetWorldTransform(Visible, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorLocationAndRotation(Spot, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepWorldTransform);
	RoyalRecoveryStart = Visual.GetRelativeTransform();
	RoyalBlendStartedAt = GetWorld()->GetTimeSeconds();
	RoyalSimEndsAt = -1.0;
	RoyalWalkLockedUntil = RoyalBlendStartedAt + (bPlayGetUp ? .84 : 0.);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UE_LOG(LogKingdomJam, Display, TEXT("SG-22 recovery %s, clearance offset %.0f cm"),
		bOnFront ? TEXT("front") : TEXT("back"), FVector::Dist2D(Pelvis, Spot));
}
