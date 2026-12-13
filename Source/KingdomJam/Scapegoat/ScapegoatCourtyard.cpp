#include "ScapegoatCourtyard.h"
#include "ScapegoatGuard.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "Misc/App.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"
#include "ScapegoatPropArt.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float GuardPostDistance = 174.f;
	constexpr float GuardChestOffset = 38.f;
	const FName CourtyardTintParameter(TEXT("Color"));
	const FLinearColor SignalGold(1.f, 0.67f, 0.06f);
	const FLinearColor SignalFire(1.f, 0.12f, 0.015f);
	const FLinearColor Cleared(0.35f, 0.87f, 0.78f);

	void WalkTo(ACharacter& Guard, const FVector& Position)
	{
		const FVector Delta = Position - Guard.GetActorLocation();
		if (Delta.SizeSquared2D() > FMath::Square(23.f))
		{
			Guard.AddMovementInput(Delta.GetSafeNormal2D());
		}
	}

}

const FName AScapegoatCourtyard::LooseTabletopTag(TEXT("ScapegoatLooseTabletop"));

void AScapegoatCourtyard::EnablePropContacts(ACharacter& Character)
{
	Character.GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	// Moving bodies produce the reaction. Character movement does not continuously kick them.
	Character.GetCharacterMovement()->bEnablePhysicsInteraction = false;
}

AScapegoatCourtyard::AScapegoatCourtyard()
{
	RoundDuration = 75.f;
	PropImpulseStrength = 750.f;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	ConeMesh = Cone.Object;
}

FName AScapegoatCourtyard::GetArenaMap() const
{
	return TEXT("/Game/Scapegoat/Lvl_ScapegoatCourtyard");
}

FVector AScapegoatCourtyard::FindAnchor(FName Tag) const
{
	for (TActorIterator<AActor> Actor(GetWorld()); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(Tag))
		{
			return Actor->GetActorLocation();
		}
	}
	UE_LOG(LogKingdomJam, Error, TEXT("SG06 missing arena anchor %s"), *Tag.ToString());
	return FVector::ZeroVector;
}

FVector AScapegoatCourtyard::AtFloor(const FVector& Point, float HalfHeight) const
{
	FHitResult Hit;
	const FCollisionObjectQueryParams Floor(ECC_WorldStatic);
	const FVector High = Point + FVector(0.f, 0.f, 170.f);
	const FVector Low = Point - FVector(0.f, 0.f, 170.f);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, High, Low, Floor)
		&& Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("CourtyardFloor")))
	{
		return FVector(Point.X, Point.Y, Hit.ImpactPoint.Z + HalfHeight);
	}
	UE_LOG(LogKingdomJam, Error, TEXT("SG06 no courtyard floor at %s"), *Point.ToCompactString());
	return Point + FVector(0.f, 0.f, HalfHeight);
}

FTransform AScapegoatCourtyard::GetGoatStart() const
{
	const float HalfHeight = Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return FTransform(FRotator(0.f, 90.f, 0.f), AtFloor(FindAnchor(TEXT("GoatStart")), HalfHeight + 2.f));
}

const AActor* AScapegoatCourtyard::GetFirstPracticeCrate() const
{
	return FirstPracticeCrate.Get();
}

void AScapegoatCourtyard::SpawnArena()
{
	const FVector GuardStation = AtFloor(FindAnchor(TEXT("GuardStation")), 0.f);
	const FVector FireStation = AtFloor(FindAnchor(TEXT("FireStation")), 0.f);
	const FVector PadOffset(0.f, 0.f, 3.f);
	Hazards.Add(SpawnShape(CylinderMesh, GuardStation + PadOffset, FVector(3.2f, 3.2f, 0.06f), FLinearColor(0.10f, 0.33f, 0.57f)));
	// Keep the guard destination active without drawing its pad.
	if (Hazards[0])
	{
		Hazards[0]->GetStaticMeshComponent()->SetHiddenInGame(true);
	}
	Hazards.Add(SpawnShape(CylinderMesh, FireStation + PadOffset,
		FVector(FireRadius / 50.f, FireRadius / 50.f, 0.06f), FLinearColor(0.43f, 0.12f, 0.02f)));
	if (FApp::CanEverRender() && Hazards[1] && ConeMesh && ShapeMaterial)
	{
		BrazierVisuals.Attach(*Hazards[1], *CubeMesh, *CylinderMesh, *ConeMesh, *ShapeMaterial, FireRadius);
	}
	if (GetArenaMap() == FName(TEXT("/Game/Scapegoat/Maps/L_Courtyard")))
	{
		ScapegoatCourtyardVisuals::BalanceLighting(*GetWorld());
		ScapegoatCourtyardVisuals::PopulateGrandstands(*GetWorld());
	}

	const FVector GoatStart = Goat->GetActorLocation();
	double NearestCrateDistanceSquared = TNumericLimits<double>::Max();
	const auto PlaceProp = [&](const AActor& Anchor, const FVector& Scale, bool bTable)
	{
		const float HalfHeight = CubeMesh->GetBounds().BoxExtent.Z * Scale.Z;
		FLinearColor Color = bTable ? FLinearColor(0.62f, 0.32f, 0.12f) : FLinearColor(0.05f, 0.68f, 0.74f);
		if (Anchor.ActorHasTag(TEXT("ScapegoatDominoLead")))
		{
			Color = FLinearColor(0.12f, 0.86f, 0.53f);
		}
		else if (Anchor.ActorHasTag(TEXT("ScapegoatRamLead")))
		{
			Color = FLinearColor(0.87f, 0.43f, 0.11f);
		}
		if (AStaticMeshActor* Prop = SpawnShape(CubeMesh, AtFloor(Anchor.GetActorLocation(), HalfHeight + 3.f), Scale, Color, true))
		{
			Prop->Tags.Append(Anchor.Tags);
			Prop->Tags.Add(bTable ? TEXT("ScapegoatTable") : TEXT("ScapegoatProp"));
			UStaticMeshComponent* Body = Prop->GetStaticMeshComponent();
			Body->SetMassOverrideInKg(NAME_None, bTable ? 32.f : 14.f, true);
			Body->SetLinearDamping(bTable ? 0.28f : 0.1f);
			Body->SetAngularDamping(0.45f);
			RegisterImpactProp(*Prop);
			ScapegoatPropArt::Attach(*Prop, bTable ? EScapegoatPropArt::Table : EScapegoatPropArt::Crate);
			const double DistanceSquared = FVector::DistSquared2D(GoatStart, Prop->GetActorLocation());
			if (!bTable && DistanceSquared < NearestCrateDistanceSquared)
			{
				NearestCrateDistanceSquared = DistanceSquared;
				FirstPracticeCrate = Prop;
			}
		}
	};
	TArray<AActor*> CrateAnchors;
	TArray<AActor*> TableAnchors;
	int32 RingFenceRuns = 0;
	for (TActorIterator<AActor> Actor(GetWorld()); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(TEXT("CourtyardBoundary")))
		{
			// The authored boundary contract covers tall castle walls and low fence backing.
			const FBox Bounds = Actor->GetComponentsBoundingBox(true);
			const FVector Size = Bounds.GetSize();
			if (Bounds.IsValid && Size.Z > 0. && Size.Z <= 160. && FMath::Max(Size.X, Size.Y) >= 300.)
			{
				GuardRingBounds += FVector2D(Bounds.Min);
				GuardRingBounds += FVector2D(Bounds.Max);
				++RingFenceRuns;
			}
		}
		if ((!bIntentionalPropLayout && Actor->ActorHasTag(TEXT("SG30BCrate")))
			|| (bIntentionalPropLayout && Actor->ActorHasTag(TEXT("SG30BReplacedCrate"))))
		{
			continue;
		}
		if (Actor->ActorHasTag(TEXT("PracticeCrate")))
		{
			CrateAnchors.Add(*Actor);
		}
		else if (Actor->ActorHasTag(TEXT("PracticeTable")))
		{
			TableAnchors.Add(*Actor);
		}
	}
	if (RingFenceRuns < 4)
	{
		GuardRingBounds.Init();
	}
	for (const AActor* Anchor : CrateAnchors)
	{
		PlaceProp(*Anchor, FVector(0.64f), false);
	}
	for (const AActor* Anchor : TableAnchors)
	{
		PlaceProp(*Anchor, FVector(1.48f, 0.72f, 0.67f), true);
	}

	const float GuardHeight = GetDefault<ACharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.f;
	GuardPost = AtFloor(GuardStation - FVector(GuardPostDistance, 0.f, 0.f), GuardHeight);
	PatrolStart = AtFloor(FindAnchor(TEXT("PatrolStart")), GuardHeight);
	PatrolTurn = AtFloor(FindAnchor(TEXT("PatrolTurn")), GuardHeight);
	UStaticMeshComponent* Armor = nullptr;
	Guard = SpawnGuard(GuardPost, Armor);
	GuardArmor = Armor;
	const float KingHeight = KingClass.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector KingStart = AtFloor(FindAnchor(TEXT("KingStart")), KingHeight + 2.f);
	King = GetWorld()->SpawnActor<AScapegoatKing>(KingClass, KingStart, FRotator(0.f, -90.f, 0.f));
	if (Guard)
	{
		EnablePropContacts(*Guard);
	}
	if (King)
	{
		EnablePropContacts(*King);
	}

	UE_LOG(LogKingdomJam, Display, TEXT("SG06 courtyard starts: goat %s, king %s, guard pad %s, fire pad %s, %d crates and %d tables"),
		*Goat->GetActorLocation().ToCompactString(), *KingStart.ToCompactString(),
		*GuardStation.ToCompactString(), *FireStation.ToCompactString(), CrateAnchors.Num(), TableAnchors.Num());
}

void AScapegoatCourtyard::RegisterImpactProp(AStaticMeshActor& Prop, bool bConfigurePrototypeBody)
{
	UStaticMeshComponent* Body = Prop.GetStaticMeshComponent();
	if (bConfigurePrototypeBody)
	{
		Body->SetNotifyRigidBodyCollision(true);
		Body->SetUseCCD(true);
	}
	if (IsValid(Goat) && Prop.ActorHasTag(LooseTabletopTag))
	{
		// Exclude tabletop pieces from goat sweeps and floor tests. Chaos contacts and
		// the action queries still see the same bodies with their existing collision profiles.
		Goat->GetCapsuleComponent()->IgnoreActorWhenMoving(&Prop, true);
	}
	Body->OnComponentHit.AddDynamic(this, &AScapegoatCourtyard::HandlePropHit);
	PropMotion.AddDefaulted_GetRef().Body = Body;
}

void AScapegoatCourtyard::ResetImpactProp(const UPrimitiveComponent& Body)
{
	if (FPropMotion* Motion = FindPropMotion(&Body))
	{
		const auto RegisteredBody = Motion->Body;
		*Motion = FPropMotion{};
		Motion->Body = RegisteredBody;
	}
}

AScapegoatCourtyard::FPropMotion* AScapegoatCourtyard::FindPropMotion(const UPrimitiveComponent* Body)
{
	return PropMotion.FindByPredicate([Body](const FPropMotion& Motion)
	{
		return Motion.Body.Get() == Body;
	});
}

void AScapegoatCourtyard::ApplyPropHeadbuttImpulse(UPrimitiveComponent& Body, const FVector& Impulse, FName Bone)
{
	Super::ApplyPropHeadbuttImpulse(Body, Impulse, Bone);
	if (bComedyPhysics && bPropChainReactions)
	{
		if (FPropMotion* Motion = FindPropMotion(&Body))
		{
			// AddImpulse queues a velocity change that Chaos has yet to apply.
			Motion->HeadbuttIncomingVelocity = Body.GetPhysicsLinearVelocity() + Impulse;
			Motion->HeadbuttFrame = GFrameCounter;
		}
	}
}

void AScapegoatCourtyard::Tick(float DeltaSeconds)
{
	if (GetRoundState() == EScapegoatRound::Playing)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (bSabotageGesturePending)
		{
			if (Now >= SabotageReactionUntil || DrivesKingForSequence())
			{
				bSabotageGesturePending = false;
			}
			else if (IsValid(King) && King->HasRoyalPresentation() && !IsCharacterBraced(*King)
				&& King->GetCharacterMovement()->IsMovingOnGround() && King->GetVelocity().SizeSquared2D() <= FMath::Square(90.f)
				&& King->GetDemonstrationState() != EScapegoatKingState::Telegraph
				&& King->GetDemonstrationState() != EScapegoatKingState::Demonstrate
				&& King->PresentRoyalAction(EScapegoatKingAction::Angry))
			{
				bSabotageGesturePending = false;
				UE_LOG(LogKingdomJam, Display, TEXT("SG49B King angry gesture played in act %d at %.2fs"),
					LastAcknowledgedSabotageAct, GetElapsed());
			}
		}
		if (bFrustrationVoicePending && (Now >= FrustrationEndsAt
			|| (Now >= FrustrationEndsAt - 1.62 && RoundAudio->TryPlayKingFrustration())))
		{
			bFrustrationVoicePending = false;
		}
		for (FPropMotion& Motion : PropMotion)
		{
			if (UStaticMeshComponent* Body = Motion.Body.Get())
			{
				// Chaos may report the prop relay after the character contact from the same step.
				for (const TWeakObjectPtr<ACharacter>& Contact : Motion.PendingContacts)
				{
					if (ACharacter* Target = Contact.Get(); IsValid(Target))
					{
						ReactToPropContact(Motion, *Target);
					}
				}
				Motion.PendingContacts.Reset();
				Motion.RelayedVelocity = FVector::ZeroVector;
				// Sample before the physics step so a contact can use the velocity before the solver slowed the body.
				Motion.IncomingVelocity = Body->GetPhysicsLinearVelocity();
				if (Motion.IncomingVelocity.SizeSquared2D() < FMath::Square(110.f))
				{
					Motion.RestSeconds += DeltaSeconds;
					if (Motion.RestSeconds >= 0.23f)
					{
						Motion.StruckActors.Reset();
					}
				}
				else
				{
					Motion.RestSeconds = 0.f;
				}
			}
		}
	}
	Super::Tick(DeltaSeconds);
	BrazierVisuals.Update(GetRoundState() == EScapegoatRound::Playing && CanWarnForFire(),
		bFireDoused, IsFireWindingUp(), GetWorld()->GetTimeSeconds());
	if (GetRoundState() == EScapegoatRound::Playing)
	{
		UpdateGuardFlights();
		if (IsValid(Guard))
		{
			UpdateGuardReturn(*Guard, GuardPost);
		}
		if (IsValid(PatrolGuard))
		{
			UpdateGuardReturn(*PatrolGuard, PatrolStart);
		}
	}
}

void AScapegoatCourtyard::HandlePropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	if (GetRoundState() != EScapegoatRound::Playing || !IsValid(OtherActor)
		|| !HitComponent->IsSimulatingPhysics() || !HitComponent->GetOwner()->GetActorEnableCollision())
	{
		return;
	}
	FPropMotion* Motion = FindPropMotion(HitComponent);
	if (!Motion)
	{
		return;
	}
	if (ACharacter* Target = Cast<ACharacter>(OtherActor))
	{
		if (OtherComponent == Target->GetCapsuleComponent())
		{
			if (bPropChainReactions)
			{
				Motion->PendingContacts.Add(Target);
			}
			else
			{
				ReactToPropContact(*Motion, *Target);
			}
		}
		return;
	}

	if (!bPropChainReactions || !OtherComponent || !OtherComponent->IsSimulatingPhysics())
	{
		return;
	}
	const FPropMotion* Source = FindPropMotion(OtherComponent);
	if (!Source || Source == Motion)
	{
		return;
	}
	const FVector Direction = (HitComponent->GetComponentLocation() - OtherComponent->GetComponentLocation()).GetSafeNormal2D();
	float SourceSpeed = FVector::DotProduct(Source->IncomingVelocity, Direction);
	// A contact from the launch step can be dispatched on the next game frame.
	if (GFrameCounter - Source->HeadbuttFrame <= 1)
	{
		const float HeadbuttSpeed = FVector::DotProduct(Source->HeadbuttIncomingVelocity, Direction);
		SourceSpeed = FMath::Max(SourceSpeed, HeadbuttSpeed);
	}
	// Estimate what the solver already passed to this body. This never adds another physics impulse.
	const float Evidence = FMath::Max(FVector::DotProduct(HitComponent->GetPhysicsLinearVelocity(), Direction),
		NormalImpulse.Size2D() / FMath::Max(1.f, HitComponent->GetMass()));
	const float RelayedSpeed = FMath::Min(SourceSpeed * 0.9f, Evidence);
	if (RelayedSpeed >= MinimumPropImpactSpeed)
	{
		if (RelayedSpeed > Motion->RelayedVelocity.Size2D())
		{
			Motion->RelayedVelocity = Direction * RelayedSpeed;
		}
		const double Now = GetWorld()->GetTimeSeconds();
		if (bShowPropRelay && Now >= NextRelayFeedbackAt && (Motion->LastRelayAt < 0.0 || Now - Motion->LastRelayAt > 0.55))
		{
			NextRelayFeedbackAt = Now + 0.42;
			ShowFeedback(TEXT("PROP CHAIN!"), Cleared);
			if (bComedyPhysics)
			{
				PresentBurst(EScapegoatBurst::Chain, Hit.ImpactPoint, Direction);
			}
			if (RoundAudio->IsFestivalAudioEnabled()
				&& (IsWoodenAudioProp(*HitComponent->GetOwner()) || IsWoodenAudioProp(*OtherActor)))
			{
				RoundAudio->PlayPhysicalEffect(EScapegoatCue::WoodCollapse, Hit.ImpactPoint, .69f);
			}
			else
			{
				RoundAudio->PlayEffect(EScapegoatCue::PropCrash, 0.52f, 1.12f);
			}
			UE_LOG(LogKingdomJam, Display, TEXT("SG19 prop relay: %s to %s at %.0f cm/s"),
				*OtherActor->GetName(), *HitComponent->GetOwner()->GetName(), RelayedSpeed);
		}
		Motion->LastRelayAt = Now;
	}
}

void AScapegoatCourtyard::ReactToPropContact(FPropMotion& Motion, ACharacter& Target)
{
	const UStaticMeshComponent* Body = Motion.Body.Get();
	if (!Body || !Body->IsSimulatingPhysics() || !Body->GetOwner()->GetActorEnableCollision()
		|| !Target.GetActorEnableCollision()
		|| (&Target == Goat && Body->GetOwner()->ActorHasTag(LooseTabletopTag)))
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const TWeakObjectPtr<ACharacter> TargetKey(&Target);
	if (Motion.StruckActors.Contains(TargetKey) || Now < NextPropReactionAt.FindRef(TargetKey))
	{
		return;
	}

	const FVector Toward = (Target.GetActorLocation() - Body->GetComponentLocation()).GetSafeNormal2D();
	const float ApproachSpeed = FMath::Max(FVector::DotProduct(Motion.IncomingVelocity, Toward),
		FVector::DotProduct(Motion.RelayedVelocity, Toward));
	const bool bChain = Motion.LastRelayAt >= 0.0 && Now - Motion.LastRelayAt <= 0.55;
	// A corroborated relay can shed some speed before reaching the character.
	const float ImpactThreshold = bChain ? MinimumRelayedImpactSpeed : MinimumPropImpactSpeed;
	if (ApproachSpeed < ImpactThreshold)
	{
		return;
	}
	// One reaction per body and recipient until the body settles, plus a short shared receiver cooldown.
	Motion.StruckActors.Add(TargetKey);
	InterruptGoatcatcher(Target, TEXT("prop"));
	NextPropReactionAt.FindOrAdd(TargetKey) = Now + 0.48;
	const bool bComedyChain = bComedyPhysics && &Target != Goat && (bChain || Motion.StruckActors.Num() > 1)
		&& !IsCharacterBraced(Target) && Target.GetCharacterMovement()->IsMovingOnGround();
	PresentBurst(bComedyChain ? EScapegoatBurst::Chain : ApproachSpeed >= 575.f ? EScapegoatBurst::Heavy : EScapegoatBurst::Light,
		Body->GetComponentLocation() + Toward * 22., Toward, Target.ActorHasTag(TEXT("ScapegoatGuard")));
	const auto PlayPropContact = [&]()
	{
		if (RoundAudio->IsFestivalAudioEnabled() && ApproachSpeed >= 575.f && IsWoodenAudioProp(*Body->GetOwner()))
		{
			RoundAudio->PlayPhysicalEffect(EScapegoatCue::WoodCollapse, Body->GetComponentLocation(), .70f);
		}
		else
		{
			RoundAudio->PlayEffect(EScapegoatCue::PropCrash, 0.75f);
		}
	};
	if (&Target != Goat && ResolvePropCharacterHit(Target, Toward, ApproachSpeed, Body->GetOwner()))
	{
		if (bComedyChain)
		{
			ShowFeedback(TEXT("PROP CHAIN!"), Cleared);
		}
		PlayPropContact();
		return;
	}
	const float Speed = FMath::Min(ApproachSpeed * 0.77f, MaxPropShoveSpeed);
	const FVector Shove = Toward * Speed + FVector(0.f, 0.f, 126.f);
	if (&Target == King)
	{
		if (King->ApplyPhysicalImpact(Shove))
		{
			RoundAudio->PlayPhysicalEffect(EScapegoatCue::KingGrunt, Target.GetActorLocation(), .60f);
		}
		ShowFeedback(bChain ? TEXT("CHAIN REACTION!  KING HIT") : TEXT("PROP HIT THE KING"), Cleared);
	}
	else if (&Target == Goat)
	{
		const float Lift = Goat->GetCharacterMovement()->IsMovingOnGround() ? 70.f : 0.f;
		Goat->GetCharacterMovement()->AddImpulse(Toward * FMath::Min(Speed, 180.f) + FVector(0.f, 0.f, Lift), true);
		ShowFeedback(TEXT("BUMPED BY A PROP"), Cleared);
	}
	else
	{
		const bool bInterrupted = StopGuardWarning(Target, EScapegoatFestivalSave::Prop);
		Target.LaunchCharacter(Shove, true, true);
		if (bInterrupted)
		{
			RoundAudio->PlayPhysicalEffect(EScapegoatCue::GuardSurprise, Target.GetActorLocation(), .48f);
			RoundAudio->PlayInterruption(true);
		}
		ShowFeedback(bChain ? (bInterrupted ? TEXT("CHAIN REACTION!  STRIKE STOPPED") : TEXT("CHAIN REACTION!  GUARD HIT"))
			: (bInterrupted ? TEXT("PROP INTERRUPTED THE GUARD") : TEXT("PROP HIT THE GUARD")), Cleared);
	}
	if (bPropChainReactions && &Target != Goat)
	{
		PlayVisualImpact(Target, Toward, FMath::Clamp(Speed / 440.f, 0.45f, 1.f));
	}
	PlayPropContact();
	if (bChain)
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG15 chain reaction: %s -> %s at %.0f cm/s"),
			*Body->GetOwner()->GetName(), *Target.GetName(), ApproachSpeed);
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG07 physical prop contact: %s -> %s at %.0f cm/s"),
		*Body->GetOwner()->GetName(), *Target.GetName(), ApproachSpeed);
}

void AScapegoatCourtyard::ApplyBondRecoil(const FVector& Direction)
{
	UCharacterMovementComponent* Movement = Goat->GetCharacterMovement();
	const float Lift = Movement->IsMovingOnGround() ? BondRecoilLift : 0.f;
	Movement->AddImpulse(Direction * BondRecoilSpeed + FVector(0.f, 0.f, Lift), true);
}

double AScapegoatCourtyard::GetElapsed() const
{
	return RoundDuration - GetTimeRemaining();
}

bool AScapegoatCourtyard::IsGuardDistracted(const ACharacter& Attacker) const
{
	return DistractedGuard.Get() == &Attacker && GetWorld()->GetTimeSeconds() < DistractionEndsAt;
}

double AScapegoatCourtyard::GetTacticalBleatCooldownRemaining() const
{
	return bBleatDistraction && (GetElapsed() < GetCombinedEndTime()
		|| (bFestivalDepth && IsValid(Guard) && CanDistractGuard(*Guard)))
		? FMath::Max(0.0, NextTacticalBleatAt - GetWorld()->GetTimeSeconds()) : 0.0;
}

bool AScapegoatCourtyard::CanDistractGuard(const ACharacter& Attacker) const
{
	return GetElapsed() < GetCombinedEndTime();
}

bool AScapegoatCourtyard::OnManualBleat()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bBleatDistraction || Now < NextTacticalBleatAt)
	{
		return false;
	}

	ACharacter* Listener = nullptr;
	const FVector Origin = Goat->GetActorLocation();
	double Closest = FMath::Square(TacticalBleatRange);
	int32 ListenerPriority = 0;
	ACharacter* Catcher = GetGoatcatcher();
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	for (ACharacter* Attacker : { Guard.Get(), PatrolGuard.Get(), Catcher })
	{
		if (!IsValid(Attacker) || !CanDistractGuard(*Attacker) || !Attacker->GetCharacterMovement()->IsMovingOnGround())
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Origin, Attacker->GetActorLocation());
		const int32 Priority = IsGuardWindingUp(*Attacker) ? 2
			: (Attacker == Catcher && GetCatchWindupRemaining() > 0.0) ? 1 : 0;
		if (Distance > FMath::Square(TacticalBleatRange)
			|| (Listener && (Priority < ListenerPriority || (Priority == ListenerPriority && Distance >= Closest)))
			|| GetWorld()->LineTraceTestByObjectType(Origin, Attacker->GetActorLocation(), Walls))
		{
			continue;
		}
		Listener = Attacker;
		Closest = Distance;
		ListenerPriority = Priority;
	}
	if (!Listener)
	{
		return false;
	}

	DistractedGuard = Listener;
	DistractionEndsAt = Now + GuardDistractionDuration;
	NextTacticalBleatAt = Now + FMath::Max(TacticalBleatCooldown, GuardDistractionDuration);
	const bool bStoppedWindup = StopGuardWarning(*Listener, EScapegoatFestivalSave::Bleat);
	InterruptGoatcatcher(*Listener, TEXT("bleat"));
	OnGuardDisrupted(*Listener);
	Listener->GetCharacterMovement()->StopMovementImmediately();
	const FVector Facing = (Origin - Listener->GetActorLocation()).GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		Listener->SetActorRotation(Facing.Rotation());
	}
	ShowFeedback(bStoppedWindup ? TEXT("BLEAT!  GUARD LOST THE STRIKE") : TEXT("BLEAT!  GUARD DISTRACTED"), Cleared);
	UE_LOG(LogKingdomJam, Display, TEXT("SG15 bleat distracted %s for %.1fs; windup stopped=%d"),
		*Listener->GetName(), GuardDistractionDuration, bStoppedWindup);
	return true;
}

bool AScapegoatCourtyard::IsKingFrustrated() const
{
	return GetWorld()->GetTimeSeconds() < FrustrationEndsAt;
}

void AScapegoatCourtyard::NoteKingSetback(const TCHAR* Context)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bKingFrustration && Now >= NextFrustrationAt)
	{
		NextFrustrationAt = Now + 9.0;
		FrustrationEndsAt = Now + 2.0;
		bFrustrationVoicePending = true;
		UE_LOG(LogKingdomJam, Display, TEXT("SG15 king frustrated at %.2fs: %s"), GetElapsed(), Context ? Context : GetHazardName());
	}
}

void AScapegoatCourtyard::PresentKingVoice(EScapegoatCue Cue)
{
	// An insult still uses the normal audio queue, but a sabotage gesture has its own recovery gate.
	if (Cue != EScapegoatCue::Insult || GetWorld()->GetTimeSeconds() >= SabotageReactionUntil)
	{
		Super::PresentKingVoice(Cue);
	}
}

bool AScapegoatCourtyard::AcknowledgeFestivalSabotage(const TCHAR* Context)
{
	const int32 Act = IsChaosDemonstration() ? 4 : static_cast<int32>(Phase) + 1;
	if (!bFestivalDepth || !bKingFrustration || DrivesKingForSequence() || Act == LastAcknowledgedSabotageAct)
	{
		return false;
	}
	LastAcknowledgedSabotageAct = Act;
	const double Now = GetWorld()->GetTimeSeconds();
	// Let the King finish travelling or recovering before playing the visual reaction.
	SabotageReactionUntil = Now + 6.0;
	bSabotageGesturePending = true;
	FrustrationEndsAt = Now + 3.0;
	NextFrustrationAt = FMath::Max(NextFrustrationAt, Now + 9.0);
	bFrustrationVoicePending = true;
	RoundAudio->PlayCrowdReaction(0.9f);
	UE_LOG(LogKingdomJam, Display, TEXT("SG49B sabotage acknowledged in act %d at %.2fs: %s"), Act, GetElapsed(), Context);
	return true;
}

void AScapegoatCourtyard::ReportPartialFestivalSave(const TCHAR* Action)
{
	if (bFestivalDepth && (!WindingGuards.IsEmpty() || bFireWindingUp))
	{
		PartialSaveAction = Action;
		UE_LOG(LogKingdomJam, Display, TEXT("SG49B partial save at %.2fs: %s"), GetElapsed(), *GetPartialSaveFeedback());
	}
}

FString AScapegoatCourtyard::GetPartialSaveFeedback() const
{
	if (!PartialSaveAction || (!bFireWindingUp && WindingGuards.IsEmpty()))
	{
		return FString();
	}
	const TCHAR* Remaining = bFireWindingUp
		? (WindingGuards.IsEmpty() ? TEXT("Fire still live") : TEXT("Fire and guard still live"))
		: (WindingGuards.Num() == 1 ? TEXT("One guard still winding up") : TEXT("Two guards still winding up"));
	return FString::Printf(TEXT("%s / %s"), PartialSaveAction, Remaining);
}

double AScapegoatCourtyard::GetFestivalReprieveRemaining() const
{
	return FMath::Max(0.0, FestivalReprieveUntil - GetElapsed());
}

void AScapegoatCourtyard::DelayDuelForSpoiledToast()
{
	bToastDelayPending = true;
}

void AScapegoatCourtyard::TrackFestivalDisplacement(const AActor* Source)
{
	if (IsValid(Source) && King->GetDemonstrationState() == EScapegoatKingState::Telegraph)
	{
		bKingHitDuringWarning = true;
		bKingHitByPropDuringWarning |= Source != Goat;
	}
}

float AScapegoatCourtyard::RecordFestivalSave(EScapegoatFestivalSave Save, bool bWarningCleared, bool bPropDisplacement)
{
	if (!bFestivalDepth)
	{
		return 0.f;
	}
	const double Elapsed = GetElapsed();
	const bool bChaos = IsChaosDemonstration();
	if (bWarningCleared)
	{
		const double Window = Phase == ECourtyardPhase::Guard ? 6.5 : bChaos ? 7.0 : 5.0;
		FestivalReprieveUntil = Elapsed + Window;
		NextWarningAt = FMath::Max(NextWarningAt, FestivalReprieveUntil);
		if (Phase == ECourtyardPhase::Guard)
		{
			bRegroupToFarSide = !bRegroupToFarSide;
			RegroupGoal = Hazards[0]->GetActorLocation() + FVector(155.f, bRegroupToFarSide ? 225.f : -235.f, 0.f);
			RegroupUntil = Elapsed + 3.2;
			PursuitAvailableAt = FMath::Max(PursuitAvailableAt, RegroupUntil);
		}
	}
	const bool bEnvironmental = Save == EScapegoatFestivalSave::Douse || Save == EScapegoatFestivalSave::Prop
		|| Save == EScapegoatFestivalSave::Cover || bPropDisplacement;
	float Restored = 0.f;
	if (bChaos && bEnvironmental && !bChaosRecoveryAwarded)
	{
		bChaosRecoveryAwarded = true;
		Restored = RestoreGoatHealth(10.f);
	}
	else if (Phase == ECourtyardPhase::Fire && Save == EScapegoatFestivalSave::Douse)
	{
		Restored = RestoreGoatHealth(12.f);
	}
	const TCHAR* Reasons[] = { TEXT("cover"), TEXT("bleat"), TEXT("headbutt"), TEXT("knockdown"),
		TEXT("prop"), TEXT("displacement"), TEXT("douse") };
	UE_LOG(LogKingdomJam, Display, TEXT("SG33 save %s at %.2fs: cleared=%d, respite %.2fs, health restored %.0f"),
		Reasons[static_cast<uint8>(Save)], Elapsed, bWarningCleared, GetFestivalReprieveRemaining(), Restored);
	return Restored;
}

const AActor* AScapegoatCourtyard::GetBrazier() const
{
	return Hazards.IsValidIndex(1) ? Hazards[1].Get() : nullptr;
}

FVector AScapegoatCourtyard::GetBrazierEffectOrigin(float OriginalHeight) const
{
	const double Height = BrazierVisuals.IsPresent() ? FScapegoatBrazierVisuals::FlameOriginHeight : OriginalHeight;
	return GetBrazier()->GetActorLocation() + FVector(0, 0, Height);
}

bool AScapegoatCourtyard::IsChaosDemonstration() const
{
	return bFestivalSabotage && Phase >= ECourtyardPhase::Patrol;
}

bool AScapegoatCourtyard::CanWarnForFire() const
{
	return !IsGuardDemonstration() && !bFireDoused;
}

bool AScapegoatCourtyard::IsFireReadyToWarn() const
{
	return CanWarnForFire() && (!bOrganicFestival
		|| FVector::DistSquared2D(King->GetActorLocation(), Hazards[1]->GetActorLocation()) <= FMath::Square(FireRadius + 150.f));
}

bool AScapegoatCourtyard::IsClearingFire() const
{
	return FireClearanceGoal.IsSet() && !bFireDoused && GetElapsed() < NextWarningAt;
}

FVector AScapegoatCourtyard::GetKingApproachGoal() const
{
	if (bFestivalDepth && Phase == ECourtyardPhase::Guard && GetElapsed() < RegroupUntil)
	{
		return RegroupGoal;
	}
	if (bOrganicFestival)
	{
		if (IsClearingFire())
		{
			return FireClearanceGoal.GetValue();
		}
		if (Phase == ECourtyardPhase::Fire && bFireDoused)
		{
			return Hazards[0]->GetActorLocation();
		}
	}
	return GetHazardLocation();
}

float AScapegoatCourtyard::GetKingApproachStopDistance() const
{
	if (!bOrganicFestival)
	{
		return Super::GetKingApproachStopDistance();
	}
	return IsClearingFire() ? 62.f : CanWarnForFire() ? FireRadius * .62f : 138.f;
}

bool AScapegoatCourtyard::ShouldApproachDuringWarning() const
{
	return bOrganicFestival && bFireWindingUp && !bFireDoused;
}

bool AScapegoatCourtyard::IsFireWindingUp() const
{
	return IsValid(King) && King->GetDemonstrationState() == EScapegoatKingState::Telegraph && bFireWindingUp;
}

void AScapegoatCourtyard::SetFireDoused(bool bDoused)
{
	if (bDoused == bFireDoused)
	{
		return;
	}
	bFireDoused = bDoused;
	if (IsChaosDemonstration())
	{
		ActiveHazard = bDoused ? 0 : 1;
	}
	if (bDoused && IsFireWindingUp())
	{
		bFireWindingUp = false;
		if (WindingGuards.IsEmpty())
		{
			King->CancelWarning();
		}
	}
	RefreshSignals();
}

double AScapegoatCourtyard::GetPhaseEnd() const
{
	switch (Phase)
	{
	case ECourtyardPhase::Practice: return PracticeEndsAt;
	case ECourtyardPhase::Guard: return GuardEndsAt;
	case ECourtyardPhase::Fire: return FireEndsAt;
	case ECourtyardPhase::Patrol: return PatrolEndsAt;
	case ECourtyardPhase::Finale: return GetCombinedEndTime();
	}
	return GetCombinedEndTime();
}

const TCHAR* AScapegoatCourtyard::GetArenaPhaseName() const
{
	switch (Phase)
	{
	case ECourtyardPhase::Practice: return TEXT("SAFE PRACTICE");
	case ECourtyardPhase::Guard: return TEXT("GUARD DEMONSTRATION");
	case ECourtyardPhase::Fire: return TEXT("FIRE DEMONSTRATION");
	case ECourtyardPhase::Patrol: return TEXT("TWO-GUARD DEMONSTRATION");
	case ECourtyardPhase::Finale: return TEXT("COURTYARD FINALE");
	}
	return TEXT("COURTYARD");
}

const TCHAR* AScapegoatCourtyard::GetHazardName() const
{
	if (IsChaosDemonstration() && !bFireDoused)
	{
		return WindingGuards.IsEmpty() ? TEXT("Fire burst") : TEXT("Fire and guards");
	}
	return IsGuardDemonstration() ? TEXT("Guard strike") : TEXT("Fire burst");
}

void AScapegoatCourtyard::UpdateGuards()
{
	const double Elapsed = GetElapsed();
	while (Phase != ECourtyardPhase::Finale && Elapsed >= GetPhaseEnd())
	{
		Phase = static_cast<ECourtyardPhase>(static_cast<uint8>(Phase) + 1);
		ActiveHazard = Phase == ECourtyardPhase::Fire || Phase == ECourtyardPhase::Finale ? 1 : 0;
		if (IsChaosDemonstration())
		{
			ActiveHazard = bFireDoused ? 0 : 1;
		}
		const bool bSameChaosAct = bFestivalDepth && Phase == ECourtyardPhase::Finale;
		NextWarningAt = bSameChaosAct ? FMath::Max(NextWarningAt, Elapsed) : Elapsed;
		PursuitAvailableAt = Elapsed + GuardPursuitDelay;
		if (bFestivalDepth && !bSameChaosAct)
		{
			bSabotageGesturePending = false;
			FestivalReprieveUntil = 0.0;
			RegroupUntil = 0.0;
			if (Phase == ECourtyardPhase::Guard && bToastDelayPending)
			{
				bToastDelayPending = false;
				FestivalReprieveUntil = Elapsed + 4.0;
				NextWarningAt = FestivalReprieveUntil;
			}
		}
		FireClearanceGoal.Reset();
		PartialSaveAction = nullptr;
		WindingGuards.Reset();
		bFireWindingUp = false;
		RefreshSignals();
		UE_LOG(LogKingdomJam, Display, TEXT("SG06 phase %.2fs: %s"), Elapsed, GetArenaPhaseName());
	}

	if (!PatrolGuard && Phase >= ECourtyardPhase::Patrol)
	{
		UStaticMeshComponent* Armor = nullptr;
		PatrolGuard = SpawnGuard(PatrolStart, Armor);
		PatrolArmor = Armor;
		if (PatrolGuard)
		{
			EnablePropContacts(*PatrolGuard);
			UCharacterMovementComponent* Movement = PatrolGuard->GetCharacterMovement();
			Movement->MaxWalkSpeed = 415.f;
			Movement->bOrientRotationToMovement = true;
			RefreshSignals();
		}
	}

	const bool bPursuing = ShouldPursueKing();
	const FVector KingLocation = King->GetActorLocation();
	if (IsValid(Guard) && !IsCharacterDown(*Guard) && !IsGuardWindingUp(*Guard) && !IsGuardDistracted(*Guard))
	{
		if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(Guard))
		{
			if (Skeletal->CanPursueKing(GuardPost, KingLocation, bPursuing))
			{
				WalkToKing(*Skeletal);
			}
			else
			{
				Skeletal->Patrol(GuardPost, FVector::RightVector, Goat, KingLocation);
			}
		}
		else if (bPursuing)
		{
			WalkToKing(*Guard);
		}
		else if (!bOrganicFestival)
		{
			WalkTo(*Guard, GuardPost);
		}
	}
	if (IsValid(PatrolGuard) && !IsCharacterDown(*PatrolGuard) && !IsGuardWindingUp(*PatrolGuard) && !IsGuardDistracted(*PatrolGuard))
	{
		const FVector Position = PatrolGuard->GetActorLocation();
		const FVector Flank = Hazards[0]->GetActorLocation() + FVector(0.f, GuardPostDistance, 0.f);
		if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(PatrolGuard))
		{
			const FVector Post = IsGuardDemonstration() && !IsChaosDemonstration() ? Flank : PatrolStart;
			if (Skeletal->CanPursueKing(Post, KingLocation, bPursuing))
			{
				WalkToKing(*Skeletal);
			}
			else
			{
				Skeletal->Patrol(Post, (PatrolTurn - PatrolStart).GetSafeNormal2D(), Goat, KingLocation);
			}
		}
		else if (bPursuing)
		{
			WalkToKing(*PatrolGuard);
		}
		else if (IsGuardDemonstration())
		{
			WalkTo(*PatrolGuard, Flank);
		}
		else
		{
			const FVector Goal = bPatrolReturning ? PatrolStart : PatrolTurn;
			if (FVector::DistSquared2D(Position, Goal) < FMath::Square(55.f))
			{
				bPatrolReturning = !bPatrolReturning;
			}
			WalkTo(*PatrolGuard, bPatrolReturning ? PatrolStart : PatrolTurn);
		}
	}
}

bool AScapegoatCourtyard::ShouldPursueKing() const
{
	if (bOrganicFestival)
	{
		return Phase == ECourtyardPhase::Guard || IsChaosDemonstration();
	}
	// During Chaos the guards close in during the fire's downtime as well as during its warning.
	return IsChaosDemonstration() || (Phase != ECourtyardPhase::Practice && IsGuardDemonstration()
		&& GetElapsed() >= PursuitAvailableAt);
}

void AScapegoatCourtyard::WalkToKing(ACharacter& Attacker) const
{
	const UCapsuleComponent* Capsule = Attacker.GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Position = Attacker.GetActorLocation();
	const bool bRoyalDown = King->IsRoyalRagdoll();
	const FVector Target = bRoyalDown ? King->GetRoyalGroundBodyPoint(Position) : King->GetActorLocation();
	const FVector Delta = Target - Position;
	const float Distance = Delta.Size2D();
	const float StopDistance = FMath::Max(Radius * 2.f, GuardReach * 0.67f) + (bRoyalDown ? 8.f : 0.f);
	FVector Heading = Delta.GetSafeNormal2D();
	AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Attacker);
	if (Distance <= StopDistance)
	{
		if (Skeletal)
		{
			Skeletal->FaceBetweenAttacks(Delta);
		}
		if (bRoyalDown)
		{
			FVector& Velocity = Attacker.GetCharacterMovement()->Velocity;
			Velocity -= Heading * FMath::Max(0., FVector::DotProduct(Velocity, Heading));
			if (Distance < StopDistance - 14.f)
			{
				Attacker.AddMovementInput(-Heading);
			}
		}
		return;
	}

	// Try the direct route, then a short sidestep along whatever blocks the capsule.
	if (bFocusedHeadbutt)
	{
		const ACharacter* Neighbor = &Attacker == Guard.Get() ? PatrolGuard.Get() : Guard.Get();
		if (IsValid(Neighbor) && FVector::DistSquared2D(Position, Neighbor->GetActorLocation()) < FMath::Square(140.f))
		{
			Heading = (Heading + (Position - Neighbor->GetActorLocation()).GetSafeNormal2D() * 0.62f).GetSafeNormal2D();
		}
	}
	SteerGuard(Attacker, Heading, FMath::Clamp(Distance - StopDistance, 24.f, 135.f), King);
}

void AScapegoatCourtyard::SteerGuard(ACharacter& Attacker, const FVector& Heading, float LookAhead, const AActor* GoalActor) const
{
	const UCapsuleComponent* Capsule = Attacker.GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardPursuit), false, &Attacker);
	if (GoalActor)
	{
		Query.AddIgnoredActor(GoalActor);
	}
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius - 2.f, Capsule->GetScaledCapsuleHalfHeight() - 3.f);
	const FVector Start = Attacker.GetActorLocation() + FVector(0.f, 0.f, 4.f);
	for (float Angle : { 0.f, 55.f, -55.f, 90.f, -90.f })
	{
		const FVector Travel = Heading.RotateAngleAxis(Angle, FVector::UpVector);
		if (!GetWorld()->SweepTestByChannel(Start, Start + Travel * LookAhead, FQuat::Identity,
			Capsule->GetCollisionObjectType(), Shape, Query, Responses))
		{
			if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Attacker))
			{
				Skeletal->FaceBetweenAttacks(Travel * 100.);
			}
			Attacker.AddMovementInput(Travel);
			return;
		}
	}
}

bool AScapegoatCourtyard::GuardInReach(const ACharacter* Attacker, const AScapegoatKing& Target) const
{
	if (!IsValid(Attacker) || IsCharacterDown(*Attacker) || IsGuardDistracted(*Attacker) || !Attacker->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	const FVector Delta = Target.GetActorLocation() - Attacker->GetActorLocation();
	return Delta.SizeSquared2D() <= FMath::Square(GuardReach) && FMath::Abs(Delta.Z) <= 68.f;
}

bool AScapegoatCourtyard::GuardHasClearStrike(const ACharacter& Attacker, const AScapegoatKing& Target) const
{
	FCollisionObjectQueryParams Blockers;
	Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
	Blockers.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatGuardStrike), false, &Attacker);
	Query.AddIgnoredActor(&Target);
	const FVector Offset(0.f, 0.f, GuardChestOffset);
	const float StrikeRadius = bFestivalSabotage ? 13.f : 9.f;
	return !GetWorld()->SweepTestByObjectType(Attacker.GetActorLocation() - Offset,
		Target.GetActorLocation() - Offset, FQuat::Identity, Blockers, FCollisionShape::MakeSphere(StrikeRadius), Query);
}

bool AScapegoatCourtyard::IsGuardStrikeBlocked(const ACharacter& Attacker) const
{
	return IsGuardWindingUp(Attacker) && !GuardHasClearStrike(Attacker, *King);
}

bool AScapegoatCourtyard::CanBeginWarning() const
{
	const double Elapsed = GetElapsed();
	const bool bGuardThreat = (IsGuardDemonstration() || IsChaosDemonstration())
		&& (GuardInReach(Guard, *King) || GuardInReach(PatrolGuard, *King));
	if (bOrganicFestival && Phase == ECourtyardPhase::Practice)
	{
		return false;
	}
	return Elapsed >= NextWarningAt && GetPhaseEnd() - Elapsed > King->GetWarningDuration() + 0.72
		&& (IsFireReadyToWarn() || bGuardThreat);
}

bool AScapegoatCourtyard::CanWarnAwayFromStation() const
{
	if (bOrganicFestival)
	{
		return CanBeginWarning();
	}
	return ShouldPursueKing() && (!IsChaosDemonstration() || !CanWarnForFire()) && CanBeginWarning();
}

bool AScapegoatCourtyard::IsGuardWindingUp(const ACharacter& Attacker) const
{
	return King->GetDemonstrationState() == EScapegoatKingState::Telegraph && WindingGuards.Contains(&Attacker);
}

void AScapegoatCourtyard::OnKingPhaseChanged()
{
	PartialSaveAction = nullptr;
	const EScapegoatKingState State = King->GetDemonstrationState();
	if (State == EScapegoatKingState::Telegraph)
	{
		bFireWindingUp = IsFireReadyToWarn();
		bWarningIncludedFire = bFireWindingUp;
		if (bFestivalDepth)
		{
			KingAtWarning = King->GetActorLocation();
			bKingHitDuringWarning = false;
			bKingHitByPropDuringWarning = false;
		}
		if (IsGuardDemonstration() || IsChaosDemonstration())
		{
			bGuardWarningAtStation = FVector::DistSquared2D(King->GetActorLocation(),
				Hazards[0]->GetActorLocation()) <= FMath::Square(45.f);
			for (ACharacter* Attacker : { Guard.Get(), PatrolGuard.Get() })
			{
				if (!GuardInReach(Attacker, *King))
				{
					continue;
				}
				WindingGuards.Add(Attacker);
				const FVector Facing = (King->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
				if (!Facing.IsNearlyZero())
				{
					Attacker->SetActorRotation(Facing.Rotation());
				}
				Attacker->GetCharacterMovement()->StopMovementImmediately();
			}
			if (!WindingGuards.IsEmpty())
			{
				RoundAudio->RequestVoice(EScapegoatCue::Guards);
			}
		}
	}
	else if (State != EScapegoatKingState::Demonstrate)
	{
		WindingGuards.Reset();
		bFireWindingUp = false;
	}
	RefreshSignals();
	if (State == EScapegoatKingState::Telegraph)
	{
		WarningPhase = Phase;
		if (WindingGuards.Num() > 1 || Phase == ECourtyardPhase::Finale)
		{
			RoundAudio->PlayFestivalEffect(EScapegoatCue::CrowdGasp, 0.85f);
		}
		UE_LOG(LogKingdomJam, Display, TEXT("SG06 warning %.2fs: %s, %d winding guards"), GetElapsed(), GetHazardName(), WindingGuards.Num());
		if (bOrganicFestival)
		{
			UE_LOG(LogKingdomJam, Display, TEXT("SG28A warning %.2fs: fire=%d guards=%d distance to station %.0f cm"),
				GetElapsed(), bFireWindingUp, WindingGuards.Num(), FVector::Dist2D(King->GetActorLocation(), GetHazardLocation()));
		}
		if (bFireWindingUp && !WindingGuards.IsEmpty())
		{
			UE_LOG(LogKingdomJam, Display, TEXT("SG17 overlapping warning: fire and %d guards at %.2fs"), WindingGuards.Num(), GetElapsed());
		}
	}
	else if (State == EScapegoatKingState::Demonstrate && bFireWindingUp && !bFireDoused)
	{
		if (GetBrazier())
		{
			PresentBurst(EScapegoatBurst::Fire, GetBrazierEffectOrigin(18.f));
		}
	}
}

void AScapegoatCourtyard::RefreshSignals()
{
	const EScapegoatKingState State = King->GetDemonstrationState();
	const bool bWarning = State == EScapegoatKingState::Telegraph;
	const bool bFired = State == EScapegoatKingState::Demonstrate;
	for (ACharacter* Attacker : { Guard.Get(), PatrolGuard.Get() })
	{
		if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(Attacker))
		{
			Skeletal->SetWindingUp(IsGuardWindingUp(*Skeletal), King->GetWarningDuration());
		}
	}
	for (int32 Index = 0; Index < Hazards.Num(); ++Index)
	{
		const FLinearColor Idle = Index == 0 ? FLinearColor(0.10f, 0.33f, 0.57f) : FLinearColor(0.43f, 0.12f, 0.02f);
		const bool bActive = Index == ActiveHazard && Phase != ECourtyardPhase::Practice
			&& (Index != 0 || bGuardWarningAtStation);
		const FLinearColor Signal = Index == 1 && bFireDoused ? FLinearColor(0.06f, 0.40f, 0.54f)
			: bActive && bWarning ? SignalGold : bActive && bFired ? SignalFire : Idle;
		Hazards[Index]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(CourtyardTintParameter, FVector(Signal));
	}
	if (GuardArmor)
	{
		const FLinearColor Color = IsGuardWindingUp(*Guard)
			? FLinearColor(0.72f, 0.29f, 1.f) : FLinearColor(0.3f, 0.11f, 0.67f);
		GuardArmor->SetVectorParameterValueOnMaterials(CourtyardTintParameter, FVector(Color));
	}
	if (PatrolArmor)
	{
		const FLinearColor Color = IsGuardWindingUp(*PatrolGuard)
			? FLinearColor(0.98f, 0.32f, 0.64f) : FLinearColor(0.63f, 0.14f, 0.46f);
		PatrolArmor->SetVectorParameterValueOnMaterials(CourtyardTintParameter, FVector(Color));
	}
}

bool AScapegoatCourtyard::TryInterruptGuard(ACharacter& Attacker)
{
	return StopGuardWarning(Attacker, EScapegoatFestivalSave::Headbutt);
}

bool AScapegoatCourtyard::StopGuardWarning(ACharacter& Attacker, EScapegoatFestivalSave Save)
{
	if (!IsGuardWindingUp(Attacker) || WindingGuards.Remove(&Attacker) == 0)
	{
		return false;
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG06 guard interrupted at %.2fs; %d windups left"), GetElapsed(), WindingGuards.Num());
	const bool bWarningCleared = WindingGuards.IsEmpty() && !bFireWindingUp;
	RecordFestivalSave(Save, bWarningCleared);
	if (bWarningCleared)
	{
		King->CancelWarning();
		if (!IsChaosDemonstration() || !AcknowledgeFestivalSabotage(TEXT("all royal threats stopped")))
		{
			NoteKingSetback();
		}
		UE_LOG(LogKingdomJam, Display, TEXT("SG06 guard encounter stopped before strike"));
	}
	else
	{
		ReportPartialFestivalSave(TEXT("Guard stopped"));
		RefreshSignals();
	}
	return true;
}

void AScapegoatCourtyard::FireHazard(AScapegoatKing& Target)
{
	AActor* Causer = nullptr;
	float Damage = 0.f;
	const TCHAR* MissFeedback = nullptr;
	bool bCovered = false;
	if (IsGuardDemonstration() || !WindingGuards.IsEmpty())
	{
		for (ACharacter* Attacker : WindingGuards)
		{
			if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(Attacker);
				Skeletal && !IsCharacterDown(*Skeletal) && !IsGuardDistracted(*Skeletal)
				&& Skeletal->GetCharacterMovement()->IsMovingOnGround())
			{
				Skeletal->PresentAttack();
			}
		}
		for (ACharacter* Attacker : WindingGuards)
		{
			if (GuardInReach(Attacker, Target))
			{
				const FVector ToKing = (Target.GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
				if (FVector::DotProduct(Attacker->GetActorForwardVector(), ToKing) < 0.62f)
				{
					continue;
				}
				if (GuardHasClearStrike(*Attacker, Target))
				{
					Causer = Attacker;
					Damage = Phase == ECourtyardPhase::Finale ? 18.f : Phase == ECourtyardPhase::Patrol ? 14.f : 11.f;
					break;
				}
				bCovered = true;
			}
		}
		if (!Causer)
		{
			MissFeedback = bCovered ? TEXT("STRIKE BLOCKED BY COVER") : TEXT("GUARD STRIKE MISSED");
			UE_LOG(LogKingdomJam, Display, TEXT("SG06 guard missed at %.2fs: %s"), GetElapsed(), bCovered ? TEXT("physical cover") : TEXT("out of reach"));
		}
	}
	if (!Causer && bFireWindingUp && !bFireDoused)
	{
		const FVector Pad = Hazards[1]->GetActorLocation();
		const float Feet = Target.GetActorLocation().Z - Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const bool bOnFire = FVector::DistSquared2D(Target.GetActorLocation(), Pad) <= FMath::Square(FireRadius)
			&& FMath::Abs(Feet - Pad.Z) <= 38.f;
		if (bOnFire)
		{
			Causer = Hazards[1];
			Damage = Phase == ECourtyardPhase::Finale ? 18.f : 12.f;
		}
		else
		{
			MissFeedback = TEXT("KING CLEAR OF THE FIRE");
			UE_LOG(LogKingdomJam, Display, TEXT("SG06 fire missed at %.2fs: king outside the burst"), GetElapsed());
		}
	}
	if (!Causer)
	{
		if (MissFeedback)
		{
			ShowFeedback(MissFeedback, Cleared);
		}
		bool bAcknowledged = false;
		if (bFestivalDepth && bCovered)
		{
			RecordFestivalSave(EScapegoatFestivalSave::Cover, true);
			bAcknowledged = AcknowledgeFestivalSabotage(IsChaosDemonstration()
				? TEXT("all royal threats cleared with cover") : TEXT("duel strike blocked by cover"));
		}
		else if (bFestivalDepth && MissFeedback && bKingHitDuringWarning
			&& FVector::DistSquared2D(Target.GetActorLocation(), KingAtWarning) >= FMath::Square(90.f))
		{
			RecordFestivalSave(EScapegoatFestivalSave::Displacement, true, bKingHitByPropDuringWarning);
			bAcknowledged = IsChaosDemonstration() && AcknowledgeFestivalSabotage(TEXT("King moved clear of all royal threats"));
		}
		if (!bAcknowledged)
		{
			NoteKingSetback();
		}
	}
	else
	{
		UE_LOG(LogKingdomJam, Display, TEXT("SG06 landed at %.2fs: %s, %.0f damage, %d winding guards"),
			GetElapsed(), GetHazardName(), Damage, WindingGuards.Num());
		// Even when both guards have a valid strike, this demonstration contacts the bond once.
		UGameplayStatics::ApplyDamage(&Target, Damage, nullptr, Causer, nullptr);
	}
}

void AScapegoatCourtyard::AdvanceHazard()
{
	if (WarningPhase == Phase)
	{
		if (Phase == ECourtyardPhase::Finale && !bFestivalSabotage)
		{
			ActiveHazard = 1 - ActiveHazard;
		}
		const float Rest = bOrganicFestival ? 2.45f : Phase == ECourtyardPhase::Finale && !bFestivalSabotage ? 0.15f : DemonstrationRest;
		const double Next = GetElapsed() + Rest + (bFestivalDepth && IsChaosDemonstration() ? 2.8 : 0.0);
		NextWarningAt = bFestivalDepth ? FMath::Max(Next, FestivalReprieveUntil) : Next;
		PursuitAvailableAt = NextWarningAt + GuardPursuitDelay;
		if (bOrganicFestival && bWarningIncludedFire && !bFireDoused)
		{
			const FVector Fire = Hazards[1]->GetActorLocation();
			const FVector TowardCourtyard = (Hazards[0]->GetActorLocation() - Fire).GetSafeNormal2D();
			FireClearanceGoal = Fire + TowardCourtyard * (FireRadius + 210.f);
		}
		else
		{
			FireClearanceGoal.Reset();
		}
	}
	RoundAudio->RequestVoice(EScapegoatCue::Recover);
	if (WarningPhase == Phase)
	{
		RoundAudio->PlayFestivalEffect(EScapegoatCue::CrowdCheer, 0.9f);
	}
}
