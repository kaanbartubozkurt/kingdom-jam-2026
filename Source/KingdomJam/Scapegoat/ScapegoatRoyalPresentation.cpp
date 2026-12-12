#include "ScapegoatKing.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKingAnimation.h"
#include "ScapegoatRagdoll.h"

namespace
{
	const FName RoyalPelvis(TEXT("pelvis"));
	const FName RoyalChest(TEXT("chest"));
	const FName RoyalHead(TEXT("head"));
	const FName RoyalLeftFoot(TEXT("foot_l"));
	const FName RoyalRightFoot(TEXT("foot_r"));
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
	const int32 HeadIndex = Ref.FindBoneIndex(RoyalHead);
	if (ChestIndex == INDEX_NONE || HeadIndex == INDEX_NONE)
	{
		return false;
	}
	const auto ComponentBind = [&Ref](int32 Index)
	{
		FTransform Bind = Ref.GetRefBonePose()[Index];
		for (Index = Ref.GetParentIndex(Index); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
		{
			Bind *= Ref.GetRefBonePose()[Index];
		}
		return Bind;
	};
	// The exporter uses +Y for the king's front in skeletal component space.
	RoyalChestFront = ComponentBind(ChestIndex).InverseTransformVectorNoScale(FVector::RightVector);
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
	Visual.SetLightingChannels(true, true, false);
	// The thick authored brows shadow both eyes under the greybox's high key.
	// A close, unshadowed fill restores the eye whites without editing the atlas.
	USpotLightComponent* FaceFill = NewObject<USpotLightComponent>(this, TEXT("RoyalFaceFill"));
	FaceFill->SetupAttachment(&Visual, RoyalHead);
	FaceFill->SetMobility(EComponentMobility::Movable);
	FaceFill->SetRelativeTransform(FTransform(FRotator(0, -90, 0), FVector(0, 80, 153))
		.GetRelativeTransform(ComponentBind(HeadIndex)));
	FaceFill->SetIntensityUnits(ELightUnits::Candelas);
	FaceFill->SetIntensity(1.15f);
	FaceFill->SetAttenuationRadius(110.f);
	FaceFill->SetInnerConeAngle(14.f);
	FaceFill->SetOuterConeAngle(24.f);
	FaceFill->SetCastShadows(false);
	FaceFill->SetLightingChannels(false, true, false);
	FaceFill->SetMaxDrawDistance(850.f);
	FaceFill->SetIndirectLightingIntensity(0.f);
	FaceFill->RegisterComponent();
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

bool AScapegoatKing::TryStartRoyalRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
	const ScapegoatRagdoll::FKnockdownTuning* Tuning)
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
	const float SpeedScale = Tuning ? Tuning->SpeedScale : 1.f;
	const FVector Planar = FVector(LaunchVelocity.X, LaunchVelocity.Y, 0).GetClampedToMaxSize(365.f * SpeedScale);
	const FVector FromClearance = Anchor + FVector(0, 0, 8);
	const FCollisionShape BodyClearance = FCollisionShape::MakeCapsule(Tuning ? 66.f : 57.f,
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 3.f);
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
	Obstacles.AddObjectTypesToQuery(ECC_PhysicsBody);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatRoyalBodyClearance), false, this);
	if (ImpactSource && FVector::DotProduct(ImpactSource->GetActorLocation() - FromClearance, Planar) < 0.)
	{
		Query.AddIgnoredActor(ImpactSource);
	}
	// The robe, cape and splayed arms sweep wider than the standing capsule.
	// Use the animated reaction in a narrow lane even when the normal launch fits.
	const FVector Direction = Planar.GetSafeNormal2D();
	const FVector End = FromClearance + (Tuning ? Direction * (165.f * SpeedScale) : Planar * .44);
	if (GetWorld()->SweepTestByObjectType(FromClearance, End, FQuat::Identity, Obstacles, BodyClearance, Query)
		|| (Tuning && !ScapegoatRagdoll::HasCourtyardFloor(*this, End)))
	{
		return false;
	}
	RoyalStandingAnchor = Anchor;
	RoyalRagdollOrigin = Visual.GetSocketLocation(RoyalPelvis);
	RoyalRagdollDirection = Direction;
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
	bRoyalComedyRagdoll = Tuning != nullptr;
	RoyalRagdollSpeedScale = SpeedScale;
	RoyalRagdollLiftScale = Tuning ? Tuning->LiftScale : 1.f;
	Visual.SetAllPhysicsLinearVelocity(Planar + FVector(0, 0, FMath::Clamp(LaunchVelocity.Z * .48, 0., 95. * RoyalRagdollLiftScale)));
	const FVector PitchAxis = FVector::CrossProduct(FVector::UpVector, Direction);
	const FVector Spin = PitchAxis * 3.4f * (Tuning ? Tuning->SpinScale : 1.f)
		+ FVector(0, 0, Tuning ? (Tuning->SpinScale - 1.f) * 2.f : 0.f);
	if (Tuning)
	{
		Visual.ForEachBodyBelow(RoyalPelvis, true, false, [](FBodyInstance* Body)
		{
			Body->SetMaxDepenetrationVelocity(230.f);
			Body->SetMaxAngularVelocityInRadians(7.5f, false);
		});
	}
	Visual.AddAngularImpulseInRadians(Spin, RoyalChest, true);
	const double Now = GetWorld()->GetTimeSeconds();
	RoyalSimEndsAt = Now + (Tuning ? Tuning->DownSeconds : .62);
	RoyalSimTimeout = Tuning ? RoyalSimEndsAt + .32 : Now + .94;
	bRoyalRecoveryWaiting = false;
	bRoyalFallCuePending = true;
	UE_LOG(LogKingdomJam, Display, TEXT("SG-22 physical reaction at %s, planar %.0f cm/s"),
		*From.GetLocation().ToCompactString(), Planar.Size());
	return true;
}

bool AScapegoatKing::FindRoyalRecoverySpot(const FVector& Pelvis, FVector& Spot) const
{
	return ScapegoatRagdoll::FindStandingSpot(*this, Pelvis, Spot);
}

bool ScapegoatRagdoll::FindStandingSpot(const ACharacter& Character, const FVector& BodyPoint, FVector& Spot)
{
	const UCapsuleComponent& Capsule = *Character.GetCapsuleComponent();
	const UWorld& World = *Character.GetWorld();
	const FCollisionShape Standing = FCollisionShape::MakeCapsule(
		Capsule.GetScaledCapsuleRadius(), Capsule.GetScaledCapsuleHalfHeight());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatStandingClearance), false, &Character);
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
		const FVector Point = BodyPoint + Offset;
		FHitResult Floor;
		if (World.LineTraceSingleByObjectType(Floor, Point + FVector(0, 0, 55),
				Point - FVector(0, 0, 175), FloorTypes, Query) && Floor.ImpactNormal.Z > .70
			&& Floor.ImpactPoint.Z <= BodyPoint.Z + 8.0)
		{
			const FVector Candidate = Floor.ImpactPoint + FVector(0, 0, Capsule.GetScaledCapsuleHalfHeight() + 2.0);
			if (!World.OverlapAnyTestByObjectType(Candidate, FQuat::Identity, Obstacles, Standing, Query))
			{
				Spot = Candidate;
				return true;
			}
		}
	}
	return false;
}

bool ScapegoatRagdoll::HasCourtyardFloor(const ACharacter& Character, const FVector& Point)
{
	FHitResult Floor;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatLaunchFloor), false, &Character);
	return Character.GetWorld()->LineTraceSingleByObjectType(Floor, Point + FVector(0, 0, 50), Point - FVector(0, 0, 240),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) && Floor.ImpactNormal.Z > .70
		&& IsValid(Floor.GetActor()) && Floor.GetActor()->ActorHasTag(TEXT("CourtyardFloor"));
}

void ScapegoatRagdoll::ConstrainBodies(USkeletalMeshComponent& Visual, FName Pelvis, const FVector& Correction,
	float SpeedLimit, double LiftLimit)
{
	const FVector Inward = Correction.GetSafeNormal();
	Visual.ForEachBodyBelow(Pelvis, true, false, [Correction, Inward, SpeedLimit, LiftLimit](FBodyInstance* Body)
	{
		if (!Correction.IsNearlyZero())
		{
			FTransform Frame = Body->GetUnrealWorldTransform();
			Frame.AddToTranslation(Correction);
			Body->SetBodyTransform(Frame, ETeleportType::TeleportPhysics);
		}
		const FVector Velocity = Body->GetUnrealWorldVelocity();
		if (!Correction.IsNearlyZero() || Velocity.SizeSquared() > FMath::Square(SpeedLimit) || Velocity.Z > LiftLimit)
		{
			FVector Bounded = Velocity.GetClampedToMaxSize(SpeedLimit);
			Bounded.Z = FMath::Min(Bounded.Z, LiftLimit);
			Bounded -= Inward * FMath::Min(0., FVector::DotProduct(Bounded, Inward));
			Body->SetLinearVelocity(Bounded, false);
		}
	});
}

FVector AScapegoatKing::GetRoyalGroundBodyPoint(const FVector& Observer) const
{
	const USkeletalMeshComponent& Visual = *GetMesh();
	FVector Head = Visual.GetSocketLocation(RoyalHead);
	FVector Feet = (Visual.GetSocketLocation(RoyalLeftFoot) + Visual.GetSocketLocation(RoyalRightFoot)) * .5;
	Head.Z = Feet.Z = Observer.Z;
	return FMath::ClosestPointOnSegment(Observer, Head, Feet);
}

void AScapegoatKing::UpdateRoyalPhysics()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bRoyalComedyRagdoll && IsRoyalRagdoll())
	{
		USkeletalMeshComponent& Visual = *GetMesh();
		const FVector Delta = Visual.GetBodyInstance(RoyalPelvis)->GetUnrealWorldTransform().GetLocation() - RoyalRagdollOrigin;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, RoyalRagdollDirection);
		const double Ahead = FVector::DotProduct(Delta, RoyalRagdollDirection);
		const double Across = FVector::DotProduct(Delta, Side);
		const FVector Correction = RoyalRagdollDirection * (FMath::Clamp(Ahead, -26., 165. * RoyalRagdollSpeedScale) - Ahead)
			+ Side * (FMath::Clamp(Across, -45., 45.) - Across)
			+ FVector(0, 0, FMath::Min(Delta.Z, 51. * RoyalRagdollLiftScale) - Delta.Z);
		ScapegoatRagdoll::ConstrainBodies(Visual, RoyalPelvis, Correction, 435.f * RoyalRagdollSpeedScale, 110. * RoyalRagdollLiftScale);
	}
	if (bRoyalFallCuePending && IsRoyalRagdoll() && Prototype)
	{
		const FVector Pelvis = GetMesh()->GetSocketLocation(RoyalPelvis);
		const double Floor = RoyalStandingAnchor.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.;
		if (Pelvis.Z < Floor + 47. || Now >= RoyalSimEndsAt)
		{
			bRoyalFallCuePending = false;
			Prototype->PresentGroundImpact(*this, Pelvis);
		}
	}
	if (IsRoyalRagdoll() && Now >= RoyalSimEndsAt && !FinishRoyalRagdoll(true, Now >= RoyalSimTimeout))
	{
		// Remain down while the body and takeoff area have no standing clearance.
		RoyalSimEndsAt = Now + .10;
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

void AScapegoatKing::Landed(const FHitResult& Hit)
{
	if (Prototype && !bOnScriptedRide && GetVelocity().Z < -180.f)
	{
		Prototype->PresentGroundImpact(*this, Hit.ImpactPoint);
	}
	Super::Landed(Hit);
}

bool AScapegoatKing::FinishRoyalRagdoll(bool bPlayGetUp, bool bAllowFallback)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const FVector Pelvis = Visual.GetSocketLocation(RoyalPelvis);
	FVector Spot = GetActorLocation();
	if (bPlayGetUp && !FindRoyalRecoverySpot(Pelvis, Spot))
	{
		if (!bAllowFallback)
		{
			return false;
		}
		if (!FindRoyalRecoverySpot(RoyalStandingAnchor, Spot))
		{
			if (!bRoyalRecoveryWaiting)
			{
				UE_LOG(LogKingdomJam, Display, TEXT("SG-22A recovery deferred while the body and takeoff area are obstructed"));
				bRoyalRecoveryWaiting = true;
			}
			return false;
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
			Animation->BeginRecovery(bOnFront ? EScapegoatKingAction::GetUpFront : EScapegoatKingAction::GetUpBack, bRoyalComedyRagdoll);
		}
	}
	Visual.SetSimulatePhysics(false);
	Visual.SetAllBodiesPhysicsBlendWeight(0.f);
	Visual.SetCollisionProfileName(RoyalNoCollisionProfile);
	Visual.SetWorldTransform(Visible, false, nullptr, ETeleportType::TeleportPhysics);
	if (bPlayGetUp)
	{
		SetActorLocationAndRotation(Spot, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	}
	Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepWorldTransform);
	RoyalRecoveryStart = Visual.GetRelativeTransform();
	RoyalBlendStartedAt = GetWorld()->GetTimeSeconds();
	RoyalSimEndsAt = -1.0;
	RoyalWalkLockedUntil = RoyalBlendStartedAt + (bPlayGetUp ? bRoyalComedyRagdoll ? UScapegoatKingAnimation::ComedyRecoverySeconds : .84 : 0.);
	bRoyalComedyRagdoll = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (bPlayGetUp)
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG-22 recovery %s, clearance offset %.0f cm"),
			bOnFront ? TEXT("front") : TEXT("back"), FVector::Dist2D(Pelvis, Spot));
	}
	return true;
}

void AScapegoatKing::BeginComedyKnockdown(float DownSeconds)
{
	if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance()))
	{
		Animation->HoldComedyKnockdown(DownSeconds);
		RoyalWalkLockedUntil = GetWorld()->GetTimeSeconds() + DownSeconds + UScapegoatKingAnimation::ComedyRecoverySeconds;
	}
}

bool AScapegoatKing::IsImpactRecoveryLocked() const
{
	return GetWorld()->GetTimeSeconds() < RoyalWalkLockedUntil;
}
