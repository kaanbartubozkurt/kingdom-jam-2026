#include "ScapegoatKing.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/PoseSnapshot.h"
#include "Animation/Skeleton.h"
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
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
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
	Visual.RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(
		this, &AScapegoatKing::GroundRecoveryPose));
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

bool AScapegoatKing::PresentRoyalAction(EScapegoatKingAction Action, float Duration)
{
	if (!IsRoyalRagdoll())
	{
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance()))
		{
			return Animation->Present(Action, Duration);
		}
	}
	return false;
}

bool AScapegoatKing::TryStartRoyalRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
	const ScapegoatRagdoll::FKnockdownTuning* Tuning)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(Visual.GetAnimInstance());
	if (!Animation || !Visual.GetPhysicsAsset() || Visual.GetPhysicsAsset()->FindBodyIndex(RoyalPelvis) == INDEX_NONE
		|| bOnScriptedRide || IsRoyalRagdoll() || Animation->RecoveryPoseWeight > UE_KINDA_SMALL_NUMBER)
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

bool ScapegoatRagdoll::FindGetUpSpot(const ACharacter& Character, const UAnimSequence* Sequence, const FTransform& MeshRest,
	FName PelvisBone, FName HeadBone, bool bFaceDown, const FVector* Fallback, FVector& Spot, FRotator& Yaw)
{
	const USkeletalMeshComponent& Visual = *Character.GetMesh();
	const FVector Pelvis = Visual.GetSocketLocation(PelvisBone);
	const FVector Torso = Visual.GetSocketLocation(HeadBone) - Pelvis;
	const FVector LieAxis = Torso.SizeSquared2D() >= FMath::Square(20.) ? Torso.GetSafeNormal2D() : FVector::ZeroVector;
	Yaw = Character.GetActorRotation();
	if (!LieAxis.IsNearlyZero())
	{
		Yaw = (bFaceDown ? LieAxis : -LieAxis).Rotation();
		if (Sequence && Sequence->GetSkeleton())
		{
			const FReferenceSkeleton& Ref = Sequence->GetSkeleton()->GetReferenceSkeleton();
			const auto GetEntryBone = [Sequence, &Ref](int32 Index)
			{
				FTransform Frame = FTransform::Identity;
				for (; Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
				{
					FTransform Local;
					Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(0.), false);
					Frame *= Local;
				}
				return Frame.GetLocation();
			};
			const int32 PelvisIndex = Ref.FindBoneIndex(PelvisBone);
			const int32 HeadIndex = Ref.FindBoneIndex(HeadBone);
			if (PelvisIndex != INDEX_NONE && HeadIndex != INDEX_NONE)
			{
				const FVector EntryPelvis = MeshRest.TransformPosition(GetEntryBone(PelvisIndex));
				const FVector EntryHead = MeshRest.TransformPosition(GetEntryBone(HeadIndex));
				const FVector EntryAxis = (EntryHead - EntryPelvis).GetSafeNormal2D();
				if (!EntryAxis.IsNearlyZero())
				{
					// Match the clip's opening body axis and pelvis before picking a standing capsule.
					Yaw.Yaw = FMath::FindDeltaAngleDegrees(EntryAxis.Rotation().Yaw, LieAxis.Rotation().Yaw);
					const FVector Offset = Yaw.RotateVector(FVector(EntryPelvis.X, EntryPelvis.Y, 0.));
					if (FindStandingSpot(Character, Pelvis - Offset, Spot)
						&& FVector::DistSquared2D(Pelvis, Spot) <= FMath::Square(82.))
					{
						return true;
					}
				}
			}
		}
	}
	return FindStandingSpot(Character, Pelvis, Spot)
		|| (Fallback && FindStandingSpot(Character, *Fallback, Spot));
}

void ScapegoatRagdoll::CaptureGetUpPose(UAnimInstance& Animation, FName SnapshotName, const FTransform& MeshWorld,
	const FVector& WorldOffset)
{
	FPoseSnapshot& Snapshot = Animation.AddPoseSnapshot(SnapshotName);
	Animation.SnapshotPose(Snapshot);
	if (Snapshot.bIsValid && !Snapshot.LocalTransforms.IsEmpty())
	{
		// Only the root changes spaces. All child bones stay relative to their original parents.
		FTransform RootWorld = Snapshot.LocalTransforms[0] * Animation.GetSkelMeshComponent()->GetComponentTransform();
		RootWorld.AddToTranslation(WorldOffset);
		Snapshot.LocalTransforms[0] = RootWorld.GetRelativeTransform(MeshWorld);
	}
}

double ScapegoatRagdoll::GetLowestMeshPoint(USkeletalMeshComponent& Visual, const FVector& Normal)
{
	const FSkeletalMeshRenderData* RenderData = Visual.GetSkeletalMeshRenderData();
	const FSkinWeightVertexBuffer* Weights = Visual.GetSkinWeightBuffer(0);
	if (!Weights || !RenderData || RenderData->LODRenderData.IsEmpty())
	{
		return FVector::DotProduct(Normal, Visual.GetComponentLocation());
	}
	const FSkeletalMeshLODRenderData& LOD = RenderData->LODRenderData[0];
	if (!LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || LOD.GetNumVertices() == 0)
	{
		return FVector::DotProduct(Normal, Visual.GetComponentLocation());
	}
	TArray<FMatrix44f> RefToLocal;
	Visual.CacheRefToLocalMatrices(RefToLocal);
	const FTransform World = Visual.GetComponentTransform();
	double Lowest = TNumericLimits<double>::Max();
	for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
	{
		const FVector Point(Visual.GetSkinnedVertexPosition(&Visual, Index, LOD, *Weights, RefToLocal));
		Lowest = FMath::Min(Lowest, FVector::DotProduct(Normal, World.TransformPosition(Point)));
	}
	return Lowest;
}

float ScapegoatRagdoll::GetGroundingWeight(const UAnimInstance& Animation, const UAnimMontage* Montage, float SnapshotWeight)
{
	if (!Montage || !Animation.Montage_IsActive(Montage))
	{
		return 0.f;
	}
	const float Progress = Animation.Montage_GetPosition(Montage) / Montage->GetPlayLength();
	return (1.f - FMath::SmoothStep(.70f, .96f, Progress)) * (1.f - SnapshotWeight);
}

void ScapegoatRagdoll::GroundGetUpPose(ACharacter& Character, const FTransform& MeshRest, float Weight, double& PreviousOffset,
	double FloorTolerance)
{
	USkeletalMeshComponent& Visual = *Character.GetMesh();
	const FFindFloorResult& Floor = Character.GetCharacterMovement()->CurrentFloor;
	double Lift = 0.;
	if (Weight > 0.f && Floor.IsWalkableFloor())
	{
		const FVector Normal = Floor.HitResult.ImpactNormal;
		const double Gap = (FVector::DotProduct(Normal, Floor.HitResult.ImpactPoint) - GetLowestMeshPoint(Visual, Normal)) / Normal.Z;
		// Compare with the floor from the uncorrected mesh position. Ease the correction in from the snapshot.
		const double Correction = FMath::Clamp(Gap + PreviousOffset + .5, -24., 42.);
		Lift = FMath::Max(Weight * Correction, Correction - FloorTolerance);
	}
	if (!FMath::IsNearlyEqual(Lift, PreviousOffset, .02))
	{
		Visual.SetRelativeLocation(MeshRest.GetLocation() + FVector(0., 0., Lift));
		PreviousOffset = Lift;
	}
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
	if (RoyalRideBlendStartedAt >= 0.)
	{
		const float Age = (Now - RoyalRideBlendStartedAt) / .23;
		FTransform Frame;
		Frame.Blend(RoyalRideMeshFrom, RoyalMeshRest, FMath::SmoothStep(0.f, 1.f, Age));
		GetMesh()->SetRelativeTransform(Frame);
		if (Age >= 1.f)
		{
			RoyalRideBlendStartedAt = -1.;
		}
	}
}

void AScapegoatKing::GroundRecoveryPose()
{
	if (!IsRoyalRagdoll() && !bOnScriptedRide)
	{
		const UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(GetMesh()->GetAnimInstance());
		const float SnapshotWeight = Animation ? Animation->RecoveryPoseWeight : 0.f;
		if (SnapshotWeight <= 0.f)
		{
			RoyalRecoveryProneGap = 0.;
		}
		const double ProneGap = RoyalRecoveryProneGap * SnapshotWeight;
		ScapegoatRagdoll::GroundGetUpPose(*this, RoyalMeshRest, Animation ? Animation->GetGroundingWeight() : 0.f,
			RoyalRecoveryFloorOffset, 1. + ProneGap);
	}
}

void AScapegoatKing::Landed(const FHitResult& Hit)
{
	if (Prototype && !bOnScriptedRide && GetVelocity().Z < -180.f)
	{
		Prototype->PresentGroundImpact(*this, Hit.ImpactPoint);
		if (IsStaggerResistant())
		{
			ResumeAfterImpactAt = GetWorld()->GetTimeSeconds() + .22;
		}
	}
	Super::Landed(Hit);
}

bool AScapegoatKing::FinishRoyalRagdoll(bool bPlayGetUp, bool bAllowFallback)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const FTransform Visible = Visual.GetComponentTransform();
	const FVector Pelvis = Visual.GetSocketLocation(RoyalPelvis);
	FVector Spot = GetActorLocation();
	FRotator Yaw = GetActorRotation();
	const bool bOnFront = Visual.GetSocketQuaternion(RoyalChest).RotateVector(RoyalChestFront).Z < 0.f;
	const EScapegoatKingAction Action = bOnFront ? EScapegoatKingAction::GetUpFront : EScapegoatKingAction::GetUpBack;
	UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(Visual.GetAnimInstance());
	if (bPlayGetUp && !ScapegoatRagdoll::FindGetUpSpot(*this, Animation ? Animation->Actions.FindRef(Action) : nullptr,
		RoyalMeshRest, RoyalPelvis, RoyalHead, bOnFront, bAllowFallback ? &RoyalStandingAnchor : nullptr, Spot, Yaw))
	{
		if (bAllowFallback && !bRoyalRecoveryWaiting)
		{
			UE_LOG(LogKingdomJam, Display, TEXT("SG-22A recovery deferred while the body and takeoff area are obstructed"));
			bRoyalRecoveryWaiting = true;
		}
		return false;
	}
	RoyalRecoveryProneGap = 0.;
	if (bPlayGetUp && Animation)
	{
		if (bRoyalComedyRagdoll)
		{
			// The settled robe can already be below the floor. Remove only that overlap as the snapshot fades.
			const double FloorZ = FMath::Min(Spot.Z, RoyalStandingAnchor.Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.;
			RoyalRecoveryProneGap = FMath::Clamp(FloorZ - ScapegoatRagdoll::GetLowestMeshPoint(Visual), 0., 30.);
		}
		const FTransform MeshWorld = RoyalMeshRest * FTransform(Yaw, Spot);
		Animation->BeginRecovery(Action, bRoyalComedyRagdoll, &MeshWorld);
	}
	Visual.SetSimulatePhysics(false);
	Visual.SetAllBodiesPhysicsBlendWeight(0.f);
	Visual.SetCollisionProfileName(RoyalNoCollisionProfile);
	if (bPlayGetUp)
	{
		SetActorLocationAndRotation(Spot, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
		Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Visual.SetRelativeTransform(RoyalMeshRest);
	}
	else
	{
		// Scripted boarding keeps its existing visual transition if it takes over a ragdoll.
		Visual.SetWorldTransform(Visible, false, nullptr, ETeleportType::TeleportPhysics);
		Visual.AttachToComponent(PresentationRoot, FAttachmentTransformRules::KeepWorldTransform);
		RoyalRideMeshFrom = Visual.GetRelativeTransform();
		RoyalRideBlendStartedAt = GetWorld()->GetTimeSeconds();
	}
	RoyalRecoveryFloorOffset = 0.;
	RoyalSimEndsAt = -1.0;
	RoyalWalkLockedUntil = GetWorld()->GetTimeSeconds() + (bPlayGetUp
		? (bRoyalComedyRagdoll ? UScapegoatKingAnimation::ComedyRecoverySeconds : .84) : 0.);
	bRoyalComedyRagdoll = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (bPlayGetUp && Animation)
	{
		Visual.TickAnimation(0.f, false);
		Visual.RefreshBoneTransforms();
	}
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
