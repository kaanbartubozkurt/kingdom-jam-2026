#include "ScapegoatGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFestivalVfx.h"
#include "ScapegoatGoatAnimation.h"
#include "ScapegoatKing.h"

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
	constexpr double FollowThroughEnds = .54;
	constexpr double ContactClearance = .35;

	// Refine character contact against the displayed pose after the broad phase.
	struct FCharacterStrikeSurface
	{
		void CachePose(USkeletalMeshComponent& Visual, const FVector& InForward)
		{
			const FSkeletalMeshRenderData* Data = Visual.GetSkeletalMeshRenderData();
			const FSkinWeightVertexBuffer* Weights = Visual.GetSkinWeightBuffer(0);
			if (!Data || Data->LODRenderData.IsEmpty() || !Weights)
			{
				return;
			}
			const FSkeletalMeshLODRenderData& LOD = Data->LODRenderData[0];
			if (!LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() || !LOD.MultiSizeIndexContainer.IsIndexBufferValid())
			{
				return;
			}
			LOD.MultiSizeIndexContainer.GetIndexBuffer(Indices);
			Origin = Visual.GetComponentLocation();
			Forward = InForward;
			Side = FVector::CrossProduct(FVector::UpVector, Forward);
			TArray<FMatrix44f> RefToLocal;
			Visual.CacheRefToLocalMatrices(RefToLocal);
			Vertices.Reserve(LOD.GetNumVertices());
			for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
			{
				const FVector3f Skinned = Visual.GetSkinnedVertexPosition(&Visual, Index, LOD, *Weights, RefToLocal);
				Vertices.Add(ToStrikeSpace(Visual.GetComponentTransform().TransformPosition(FVector(Skinned))));
			}
		}

		bool FitSphere(FVector& Surface, FVector& VisualPoint, const FVector& Probe, double Radius) const
		{
			const double Boundary = ToStrikeSpace(Surface).X;
			const double Start = Boundary - 5.;
			const double End = Boundary + 16.;
			FVector Centre = ToStrikeSpace(Probe);
			Centre.X = Start;
			const FBox Slice(FVector(Start - Radius, Centre.Y - Radius, Centre.Z - Radius),
				FVector(End + Radius, Centre.Y + Radius, Centre.Z + Radius));
			TArray<int32, TInlineAllocator<96>> Nearby;
			for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
			{
				FBox Triangle(ForceInit);
				Triangle += Vertices[Indices[Index]];
				Triangle += Vertices[Indices[Index + 1]];
				Triangle += Vertices[Indices[Index + 2]];
				if (Slice.Intersect(Triangle))
				{
					Nearby.Add(Index);
				}
			}
			for (int32 Step = 0; Step < 10 && !Nearby.IsEmpty() && Centre.X <= End; ++Step)
			{
				FVector Best = FVector::ZeroVector;
				double Closest = TNumericLimits<double>::Max();
				for (const int32 Index : Nearby)
				{
					const FVector Candidate = FMath::ClosestPointOnTriangleToPoint(Centre, Vertices[Indices[Index]],
						Vertices[Indices[Index + 1]], Vertices[Indices[Index + 2]]);
					const double Distance = FVector::DistSquared(Centre, Candidate);
					if (Distance < Closest)
					{
						Closest = Distance;
						Best = Candidate;
					}
				}
				const double Gap = FMath::Sqrt(Closest) - Radius;
				if (Gap <= .06)
				{
					Surface = FromStrikeSpace(Centre);
					VisualPoint = FromStrikeSpace(Best);
					return true;
				}
				// The distance to the closest triangle bounds a safe forward step.
				Centre.X += Gap;
			}
			return false;
		}

		double LimitFollowThrough(USkeletalMeshComponent& Goat, double Step) const
		{
			const FSkeletalMeshRenderData* Data = Goat.GetSkeletalMeshRenderData();
			const FSkinWeightVertexBuffer* Weights = Goat.GetSkinWeightBuffer(0);
			if (Indices.IsEmpty() || !Data || Data->LODRenderData.IsEmpty() || !Weights)
			{
				return Step;
			}
			const FSkeletalMeshLODRenderData& LOD = Data->LODRenderData[0];
			if (!LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData())
			{
				return Step;
			}

			// Bin the struck mesh's silhouette along the lunge. Use paired
			// surfaces so limbs and clothing do not form a filled capsule.
			const auto Column = [](const FVector& P)
			{
				return FIntPoint(FMath::FloorToInt(P.Y / 10.), FMath::FloorToInt(P.Z / 10.));
			};
			TMap<FIntPoint, TArray<int32, TInlineAllocator<16>>> Triangles;
			for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
			{
				FBox Box(ForceInit);
				Box += Vertices[Indices[Index]];
				Box += Vertices[Indices[Index + 1]];
				Box += Vertices[Indices[Index + 2]];
				const FIntPoint First = Column(Box.Min);
				const FIntPoint Last = Column(Box.Max);
				for (int32 Y = First.X; Y <= Last.X; ++Y)
				{
					for (int32 Z = First.Y; Z <= Last.Y; ++Z)
					{
						Triangles.FindOrAdd(FIntPoint(Y, Z)).Add(Index);
					}
				}
			}

			TArray<FMatrix44f> RefToLocal;
			Goat.CacheRefToLocalMatrices(RefToLocal);
			double Limit = Step;
			for (uint32 Vertex = 0; Vertex < LOD.GetNumVertices(); ++Vertex)
			{
				const FVector Local(Goat.GetSkinnedVertexPosition(&Goat, Vertex, LOD, *Weights, RefToLocal));
				const FVector Point = ToStrikeSpace(Goat.GetComponentTransform().TransformPosition(Local));
				const TArray<int32, TInlineAllocator<16>>* Faces = Triangles.Find(Column(Point));
				if (!Faces)
				{
					continue;
				}
				TArray<double, TInlineAllocator<12>> Crossings;
				for (const int32 Face : *Faces)
				{
					const FVector& A = Vertices[Indices[Face]];
					const FVector AB = Vertices[Indices[Face + 1]] - A;
					const FVector AC = Vertices[Indices[Face + 2]] - A;
					const double Area = AB.Y * AC.Z - AB.Z * AC.Y;
					if (FMath::Abs(Area) < .001)
					{
						continue;
					}
					const FVector AP = Point - A;
					const double U = (AP.Y * AC.Z - AP.Z * AC.Y) / Area;
					const double V = (AB.Y * AP.Z - AB.Z * AP.Y) / Area;
					if (U >= 0. && V >= 0. && U + V <= 1.)
					{
						Crossings.Add(A.X + AB.X * U + AC.X * V);
					}
				}
				Crossings.Sort();
				double Entry = -TNumericLimits<double>::Max();
				double Previous = Entry;
				bool bInside = false;
				for (const double Crossing : Crossings)
				{
					if (Crossing - Previous < .08)
					{
						continue;
					}
					if (!bInside)
					{
						Entry = Crossing;
					}
					else if (Point.X < Crossing && Point.X - Entry < 18. && Entry <= Point.X + Step)
					{
						Limit = FMath::Min(Limit, Entry - Point.X - ContactClearance);
					}
					bInside = !bInside;
					Previous = Crossing;
				}
			}
			return Limit;
		}

		FVector ToStrikeSpace(const FVector& Point) const
		{
			const FVector Delta = Point - Origin;
			return FVector(FVector::DotProduct(Delta, Forward), FVector::DotProduct(Delta, Side), Delta.Z);
		}

		FVector FromStrikeSpace(const FVector& Point) const
		{
			return Origin + Point.X * Forward + Point.Y * Side + FVector(0, 0, Point.Z);
		}

		TArray<FVector> Vertices;
		TArray<uint32> Indices;
		FVector Origin = FVector::ZeroVector;
		FVector Forward = FVector::ForwardVector;
		FVector Side = FVector::RightVector;
	};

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

bool AScapegoatGameMode::TryHandleAirSlamInput()
{
	if (!bAirSlamEnabled)
	{
		return false;
	}
	UCharacterMovementComponent& Movement = *Goat->GetCharacterMovement();
	if (!Movement.IsFalling())
	{
		return false;
	}
	if (!bUsedSlamThisFall && Movement.Velocity.Z < -30.0)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		bUsedSlamThisFall = true;
		AirSlamEndsAt = Now + .45;
		NextHeadbuttAt = Now + HeadbuttCooldown;
		// The movement component still sweeps the capsule and owns landing.
		Movement.Velocity.X *= .62;
		Movement.Velocity.Y *= .62;
		Movement.Velocity.Z = FMath::Clamp(Movement.Velocity.Z, -1220.0, -980.0);
		UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::SlamDive);
		const FVector AboveBack = Goat->GetActorLocation() - Goat->GetActorForwardVector() * 14. + FVector(0, 0, 26.);
		const FVector Flank = Goat->GetActorRightVector() * 38.;
		PlayFestivalVfx(EScapegoatVfx::SlamDescent, AboveBack - Flank, .84f);
		PlayFestivalVfx(EScapegoatVfx::SlamDescent, AboveBack + Flank, 1.f);
		UE_LOG(LogKingdomJam, Display, TEXT("SG35 air slam start at %.2fs: velocity %s"),
			RoundDuration - GetTimeRemaining(), *Movement.Velocity.ToCompactString());
	}
	return true;
}

void AScapegoatGameMode::NotifyGoatSlamContact(const AKingdomJamCharacter& Character, const FHitResult& Hit, bool bLanded)
{
	if (!bAirSlamEnabled || &Character != Goat)
	{
		return;
	}
	if (bLanded)
	{
		bUsedSlamThisFall = false;
	}
	if (AirSlamEndsAt < 0.0)
	{
		return;
	}
	if (GetRoundState() == EScapegoatRound::Playing && GetWorld()->GetTimeSeconds() <= AirSlamEndsAt
		&& Hit.IsValidBlockingHit() && Hit.ImpactNormal.Z >= .45)
	{
		AirSlamEndsAt = -1.0;
		UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::SlamImpact);
		OnAirSlamImpact(Hit);
	}
	else if (bLanded)
	{
		AirSlamEndsAt = -1.0;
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
	if (Age > GuardEnds || RoundState != EScapegoatRound::Playing || Goat->IsGoatcatcherStunned())
	{
		Movement.bOrientRotationToMovement = GoatHeadbutt.bOrientToMovement;
		if (!GoatHeadbutt.StruckCharacter.IsValid() || Age > FollowThroughEnds
			|| RoundState != EScapegoatRound::Playing || Goat->IsGoatcatcherStunned())
		{
			GoatHeadbutt.StartedAt = -1.0;
			return;
		}
	}
	const FVector Forward = GoatHeadbutt.Aim.Vector();
	const FVector From = Goat->GetActorLocation();
	USkeletalMeshComponent& Mesh = *Goat->GetMesh();
	const float Travel = !GoatHeadbutt.bCommitted && UsesSpatialDemonstrations() && Movement.IsMovingOnGround()
		? FMath::Min(HeadbuttLungeDistance, 90.f) * FMath::SmoothStep(.027, LungeEnds, Age) : GoatHeadbutt.PlannedTravel;
	const double Step = Travel - GoatHeadbutt.PlannedTravel;
	FVector Positions[FGoatHeadbutt::ProbeCount];
	static_assert(UE_ARRAY_COUNT(ContactProbes) == FGoatHeadbutt::ProbeCount);
	FHitResult Nearest;
	FCharacterStrikeSurface RoyalSurface;
	bool bSampledRoyalPose = false;
	FVector ContactPlaneCentre = FVector::ZeroVector;
	double Allowed = Step;
	int32 ContactIndex = INDEX_NONE;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(ContactProbes); ++Index)
	{
		const FContactProbe& Probe = ContactProbes[Index];
		Positions[Index] = Mesh.GetSocketLocation(Probe.Bone);
		if (Age > GuardEnds)
		{
			continue;
		}
		const FVector End = Positions[Index] + Forward * Step;
		FHitResult Hit;
		if (!TraceContact(*GetWorld(), *Goat, GoatHeadbutt.Previous[Index], End, Forward, Probe.Radius, Hit))
		{
			continue;
		}
		const FVector Normal = Hit.ImpactNormal.GetSafeNormal2D();
		const double Incidence = -FVector::DotProduct(Normal, Forward);
		FVector Surface = Hit.bStartPenetrating
			? Hit.Location + Normal * Hit.PenetrationDepth : Hit.Location;
		if (!GoatHeadbutt.bCommitted && Hit.GetActor() == King.Get() && King->HasRoyalPresentation() && !King->IsRoyalRagdoll()
			&& FMath::Abs(FVector::DotProduct(Forward, King->GetActorForwardVector())) > .60 && Incidence > .88)
		{
			if (!bSampledRoyalPose)
			{
				const FVector Target = King->GetActorLocation();
				FCollisionQueryParams CoverQuery(SCENE_QUERY_STAT(ScapegoatRoyalContactCover), false, King);
				CoverQuery.AddIgnoredActor(Goat);
				// Keep the full clearance envelope when cover immediately checks the king.
				if (!GetWorld()->LineTraceTestByChannel(Target, Target + Forward * 78., ECC_Pawn, CoverQuery))
				{
					RoyalSurface.CachePose(*King->GetMesh(), Forward);
				}
				bSampledRoyalPose = true;
			}
			if (!RoyalSurface.Indices.IsEmpty() && !RoyalSurface.FitSphere(Surface, Hit.ImpactPoint, Positions[Index], Probe.Radius))
			{
				// A probe that only met the standing capsule must not preempt a later horn contact.
				continue;
			}
		}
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
			ContactPlaneCentre = Surface;
			ContactIndex = Index;
		}
	}
	const ACharacter* ClearanceTarget = GoatHeadbutt.StruckCharacter.Get();
	if (!GoatHeadbutt.bCommitted)
	{
		// Moving arms, armour and the king's robe can reach past the standing
		// capsule before an individual horn probe sees them.
		double Closest = FMath::Square(155.);
		for (const ACharacter* Actor : { static_cast<const ACharacter*>(King.Get()), GetGuard(), GetSecondGuard() })
		{
			if (IsValid(Actor) && FVector::DotProduct(Actor->GetActorLocation() - From, Forward) > 0.)
			{
				const double Distance = FVector::DistSquared2D(From, Actor->GetActorLocation());
				if (Distance < Closest)
				{
					ClearanceTarget = Actor;
					Closest = Distance;
				}
			}
		}
	}
	double MeshCorrection = 0.;
	if (ClearanceTarget && FVector::DistSquared2D(From, ClearanceTarget->GetActorLocation()) < FMath::Square(165.))
	{
		FCharacterStrikeSurface Surface;
		Surface.CachePose(*ClearanceTarget->GetMesh(), Forward);
		const double MeshLimit = Surface.LimitFollowThrough(Mesh, Step);
		if (MeshLimit < Allowed)
		{
			MeshCorrection = Allowed - MeshLimit;
			Allowed = MeshLimit;
			const double ForwardSpeed = FVector::DotProduct(Movement.Velocity, Forward);
			Movement.Velocity -= Forward * FMath::Max(0., ForwardSpeed);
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
	const double Gap = FVector::DotProduct(GoatHeadbutt.Previous[ContactIndex] - ContactPlaneCentre, Normal);
	const double PoseAllowance = Nearest.GetActor() == ClearanceTarget
		? MeshCorrection * -FVector::DotProduct(Normal, Forward) : 0.;
	if (Gap - PoseAllowance > 4.0)
	{
		return;
	}
	GoatHeadbutt.bCommitted = true;
	UE_LOG(LogKingdomJam, Display, TEXT("SG21A contact %s with %s at %.0f ms, clearance %.2f cm"),
		*GetNameSafe(Nearest.GetActor()), *ContactProbes[ContactIndex].Bone.ToString(), Age * 1000, Gap);
	if (IsStrikeTarget(Nearest))
	{
		GoatHeadbutt.StruckCharacter = Cast<ACharacter>(Nearest.GetActor());
#if WITH_DEV_AUTOMATION_TESTS
		const FContactProbe& Probe = ContactProbes[ContactIndex];
		OnGoatContactSample.Broadcast(Nearest, Probe.Bone, GoatHeadbutt.Previous[ContactIndex], Probe.Radius, Age);
#endif
		ResolveHeadbutt({ Nearest }, Goat->GetActorLocation(), Forward, GoatHeadbutt.Approach, true);
	}
	else
	{
		PresentBurst(EScapegoatBurst::Light, Nearest.ImpactPoint + Nearest.ImpactNormal * 4., Forward);
		RoundAudio->PlayEffect(EScapegoatCue::Headbutt, .78f, .9f);
		ShowFeedback(TEXT("CLONK!"), FLinearColor(0.9f, .67f, .32f));
	}
}
