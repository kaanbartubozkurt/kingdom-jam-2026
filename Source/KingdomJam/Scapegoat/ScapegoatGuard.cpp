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
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatGuardAnimation.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatRagdoll.h"

namespace
{
	const FName Pelvis(TEXT("pelvis"));
	const FName Chest(TEXT("chest"));
	const FName Head(TEXT("head"));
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

bool AScapegoatGuard::EnableGuardPresentation()
{
	USkeletalMesh* Asset = LoadObject<USkeletalMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/Guardian/Rig/SK_Guard.SK_Guard"));
	UClass* Blueprint = LoadClass<UScapegoatGuardAnimation>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/Guardian/Animation/ABP_Guard.ABP_Guard_C"));
	UStaticMesh* Spear = LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Characters/GuardSpear/Meshes/SM_GuardSpear.SM_GuardSpear"));
	if (!Asset || !Blueprint || !Spear || !Asset->FindSocket(SpearSocket))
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
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	FTransform ChestBind = FTransform::Identity;
	for (int32 Index = Ref.FindBoneIndex(Chest); Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
	{
		ChestBind *= Ref.GetRefBonePose()[Index];
	}
	ChestFront = ChestBind.InverseTransformVectorNoScale(FVector::RightVector);
	SpearMesh->SetStaticMesh(Spear);
	RestoreSpear();
	UE_LOG(LogKingdomJam, Display, TEXT("SG-23 fitted skeletal guard %s with hand socket"), *GetName());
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

bool AScapegoatGuard::IsPhysicallyDown() const
{
	return IsGuardRagdoll() || GetWorld()->GetTimeSeconds() < PhysicsStandUntil;
}

bool AScapegoatGuard::TryStartGuardRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
	const ScapegoatRagdoll::FKnockdownTuning* Tuning)
{
	USkeletalMeshComponent& Visual = *GetMesh();
	const UPhysicsAsset* Physics = Visual.GetPhysicsAsset();
	if (!HasGuardPresentation() || !Physics || Physics->FindBodyIndex(Pelvis) == INDEX_NONE
		|| IsPhysicallyDown() || RecoveryStartedAt >= 0.0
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
	bRaisedRecoveryMesh = false;
	RagdollOrigin = Visual.GetSocketLocation(Pelvis);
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
	if (!Visual.IsSimulatingPhysics(Pelvis))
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
	const FVector BodyPoint = Visual.GetSocketLocation(Pelvis);
	FVector Spot;
	if (!ScapegoatRagdoll::FindStandingSpot(*this, BodyPoint, Spot))
	{
		if (Now < FallbackAt || !ScapegoatRagdoll::FindStandingSpot(*this, StandingAnchor, Spot))
		{
			if (Now >= FallbackAt && !bWaitingForClearance)
			{
				bWaitingForClearance = true;
				UE_LOG(LogKingdomJam, Display, TEXT("SG-23 %s waiting for standing clearance"), *GetName());
			}
			return false;
		}
	}
	const bool bFaceDown = Visual.GetSocketQuaternion(Chest).RotateVector(ChestFront).Z < 0.f;
	const FVector LieAxis = (Visual.GetSocketLocation(Head) - BodyPoint).GetSafeNormal2D();
	const FVector Facing = bFaceDown ? LieAxis : -LieAxis;
	const FRotator Yaw = Facing.IsNearlyZero() ? GetActorRotation() : Facing.Rotation();
	const FTransform Visible = Visual.GetComponentTransform();
	if (UScapegoatGuardAnimation* Animation = GetGuardAnimation())
	{
		Animation->BeginRecovery(bFaceDown, true, bComedyKnockdown);
	}
	Visual.SetSimulatePhysics(false);
	Visual.SetAllBodiesPhysicsBlendWeight(0.f);
	Visual.SetCollisionProfileName(NoCollision);
	Visual.SetWorldTransform(Visible, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorLocationAndRotation(Spot, Yaw, false, nullptr, ETeleportType::TeleportPhysics);
	Visual.AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	RecoveryStart = Visual.GetRelativeTransform();
	RecoveryStartedAt = Now;
	SimEndsAt = -1.0;
	PhysicsStandUntil = Now + (bComedyKnockdown ? UScapegoatGuardAnimation::ComedyRecoverySeconds : UScapegoatGuardAnimation::RecoverySeconds);
	RegripAt = Now + .27;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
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
	USkeletalMeshComponent& Visual = *GetMesh();
	const FSkeletalMeshRenderData* RenderData = Visual.GetSkeletalMeshRenderData();
	const FSkinWeightVertexBuffer* Weights = Visual.GetSkinWeightBuffer(0);
	if (!Weights || !RenderData || RenderData->LODRenderData.IsEmpty())
	{
		return Visual.GetComponentLocation().Z;
	}
	const FSkeletalMeshLODRenderData& LOD = RenderData->LODRenderData[0];
	if (!LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || LOD.GetNumVertices() == 0)
	{
		return Visual.GetComponentLocation().Z;
	}
	TArray<FMatrix44f> RefToLocal;
	Visual.CacheRefToLocalMatrices(RefToLocal);
	const FTransform World = Visual.GetComponentTransform();
	double Lowest = TNumericLimits<double>::Max();
	for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
	{
		const FVector Point(Visual.GetSkinnedVertexPosition(&Visual, Index, LOD, *Weights, RefToLocal));
		Lowest = FMath::Min(Lowest, World.TransformPosition(Point).Z);
	}
	return Lowest;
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
		// Limit energy added by armour contacts and joint projection while down.
		USkeletalMeshComponent& Visual = *GetMesh();
		const FVector Displacement = Visual.GetBodyInstance(Pelvis)->GetUnrealWorldTransform().GetLocation() - RagdollOrigin;
		const FVector SideAxis = FVector::CrossProduct(FVector::UpVector, RagdollDirection);
		const double Ahead = FVector::DotProduct(Displacement, RagdollDirection);
		const double Across = FVector::DotProduct(Displacement, SideAxis);
		const double Floor = StandingAnchor.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.;
		const double PresentedFloor = GetPresentedFloorZ();
		const double Lift = FMath::Clamp(Floor + .5 - PresentedFloor, 0., 75.);
		if (FallCueAt >= 0. && Now >= FallCueAt && (Lift > 0. || Now >= SimEndsAt
			|| (bComedyKnockdown && PresentedFloor <= Floor + 4.)))
		{
			if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
			{
				Mode->PresentGroundImpact(*this, Visual.GetSocketLocation(Pelvis));
			}
			FallCueAt = -1.;
		}
		// Move the articulated pose together when a contact kicks it outside
		// the knockdown envelope and absorb the velocity into the boundary.
		const FVector Correct = RagdollDirection * (FMath::Clamp(Ahead, -24., 140. * RagdollSpeedScale) - Ahead)
			+ SideAxis * (FMath::Clamp(Across, -40., 40.) - Across)
			+ FVector(0, 0, Lift > 0. ? Lift : FMath::Clamp(Displacement.Z, -61., 43. * RagdollLiftScale) - Displacement.Z);
		ScapegoatRagdoll::ConstrainBodies(Visual, Pelvis, Correct, 385.f * RagdollSpeedScale, 115. * RagdollLiftScale);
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
			Animation->BeginRecovery(false, false, bComedyKnockdown);
		}
		if (bComedyKnockdown)
		{
			PhysicsStandUntil = Now + UScapegoatGuardAnimation::ComedyRecoverySeconds;
		}
		AnimatedGetUpAt = -1.0;
		RegripAt = Now + .27;
	}
	const UScapegoatGuardAnimation* Anim = GetGuardAnimation();
	const bool bGettingUp = Anim && Anim->IsActionPlaying()
		&& (Anim->GetActiveAction() == EScapegoatGuardAction::RecoveryFront
			|| Anim->GetActiveAction() == EScapegoatGuardAction::RecoveryBack);
	if (RecoveryStartedAt >= 0.0)
	{
		const float Age = (Now - RecoveryStartedAt) / UScapegoatGuardAnimation::RecoveryBlendSeconds;
		FTransform Frame;
		Frame.Blend(RecoveryStart, MeshRest, FMath::SmoothStep(0.f, 1.f, Age));
		GetMesh()->SetRelativeTransform(Frame);
		if (Age >= 1.f)
		{
			RecoveryStartedAt = -1.0;
		}
	}
	else if (bRaisedRecoveryMesh)
	{
		GetMesh()->SetRelativeTransform(MeshRest);
	}
	bRaisedRecoveryMesh = false;
	if (bGettingUp && GetCharacterMovement()->CurrentFloor.IsWalkableFloor())
	{
		const double Floor = GetCharacterMovement()->CurrentFloor.HitResult.ImpactPoint.Z;
		const double Lift = FMath::Clamp(Floor + .5 - GetPresentedFloorZ(), 0., 75.);
		if (Lift > 0.)
		{
			GetMesh()->AddWorldOffset(FVector(0, 0, Lift));
			bRaisedRecoveryMesh = true;
		}
	}
	UpdateSpearReturn(Now);
}

void AScapegoatGuard::EndPlay(const EEndPlayReason::Type Reason)
{
	SpearBody->SetSimulatePhysics(false);
	SpearBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Super::EndPlay(Reason);
}
