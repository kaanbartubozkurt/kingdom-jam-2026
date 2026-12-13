#include "ScapegoatGameMode.h"
#include "ScapegoatGuard.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFestivalVfx.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGoatAnimation.h"
#include "ScapegoatHUD.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr TCHAR ArenaMap[] = TEXT("/Game/ThirdPerson/Lvl_ThirdPerson");
	const FLinearColor HazardIdle(0.52f, 0.045f, 0.03f);
	const FLinearColor HazardActive(1.f, 0.22f, 0.015f);
	const FLinearColor Cyan(0.03f, 0.67f, 0.9f);
	const FLinearColor GuardPurple(0.3f, 0.11f, 0.67f);
	const FVector GuardPost(980.f, 760.f, 92.f);
	const FName GameModeTintParameter(TEXT("Color"));
	constexpr float ImpactFlashDuration = 0.14f;
	constexpr double FeedbackDuration = 1.8;
}

AScapegoatGameMode::AScapegoatGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	HUDClass = AScapegoatHUD::StaticClass();
	KingClass = AScapegoatKing::StaticClass();
	RoundAudio = CreateDefaultSubobject<UScapegoatAudio>(TEXT("RoundAudio"));
	FestivalVfx = CreateDefaultSubobject<UScapegoatFestivalVfx>(TEXT("FestivalVfx"));

	static ConstructorHelpers::FClassFinder<AKingdomJamCharacter> Player(
		TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	static ConstructorHelpers::FClassFinder<APlayerController> Controller(
		TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	DefaultPawnClass = Player.Class;
	PlayerControllerClass = Controller.Class;
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	ShapeMaterial = Material.Object;
}

void AScapegoatGameMode::StartPlay()
{
	Super::StartPlay();

	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
	if (!ensure(Goat && CubeMesh && CylinderMesh && KingClass))
	{
		return;
	}

	const AScapegoatFullGame* Festival = Cast<AScapegoatFullGame>(this);
	bRequestedGoatPresentation = UGameplayStatics::HasOption(OptionsString, TEXT("SG21"))
		|| (Festival && Festival->UsesPlayerExperience());
	if (bRequestedGoatPresentation)
	{
		if (Goat->EnableGoatPresentation())
		{
			// Use the most recently evaluated bone pose for the contact sweep.
			AddTickPrerequisiteComponent(Goat->GetMesh());
			UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT using skeletal goat presentation"));
		}
	}
	const FTransform Spawn = GetGoatStart();
	Goat->SetActorLocationAndRotation(Spawn.GetLocation(), Spawn.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	Controller->SetControlRotation(FRotator(-7.f, Spawn.Rotator().Yaw, 0.f));
	Goat->ScapegoatHealth = StartingHealth;
	if (UCameraComponent* Camera = Goat->GetFollowCamera())
	{
		Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Camera->PostProcessSettings.MotionBlurAmount = PrototypeMotionBlur;
	}

	SpawnArena();
	if (!ensure(King && Guard && Hazards.Num() == 2 && Hazards[0] && Hazards[1]))
	{
		return;
	}
	bRequestedKingPresentation = UGameplayStatics::HasOption(OptionsString, TEXT("SG22"));
	if (bRequestedKingPresentation)
	{
		King->EnableRoyalPresentation();
	}

	if (Controller->PlayerCameraManager)
	{
		ImpactShake = Cast<UScapegoatImpactShake>(
			Controller->PlayerCameraManager->AddNewCameraModifier(UScapegoatImpactShake::StaticClass()));
	}

	if (WantsOpening())
	{
		FinalTimeRemaining = RoundDuration;
		RoundState = EScapegoatRound::Opening;
		return;
	}
	StartRound();
}

void AScapegoatGameMode::StartRound(bool bPlayIntroVoice)
{
	RoundEndsAt = GetWorld()->GetTimeSeconds() + RoundDuration;
	RoundState = EScapegoatRound::Playing;
	King->StartDemonstrating(*this);
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT round started: %.0f health, %.0f seconds"), StartingHealth, RoundDuration);
	if (bPlayIntroVoice)
	{
		RoundAudio->RequestVoice(EScapegoatCue::Intro);
	}
	OnGoatHealthChanged.Broadcast(GetHealthFraction(), GetGoatCondition());
}

FTransform AScapegoatGameMode::GetGoatStart() const
{
	return FTransform(FRotator(0.f, 90.f, 0.f), FVector(940.f, -555.f, 100.f));
}

void AScapegoatGameMode::SpawnArena()
{
	Hazards.Add(SpawnShape(CylinderMesh, FVector(1200.f, 110.f, 6.f), FVector(2.5f, 2.5f, 0.12f), HazardActive));
	Hazards.Add(SpawnShape(CylinderMesh, FVector(1200.f, 760.f, 6.f), FVector(2.5f, 2.5f, 0.12f), HazardIdle));

	for (const FVector& Location : { FVector(880.f, -350.f, 48.f), FVector(990.f, 385.f, 48.f), FVector(1450.f, 250.f, 48.f) })
	{
		if (AStaticMeshActor* Crate = SpawnShape(CubeMesh, Location, FVector(0.82f), Cyan, true))
		{
			Crate->Tags.Add(TEXT("ScapegoatProp"));
		}
	}

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	King = GetWorld()->SpawnActor<AScapegoatKing>(KingClass, FVector(1200.f, -270.f, 94.f), FRotator(0.f, 90.f, 0.f), Spawn);

	UStaticMeshComponent* Armor = nullptr;
	Guard = SpawnGuard(GuardPost, Armor);
	GuardArmor = Armor;
}

ACharacter* AScapegoatGameMode::SpawnGuard(const FVector& Location, UStaticMeshComponent*& OutArmor, bool bUnarmedCatcher)
{
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	UClass* GuardClass = (bUseSkeletalGuards || bUnarmedCatcher) ? AScapegoatGuard::StaticClass() : ACharacter::StaticClass();
	ACharacter* NewGuard = GetWorld()->SpawnActor<ACharacter>(GuardClass, Location, FRotator(0.f, -90.f, 0.f), Spawn);
	if (NewGuard)
	{
		NewGuard->AutoPossessAI = EAutoPossessAI::Disabled;
		UCharacterMovementComponent* GuardMovement = NewGuard->GetCharacterMovement();
		GuardMovement->bRunPhysicsWithNoController = true;
		GuardMovement->MaxWalkSpeed = 300.f;
		GuardMovement->SetDefaultMovementMode();
		NewGuard->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		NewGuard->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
		NewGuard->Tags.Add(TEXT("ScapegoatGuard"));
		if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(NewGuard); Skeletal && Skeletal->EnableGuardPresentation(!bUnarmedCatcher))
		{
			OutArmor = nullptr;
			return NewGuard;
		}
		OutArmor = NewObject<UStaticMeshComponent>(NewGuard, TEXT("GuardArmor"));
		NewGuard->AddInstanceComponent(OutArmor);
		OutArmor->SetupAttachment(NewGuard->GetRootComponent());
		OutArmor->ComponentTags.Add(TEXT("ScapegoatImpactVisual"));
		OutArmor->SetStaticMesh(CubeMesh);
		OutArmor->SetMaterial(0, ShapeMaterial);
		OutArmor->SetRelativeScale3D(FVector(0.68f, 0.65f, 1.65f));
		OutArmor->SetCollisionProfileName(TEXT("NoCollision"));
		OutArmor->RegisterComponent();
		OutArmor->SetVectorParameterValueOnMaterials(GameModeTintParameter, FVector(GuardPurple));
	}
	return NewGuard;
}

AStaticMeshActor* AScapegoatGameMode::SpawnShape(UStaticMesh* Mesh, const FVector& Location,
	const FVector& Scale, const FLinearColor& Color, bool bPhysics, const FRotator& Rotation)
{
	AStaticMeshActor* Shape = GetWorld()->SpawnActor<AStaticMeshActor>(Location, Rotation);
	if (!Shape)
	{
		return nullptr;
	}

	UStaticMeshComponent* Component = Shape->GetStaticMeshComponent();
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetStaticMesh(Mesh);
	Component->SetMaterial(0, ShapeMaterial);
	Shape->SetActorScale3D(Scale);
	Component->SetCollisionProfileName(bPhysics ? TEXT("PhysicsActor") : TEXT("NoCollision"));
	Component->SetSimulatePhysics(bPhysics);
	if (UMaterialInstanceDynamic* Material = Component->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
	return Shape;
}

void AScapegoatGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateVisualImpacts(GetWorld()->GetTimeSeconds());
	if (RoundState == EScapegoatRound::Playing && GetTimeRemaining() <= 0.f)
	{
		FinishRound(EScapegoatRound::Victory);
	}
	UpdateGoatHeadbutt();
	if (RoundState == EScapegoatRound::Playing)
	{
		UpdateGuards();
		if (ShouldShowWeakPropHint() && IsValid(King) && King->GetDemonstrationState() == EScapegoatKingState::Telegraph)
		{
			WeakPropHintUntil += DeltaSeconds;
		}
	}
	if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds() >= FeedbackEndsAt)
	{
		Feedback.Reset();
	}
}

void AScapegoatGameMode::PlayVisualImpact(AActor& Actor, const FVector& WorldDirection, float Strength, float LaunchLift, float KnockdownSeconds)
{
	if (AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Actor); Skeletal && Skeletal->HasGuardPresentation())
	{
		if (KnockdownSeconds <= 0.f)
		{
			Skeletal->PresentLightHit();
		}
		return;
	}
	if (AScapegoatKing* Royal = Cast<AScapegoatKing>(&Actor); Royal && Royal->HasRoyalPresentation())
	{
		Royal->PresentRoyalAction(KnockdownSeconds > 0.f || LaunchLift > 0.f
			? EScapegoatKingAction::HeavyHit : EScapegoatKingAction::LightHit);
		return;
	}
	USceneComponent* Visual = Actor.FindComponentByTag<USceneComponent>(TEXT("ScapegoatImpactVisual"));
	if (!Visual || Visual == Actor.GetRootComponent() || ImpactRecoveryDuration <= 0.f
		|| (ImpactTiltDegrees <= 0.f && ImpactStumbleDistance <= 0.f))
	{
		return;
	}
	TArray<USceneComponent*> Parts;
	Visual->GetChildrenComponents(true, Parts);
	Parts.Add(Visual);
	for (const USceneComponent* Part : Parts)
	{
		const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Part);
		if (Body && Body->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			return;
		}
	}

	ClearVisualImpact(*Visual);
	const USceneComponent* Parent = Visual->GetAttachParent();
	const FTransform Frame = Parent ? Parent->GetComponentTransform() : FTransform::Identity;
	FVisualImpact& Impact = VisualImpacts.AddDefaulted_GetRef();
	Impact.Visual = Visual;
	Impact.RestPose = Visual->GetRelativeTransform();
	Impact.Direction = Frame.InverseTransformVectorNoScale(WorldDirection).GetSafeNormal2D();
	Impact.Strength = Strength;
	Impact.StartedAt = GetWorld()->GetTimeSeconds();
	Impact.Duration = ImpactRecoveryDuration;
	if (KnockdownSeconds > 0.f)
	{
		Impact.bKnockdown = true;
		Impact.Duration = KnockdownSeconds;
	}
	if (LaunchLift > 0.f && AirborneImpactSpin > 0.f)
	{
		if (ACharacter* Airborne = Cast<ACharacter>(&Actor))
		{
			Impact.AirborneActor = Airborne;
			Impact.SpinDegrees = AirborneImpactSpin;
			const float Gravity = FMath::Abs(Airborne->GetCharacterMovement()->GetGravityZ());
			Impact.Duration = FMath::Clamp(2.f * LaunchLift / FMath::Max(Gravity, 1.f), 0.42f, 1.4f);
		}
	}
}

void AScapegoatGameMode::ClearVisualImpact(USceneComponent& Visual)
{
	const int32 Index = VisualImpacts.IndexOfByPredicate([&Visual](const FVisualImpact& Impact) { return Impact.Visual.Get() == &Visual; });
	if (Index != INDEX_NONE)
	{
		Visual.SetRelativeTransform(VisualImpacts[Index].RestPose);
		VisualImpacts.RemoveAtSwap(Index);
	}
}

void AScapegoatGameMode::UpdateVisualImpacts(double Now)
{
	for (int32 Index = VisualImpacts.Num() - 1; Index >= 0; --Index)
	{
		FVisualImpact& Impact = VisualImpacts[Index];
		USceneComponent* Visual = Impact.Visual.Get();
		const double Age = Now - Impact.StartedAt;
		const float Phase = static_cast<float>(Age / Impact.Duration);
		if (!Visual || Phase >= 1.f)
		{
			if (Visual)
			{
				Visual->SetRelativeTransform(Impact.RestPose);
			}
			VisualImpacts.RemoveAtSwap(Index);
			continue;
		}

		if (Impact.bKnockdown)
		{
			const float Lean = FMath::SmoothStep(0.f, 0.26f, Phase) * (1.f - FMath::SmoothStep(0.61f, 1.f, Phase));
			const FVector Axis = FVector::CrossProduct(FVector::UpVector, Impact.Direction);
			FTransform Pose = Impact.RestPose;
			Pose.SetRotation(FQuat(Axis, FMath::DegreesToRadians(82.f * Lean)) * Impact.RestPose.GetRotation());
			Pose.AddToTranslation(Impact.Direction * (10.f * Lean) - FVector(0.f, 0.f, 44.f * Lean));
			Visual->SetRelativeTransform(Pose);
			continue;
		}

		if (const ACharacter* Airborne = Impact.AirborneActor.Get(); Airborne && Impact.SpinDegrees > 0.f)
		{
			if (Impact.LandedAt < 0.0 && Age > 0.085 && Airborne->GetCharacterMovement()->IsMovingOnGround())
			{
				Impact.LandedAt = Now;
				Impact.LandingPose = Visual->GetRelativeTransform();
			}
			FTransform Pose = Impact.RestPose;
			if (Impact.LandedAt >= 0.0)
			{
				const float Settle = static_cast<float>(FMath::Clamp((Now - Impact.LandedAt) / 0.14, 0.0, 1.0));
				Pose.Blend(Impact.LandingPose, Impact.RestPose, Settle);
			}
			else
			{
				const double Rotation = Impact.SpinDegrees >= 359.f
					? 360.f * FMath::SmoothStep(0.f, 1.f, Phase)
					: Impact.SpinDegrees * FMath::Sin(PI * Phase);
				const FVector Axis = FVector::CrossProduct(FVector::UpVector, Impact.Direction);
				Pose.SetRotation(FQuat(Axis, FMath::DegreesToRadians(Rotation)) * Impact.RestPose.GetRotation());
			}
			Visual->SetRelativeTransform(Pose);
			continue;
		}

		const float Lean = FMath::Min(1.0, FMath::Sin(PI * Phase) * (1.0 - Phase) * 2.0);
		const float Rebound = FMath::Sin(Phase * 3.f * PI) * (1.f - Phase) * 0.24f;
		const float Angle = ImpactTiltDegrees * Impact.Strength * FMath::Clamp(Lean + Rebound, -0.2f, 1.f);
		const FQuat Tilt = FRotator(-Impact.Direction.X * Angle, 0.f, Impact.Direction.Y * Angle).Quaternion();
		FTransform Pose = Impact.RestPose;
		Pose.SetRotation(Tilt * Impact.RestPose.GetRotation());
		Pose.AddToTranslation(Impact.Direction * (ImpactStumbleDistance * Impact.Strength * Lean)
			- FVector(0.f, 0.f, 3.f * Impact.Strength * Lean));
		Visual->SetRelativeTransform(Pose);
	}
}

bool AScapegoatGameMode::IsGuardWindingUp(const ACharacter& Attacker) const
{
	return &Attacker == Guard && IsGuardDemonstration() && IsValid(King)
		&& King->GetDemonstrationState() == EScapegoatKingState::Telegraph;
}

void AScapegoatGameMode::UpdateGuards()
{
	if (IsValid(Guard) && !IsGuardWindingUp(*Guard))
	{
		const FVector ToPost = GuardPost - Guard->GetActorLocation();
		if (ToPost.SizeSquared2D() > FMath::Square(26.f))
		{
			Guard->AddMovementInput(ToPost.GetSafeNormal2D());
		}
	}
}

bool AScapegoatGameMode::TryInterruptGuard(ACharacter& Attacker)
{
	return &Attacker == Guard && King->TryInterrupt(true);
}

float AScapegoatGameMode::GetTimeRemaining() const
{
	return RoundState == EScapegoatRound::Playing
		? FMath::Max(0.f, static_cast<float>(RoundEndsAt - GetWorld()->GetTimeSeconds()))
		: FinalTimeRemaining;
}

float AScapegoatGameMode::GetHealthFraction() const
{
	return IsValid(Goat) ? FMath::Clamp(Goat->GetScapegoatHealth() / StartingHealth, 0.f, 1.f) : 0.f;
}

EScapegoatGoatCondition AScapegoatGameMode::GetGoatCondition() const
{
	const float Health = GetHealthFraction();
	return Health > 0.66f ? EScapegoatGoatCondition::Healthy
		: Health > 0.33f ? EScapegoatGoatCondition::Bruised : EScapegoatGoatCondition::Critical;
}

bool AScapegoatGameMode::CanHeadbutt() const
{
	return RoundState == EScapegoatRound::Playing && IsValid(Goat)
		&& !Goat->IsGoatcatcherStunned() && GetTimeRemaining() > 0.f && GetWorld()->GetTimeSeconds() >= NextHeadbuttAt;
}

float AScapegoatGameMode::GetImpactFlash() const
{
	return FMath::Clamp(1.f - static_cast<float>(GetWorld()->GetTimeSeconds() - LastImpactAt) / ImpactFlashDuration, 0.f, 1.f);
}

bool AScapegoatGameMode::GetBondVisual(float& Progress, FLinearColor& Color) const
{
	const double Elapsed = GetWorld()->GetTimeSeconds() - LastBondTransferAt;
	if (LastBondTransferAt < 0.0 || Elapsed >= BondVisualDuration)
	{
		return false;
	}
	Progress = static_cast<float>(Elapsed) / BondVisualDuration;
	Color = BondColor;
	return true;
}

bool AScapegoatGameMode::FindFocusedHeadbutt(const FVector& Origin, const FVector& Start, const FVector& End,
	const FVector& Forward, FHitResult& Focus) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatFocusedHeadbutt), false, Goat);
	FCollisionObjectQueryParams Targets(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	TArray<FHitResult> Candidates;
	GetWorld()->SweepMultiByObjectType(Candidates, Start, End,
		FQuat::Identity, Targets, FCollisionShape::MakeSphere(HeadbuttRadius), Query);

	FCollisionObjectQueryParams Blockers = Targets;
	Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
	Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);
	double BestScore = TNumericLimits<double>::Max();
	bool bFound = false;
	for (const FHitResult& Hit : Candidates)
	{
		AActor* Actor = Hit.GetActor();
		const UPrimitiveComponent* Component = Hit.GetComponent();
		const ACharacter* Character = Cast<ACharacter>(Actor);
		if (!IsValid(Actor) || !Component || (!Character && !Component->IsSimulatingPhysics(Hit.BoneName)))
		{
			continue;
		}
		const FVector Point = Character ? Character->GetActorLocation() : Component->GetComponentLocation();
		const FVector Delta = Point - Origin;
		const double Along = FVector::DotProduct(Delta, Forward);
		const double Across = FMath::Abs(FVector::DotProduct(Delta, FVector::CrossProduct(FVector::UpVector, Forward)));
		const double Score = Along + Across * 2.45;
		if (Along <= 0.0 || FVector::DotProduct(Delta.GetSafeNormal2D(), Forward) < 0.74 || Score >= BestScore)
		{
			continue;
		}
		FCollisionQueryParams Sight = Query;
		Sight.AddIgnoredActor(Actor);
		if (!GetWorld()->LineTraceTestByObjectType(Origin, Point, Blockers, Sight))
		{
			BestScore = Score;
			Focus = Hit;
			bFound = true;
		}
	}
	return bFound;
}

const AActor* AScapegoatGameMode::GetHeadbuttFocus() const
{
	if (!bFocusedHeadbutt || !CanHeadbutt() || !Goat->GetController()
		|| (bAirSlamEnabled && Goat->GetCharacterMovement()->IsFalling()))
	{
		return nullptr;
	}
	const FVector Origin = Goat->GetActorLocation() - FVector(0.f, 0.f, 28.f);
	const FRotator Aim(0.f, Goat->GetControlRotation().Yaw, 0.f);
	if (bRequestedGoatPresentation && Goat->GetMesh()->DoesSocketExist(TEXT("contact_horn_l")))
	{
		return FindGoatHeadbuttFocus(Aim);
	}
	const FVector Forward = Aim.Vector();
	FVector Horn;
	const bool bHorns = Goat->TryGetHornOrigin(Aim, Horn);
	const FVector Start = bHorns ? Horn : Origin + Forward * 24.f;
	const FVector End = (bHorns ? FVector(Origin.X, Origin.Y, Horn.Z) : Origin) + Forward * HeadbuttRange;
	FHitResult Hit;
	return FindFocusedHeadbutt(bHorns ? Horn : Origin, Start, End, Forward, Hit) ? Hit.GetActor() : nullptr;
}

void AScapegoatGameMode::TryHeadbutt()
{
	if (!CanHeadbutt() || !Goat->GetController())
	{
		return;
	}

	if (TryHandleAirSlamInput())
	{
		return;
	}
	NextHeadbuttAt = GetWorld()->GetTimeSeconds() + HeadbuttCooldown;
	const FRotator Aim(0.f, Goat->GetControlRotation().Yaw, 0.f);
	const FVector ApproachVelocity = Goat->GetVelocity();
	if (StartGoatHeadbutt(Aim, ApproachVelocity))
	{
		return;
	}
	const FVector Forward = Aim.Vector();
	const FVector Origin = Goat->GetActorLocation() - FVector(0.f, 0.f, 28.f);
	FVector Horn;
	const bool bHorns = Goat->TryGetHornOrigin(Aim, Horn);
	const FVector End = (bHorns ? FVector(Origin.X, Origin.Y, Horn.Z) : Origin) + Forward * HeadbuttRange;
	if (bHorns)
	{
		Goat->SetActorRotation(Aim);
	}
	UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Headbutt);
	TArray<FHitResult> Hits;
	if (bFocusedHeadbutt)
	{
		FHitResult Focus;
		if (FindFocusedHeadbutt(bHorns ? Horn : Origin, bHorns ? Horn : Origin + Forward * 24.f, End, Forward, Focus))
		{
			Hits.Add(Focus);
		}
	}
	UCharacterMovementComponent* Movement = Goat->GetCharacterMovement();
	if (UsesSpatialDemonstrations() && Movement->IsMovingOnGround() && HeadbuttLungeDistance > 0.f)
	{
		const float Distance = FMath::Min(HeadbuttLungeDistance, 90.f);
		Movement->MoveUpdatedComponent(Forward * Distance, Goat->GetActorQuat(), true);
	}
	// One hit sweep from the committed attack origin keeps the same reach and per-target hit limit.
	const FVector Start = bHorns ? Horn : Origin + Forward * 34.f;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatHeadbutt), false, Goat);
	FCollisionObjectQueryParams Targets;
	Targets.AddObjectTypesToQuery(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	if (!bFocusedHeadbutt)
	{
		GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Targets,
			FCollisionShape::MakeSphere(HeadbuttRadius), Query);
	}
	ResolveHeadbutt(Hits, Origin, Forward, ApproachVelocity, false);
}

void AScapegoatGameMode::ApplyPropHeadbuttImpulse(UPrimitiveComponent& Body, const FVector& Impulse, FName Bone)
{
	Body.AddImpulse(Impulse, Bone, true);
}

void AScapegoatGameMode::ResolveHeadbutt(const TArray<FHitResult>& Hits, const FVector& Origin,
	const FVector& Forward, const FVector& ApproachVelocity, bool bPhysicalContact)
{
	const bool bSpatial = UsesSpatialDemonstrations();
	const float ForwardSpeed = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(ApproachVelocity, Forward)));
	const float Momentum = bSpatial ? FMath::Clamp(ForwardSpeed / FMath::Max(FullMomentumSpeed, 1.f), 0.f, 1.f) : 0.f;
	const float ForceAlpha = SprintImpactLift > 0.f ? FMath::Square(Momentum) : Momentum;
	const float CharacterSpeed = FMath::Lerp(CharacterKnockback, FMath::Max(CharacterKnockback, MaxMomentumKnockback), ForceAlpha);
	const float PropSpeed = FMath::Lerp(PropImpulseStrength, FMath::Max(PropImpulseStrength, MaxMomentumPropImpulse), ForceAlpha);
	const bool bFastApproach = bSpatial && Momentum >= StrongImpactThreshold;
	const bool bPowered = bFastApproach && SprintImpactLift > 0.f;
	const float Lift = bPowered ? FMath::Lerp(205.f, SprintImpactLift, ForceAlpha) : 205.f;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatHeadbuttSight), false, Goat);
	FCollisionObjectQueryParams WorldGeometry(ECC_WorldStatic);
	WorldGeometry.AddObjectTypesToQuery(ECC_WorldDynamic);
	TSet<AActor*> HitActors;
	TArray<FScapegoatHeadbuttImpact, TInlineAllocator<4>> Impacts;
	bool bKingLaunched = false;
	bool bStrongKingHit = false;
	const bool bKingWasWarning = King->GetDemonstrationState() == EScapegoatKingState::Telegraph;
	bool bGuardInterrupted = false;
	bool bGuardLaunched = false;
	bool bKingHit = false;
	bool bPropHit = false;
	bool bArmorImpact = false;
	bool bKingGrunted = false;
	bool bInteractionHit = false;
	bool bStrongImpact = false;
	bool bReportedFocusedCharacter = false;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		UPrimitiveComponent* Component = Hit.GetComponent();
		if (!IsValid(Target) || !Component || HitActors.Contains(Target))
		{
			continue;
		}

		ACharacter* Character = Cast<ACharacter>(Target);
		const FVector TargetLocation = Character ? Target->GetActorLocation() : Component->GetComponentLocation();
		if (!bPhysicalContact && (FVector::DotProduct(TargetLocation - Origin, Forward) <= 0.f
			|| GetWorld()->LineTraceTestByObjectType(Origin, TargetLocation, WorldGeometry, Query)))
		{
			continue;
		}

		const FVector Toward = (TargetLocation - Origin).GetSafeNormal2D();
		const FVector Direction = bSpatial
			? FMath::Lerp(Forward, Toward, ImpactDirectionBlend).GetSafeNormal()
			: Forward;
		const float Alignment = FVector::DotProduct(Toward, Forward);
		float ClosingSpeed = 0.f;
		if (bFocusedHeadbutt)
		{
			const FVector TargetVelocity = Character ? Character->GetVelocity() : Component->GetPhysicsLinearVelocity(Hit.BoneName);
			ClosingSpeed = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(ApproachVelocity - TargetVelocity, Toward)));
		}
		bool bFullImpact = false;
		const bool bGuardHit = Character && Character->ActorHasTag(TEXT("ScapegoatGuard"));
		if (bGuardHit)
		{
			InterruptGoatcatcher(*Character, TEXT("headbutt"));
		}
		const bool bFocusedCharacter = bFocusedHeadbutt && Character && !(Character == King.Get() && DrivesKingForSequence());
		if (TryHeadbuttInteraction(*Target))
		{
			bInteractionHit = true;
		}
		else if (bFocusedCharacter)
		{
			bReportedFocusedCharacter = true;
			bKingHit = Character == King.Get();
			bFullImpact = ResolveFocusedCharacterHit(*Character, Direction, ClosingSpeed, Alignment, bFastApproach, bGuardInterrupted);
			bKingLaunched = bKingHit && bFullImpact;
		}
		else if (Character)
		{
			const FVector Knockback = Direction * CharacterSpeed + FVector(0.f, 0.f, Lift);
			if (Character == King.Get())
			{
				bKingHit = true;
				bKingLaunched = bPowered ? King->ApplyPhysicalImpact(Knockback) : King->ReceiveHeadbutt(Knockback);
				bFullImpact = bKingLaunched;
			}
			else if (bGuardHit)
			{
				if (TryInterruptGuard(*Character))
				{
					bGuardInterrupted = true;
					bFullImpact = true;
					Character->LaunchCharacter(Knockback, true, true);
				}
				else if (bPowered && TryLaunchGuard(*Character, Knockback))
				{
					bGuardLaunched = true;
					bFullImpact = true;
				}
				else
				{
					Character->GetCharacterMovement()->AddImpulse(Direction * (CharacterSpeed * GuardFreeShoveScale), true);
				}
			}
			else
			{
				bFullImpact = true;
				Character->LaunchCharacter(Knockback, true, true);
			}
		}
		else if (Component->IsSimulatingPhysics(Hit.BoneName))
		{
			const float Weight = Target->ActorHasTag(TEXT("ScapegoatTable")) ? 0.6f : 1.f;
			const float AimQuality = FMath::GetMappedRangeValueClamped(FVector2f(0.74f, 1.f), FVector2f(0.45f, 1.f), Alignment);
			const float FocusedSpeed = FMath::Lerp(PropImpulseStrength, MaxMomentumPropImpulse,
				FMath::Clamp(ClosingSpeed * AimQuality / FullMomentumSpeed, 0.f, 1.f)) * AimQuality;
			const float LaunchSpeed = bFocusedHeadbutt ? FocusedSpeed : PropSpeed;
			const FVector Impulse = (Direction + FVector(0.f, 0.f, PropImpulseLift)).GetSafeNormal() * (LaunchSpeed * Weight);
			ApplyPropHeadbuttImpulse(*Component, Impulse, Hit.BoneName);
			if (bSpatial && !bHasStrongPropLaunch)
			{
				bHasStrongPropLaunch = bFastApproach;
				if (!bFastApproach)
				{
					WeakPropHintUntil = GetWorld()->GetTimeSeconds() + 2.5;
				}
			}
			bPropHit = true;
			bFullImpact = true;
		}
		else
		{
			continue;
		}
		HitActors.Add(Target);
		const bool bStrongHit = bFocusedCharacter ? bFullImpact : bFastApproach && (bFullImpact || bGuardHit);
		PresentBurst(bStrongHit ? EScapegoatBurst::Heavy : EScapegoatBurst::Light,
			Hit.ImpactPoint + Hit.ImpactNormal * 4., Direction, bGuardHit);
		bStrongKingHit |= bStrongHit && Character == King.Get();
		if (bGuardHit && !bArmorImpact)
		{
			bArmorImpact = RoundAudio->PlayPhysicalEffect(EScapegoatCue::ArmorImpact, Hit.ImpactPoint,
				bStrongHit ? .89f : .52f, bStrongHit ? .94f : 1.09f);
			if (!bFocusedCharacter && (bGuardInterrupted || bStrongHit))
			{
				RoundAudio->PlayPhysicalEffect(EScapegoatCue::GuardSurprise, Hit.ImpactPoint, .48f);
			}
		}
		else if (bKingHit && Character == King.Get() && bFullImpact)
		{
			bKingGrunted = RoundAudio->PlayPhysicalEffect(EScapegoatCue::KingGrunt, Hit.ImpactPoint, .66f);
		}
		if (!bFocusedCharacter && bStrongHit && Character && (Character == King.Get() || bGuardHit))
		{
			PlayVisualImpact(*Character, Direction, bFullImpact ? 1.f : 0.72f, bPowered && bFullImpact ? Lift : 0.f);
		}
		bStrongImpact |= bStrongHit;
		if (OnHeadbuttImpact.IsBound())
		{
			FScapegoatHeadbuttImpact& Impact = Impacts.AddDefaulted_GetRef();
			Impact.Attacker = Goat;
			Impact.Target = Target;
			Impact.Point = Hit.ImpactPoint;
			Impact.Direction = Direction;
			Impact.ForwardSpeed = ForwardSpeed;
			Impact.bStrong = bStrongHit;
		}
	}

	if (HitActors.IsEmpty())
	{
		return;
	}

	LastImpactAt = GetWorld()->GetTimeSeconds();
	bLastImpactStrong = bStrongImpact;
	if (!bArmorImpact)
	{
		RoundAudio->PlayEffect(EScapegoatCue::Headbutt, bStrongImpact ? 1.12f : 0.83f,
			bStrongImpact ? StrongImpactPitch : 1.07f);
	}
	if (bPropHit)
	{
		RoundAudio->PlayEffect(EScapegoatCue::PropCrash, 0.85f);
	}
	if (bKingLaunched && !bKingGrunted)
	{
		RoundAudio->PlayEffect(EScapegoatCue::KingImpact, bStrongKingHit ? .90f : .65f,
			bStrongKingHit ? .92f : 1.05f);
	}
	if ((!bReportedFocusedCharacter && bKingLaunched && bKingWasWarning) || bGuardInterrupted)
	{
		RoundAudio->PlayInterruption(bGuardInterrupted);
	}
	if (ImpactShake)
	{
		ImpactShake->Play(ImpactShakeDegrees * (bStrongImpact ? StrongImpactShakeScale : 1.f), ImpactShakeDuration);
	}

	const FLinearColor ImpactColor = bStrongImpact ? FLinearColor(1.f, 0.67f, 0.21f) : Cyan;
	if (!bReportedFocusedCharacter)
	{
		if (bGuardInterrupted)
		{
			ShowFeedback(TEXT("GUARD INTERRUPTED"), ImpactColor);
			UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT headbutt intercepted the guard"));
		}
		else if (bKingLaunched && bSpatial)
		{
			ShowFeedback(bPowered ? TEXT("KING LAUNCHED!") : bStrongImpact ? TEXT("RUNNING HEADBUTT!  KING SHOVED") : TEXT("KING SHOVED"), ImpactColor);
		}
		else if (bGuardLaunched)
		{
			ShowFeedback(TEXT("GUARD LAUNCHED!"), ImpactColor);
		}
		else if (bKingLaunched)
		{
			ShowFeedback(TEXT("DEMONSTRATION INTERRUPTED"), Cyan);
			UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT headbutt interrupted the king"));
		}
		else if (bKingHit && King->IsStaggerResistant())
		{
			ShowFeedback(TEXT("CLONK!  THE KING IS BRACED"), Cyan);
		}
		else if (!bSpatial && bKingHit && IsGuardDemonstration()
			&& King->GetDemonstrationState() == EScapegoatKingState::Telegraph)
		{
			ShowFeedback(TEXT("CLONK!  HEADBUTT THE GUARD"), Cyan);
		}
		else if (!bInteractionHit)
		{
			ShowFeedback(bStrongImpact ? TEXT("RUNNING HEADBUTT!") : TEXT("HEADBUTT LANDED"), ImpactColor);
		}
	}
	if (bKingHit)
	{
		if (bSpatial && !DrivesKingForSequence())
		{
			RoundAudio->NoteKingHeadbutt(!bKingLaunched && King->IsStaggerResistant());
		}
		OnKingHeadbutted(bKingLaunched);
	}
	for (const FScapegoatHeadbuttImpact& Impact : Impacts)
	{
		OnHeadbuttImpact.Broadcast(Impact);
	}
}

bool AScapegoatGameMode::ShouldShowWeakPropHint() const
{
	return !bHasStrongPropLaunch && GetWorld()->GetTimeSeconds() < WeakPropHintUntil;
}

void AScapegoatGameMode::TryBleat()
{
	const bool bRecentBondHit = LastBondTransferAt >= 0.0 && GetWorld()->GetTimeSeconds() - LastBondTransferAt <= 2.4;
	if (RoundState == EScapegoatRound::Playing && IsValid(Goat) && !Goat->IsGoatcatcherStunned() && RoundAudio->TryBleat(1.f, bRecentBondHit))
	{
		UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Bleat);
		if (!OnManualBleat() && Feedback.IsEmpty())
		{
			ShowFeedback(TEXT("BLEAT!"), Cyan);
		}
		OnGoatBleat.Broadcast(Goat);
	}
}

FVector AScapegoatGameMode::GetHazardLocation() const
{
	return Hazards[ActiveHazard]->GetActorLocation();
}

const TCHAR* AScapegoatGameMode::GetHazardName() const
{
	return ActiveHazard == 0 ? TEXT("Royal Shock Test") : TEXT("Royal Furnace");
}

void AScapegoatGameMode::FireHazard(AScapegoatKing& Target)
{
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT executed %s"), GetHazardName());
	UGameplayStatics::ApplyDamage(&Target, HazardDamage, nullptr, Hazards[ActiveHazard], nullptr);
}

void AScapegoatGameMode::AdvanceHazard()
{
	Hazards[ActiveHazard]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(GameModeTintParameter, FVector(HazardIdle));
	ActiveHazard = (ActiveHazard + 1) % Hazards.Num();
	RoundAudio->RequestVoice(EScapegoatCue::Recover);
}

void AScapegoatGameMode::OnKingPhaseChanged()
{
	const EScapegoatKingState State = King->GetDemonstrationState();
	const bool bWarning = State == EScapegoatKingState::Telegraph;
	const bool bFiring = State == EScapegoatKingState::Demonstrate;
	const FLinearColor Signal = bWarning ? FLinearColor(1.f, 0.75f, 0.035f)
		: bFiring ? FLinearColor(1.f, 0.07f, 0.02f) : HazardActive;
	Hazards[ActiveHazard]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(GameModeTintParameter, FVector(Signal));
	if (GuardArmor)
	{
		const FLinearColor GuardColor = IsGuardDemonstration() && (bWarning || bFiring)
			? FLinearColor(0.84f, 0.38f, 1.f) : GuardPurple;
		GuardArmor->SetVectorParameterValueOnMaterials(GameModeTintParameter, FVector(GuardColor));
	}
	if (bWarning && IsGuardDemonstration())
	{
		RoundAudio->RequestVoice(EScapegoatCue::Guards);
	}
}

float AScapegoatGameMode::RestoreGoatHealth(float Amount)
{
	if (RoundState != EScapegoatRound::Playing || !IsValid(Goat) || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Restored = FMath::Min(Amount, FMath::Max(0.f, StartingHealth - Goat->ScapegoatHealth));
	if (Restored > 0.f)
	{
		Goat->ScapegoatHealth += Restored;
		OnGoatHealthChanged.Broadcast(GetHealthFraction(), GetGoatCondition());
	}
	return Restored;
}

float AScapegoatGameMode::TransferKingDamage(const AScapegoatKing& Target, float Amount,
	const AController* EventInstigator, const AActor* Causer)
{
	if (RoundState != EScapegoatRound::Playing || &Target != King.Get() || !IsValid(Goat)
		|| !FMath::IsFinite(Amount) || Amount <= 0.f || Causer == Goat.Get()
		|| (EventInstigator && EventInstigator == Goat->GetController()))
	{
		return 0.f;
	}
	if (GetTimeRemaining() <= 0.f)
	{
		FinishRound(EScapegoatRound::Victory);
		return 0.f;
	}

	// One direct health mutation per king damage event. The goat emits no damage event.
	const float Actual = FMath::Min(Amount, Goat->ScapegoatHealth);
	if (Actual <= 0.f)
	{
		return 0.f;
	}
	Goat->ScapegoatHealth -= Actual;
	FVector RecoilDirection = (Goat->GetActorLocation() - Target.GetActorLocation()).GetSafeNormal2D();
	if (RecoilDirection.IsNearlyZero())
	{
		RecoilDirection = -Goat->GetActorForwardVector();
	}
	ApplyBondRecoil(RecoilDirection);
	UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Damage);
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT bond transferred %.0f; goat health %.0f"), Actual, Goat->ScapegoatHealth);
	LastBondTransferAt = GetWorld()->GetTimeSeconds();
	LastBondDamage = Actual;
	PresentBondVfx();
	RoundAudio->PlayEffect(EScapegoatCue::BondTransfer, 0.95f);
	const float PainPitch = FMath::GetMappedRangeValueClamped(FVector2f(0.f, 1.f), FVector2f(.96f, 1.04f), GetHealthFraction());
	RoundAudio->PlayEffect(EScapegoatCue::GoatPain, 0.72f, PainPitch);
	RoundAudio->RequestBondVoice();
	RoundAudio->ReactToBondDamage(Actual, Goat->ScapegoatHealth <= 0.f);
	ShowFeedback(FString::Printf(TEXT("BOND DAMAGE  -%.0f HP"), Actual), BondColor);
	if (Goat->ScapegoatHealth <= 0.f)
	{
		FinishRound(EScapegoatRound::Defeat);
	}
	OnBondRecoil.Broadcast(King, Goat, Actual, RecoilDirection);
	OnGoatHealthChanged.Broadcast(GetHealthFraction(), GetGoatCondition());
	return Actual;
}

void AScapegoatGameMode::FinishRound(EScapegoatRound Result)
{
	if (RoundState != EScapegoatRound::Playing)
	{
		return;
	}
	FinalTimeRemaining = GetTimeRemaining();
	RoundState = Result;
	if (IsValid(Goat))
	{
		Goat->StopSprint();
	}
	if (IsValid(King))
	{
		King->GetCharacterMovement()->StopMovementImmediately();
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT %s"), Result == EScapegoatRound::Victory ? TEXT("victory") : TEXT("defeat"));
	RoundAudio->FadeFestivalMusic(Result == EScapegoatRound::Victory);
	if (Result == EScapegoatRound::Victory)
	{
		RoundAudio->RequestVoice(EScapegoatCue::Victory);
	}
}

void AScapegoatGameMode::ShowFeedback(const FString& Message, const FLinearColor& Color)
{
	Feedback = Message;
	FeedbackColor = Color;
	FeedbackEndsAt = GetWorld()->GetTimeSeconds() + FeedbackDuration;
}

double AScapegoatGameMode::GetFeedbackAge() const
{
	return GetWorld()->GetTimeSeconds() - (FeedbackEndsAt - FeedbackDuration);
}

void AScapegoatGameMode::PresentBondVfx()
{
	bWorldBondEffect = FestivalVfx->PlayBond(King->GetActorLocation() + FVector(0, 0, 48),
		Goat->GetActorLocation() + FVector(0, 0, 24), BondColor);
}

bool AScapegoatGameMode::PlayFestivalVfx(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier)
{
	return FestivalVfx->Play(Effect, Origin, SizeMultiplier);
}

void AScapegoatGameMode::StopFestivalVfx()
{
	FestivalVfx->Stop();
	bWorldBondEffect = false;
}

void AScapegoatGameMode::PresentBurst(EScapegoatBurst Kind, const FVector& Origin, const FVector& Direction, bool bArmor)
{
	if (RoundState != EScapegoatRound::Playing)
	{
		return;
	}
	constexpr int32 MaxBursts = 12;
	if (FeedbackBursts.Num() == MaxBursts)
	{
		FeedbackBursts.RemoveAt(0, 1, EAllowShrinking::No);
	}
	EScapegoatVfx Effect = EScapegoatVfx::LightImpact;
	switch (Kind)
	{
	case EScapegoatBurst::Heavy:
		Effect = EScapegoatVfx::HeavyImpact;
		break;
	case EScapegoatBurst::Chain:
		Effect = EScapegoatVfx::ChainImpact;
		break;
	case EScapegoatBurst::Slam:
		Effect = EScapegoatVfx::SlamDust;
		break;
	case EScapegoatBurst::RoyalGas:
		Effect = EScapegoatVfx::RoyalGas;
		break;
	case EScapegoatBurst::Fall:
		Effect = EScapegoatVfx::GroundDust;
		break;
	case EScapegoatBurst::Fire:
		Effect = EScapegoatVfx::FireSmoke;
		break;
	case EScapegoatBurst::Quench:
		PlayFestivalVfx(EScapegoatVfx::WaterSplash, Origin);
		Effect = EScapegoatVfx::ExtinguishSteam;
		break;
	case EScapegoatBurst::Light:
		break;
	}
	const AScapegoatCourtyard* Courtyard = Cast<AScapegoatCourtyard>(this);
	const bool bComedyAccent = Courtyard && Courtyard->UsesComedyPhysics()
		&& (Kind == EScapegoatBurst::Heavy || Kind == EScapegoatBurst::Chain || Kind == EScapegoatBurst::Fall);
	const float Scale = bComedyAccent ? (Kind == EScapegoatBurst::Fall ? 1.28f : 1.08f) : 1.f;
	const bool bWorldEffect = FestivalVfx->Play(Effect, Origin, Scale,
		Kind == EScapegoatBurst::RoyalGas ? Direction.Rotation() : FRotator::ZeroRotator);
	if (bArmor)
	{
		PlayFestivalVfx(EScapegoatVfx::ArmorSparks, Origin);
	}
	FeedbackBursts.Add({Origin, Direction.GetSafeNormal2D(), GetWorld()->GetTimeSeconds(), Kind, bWorldEffect});
}

void AScapegoatGameMode::PresentGroundImpact(const AActor& Character, const FVector& BodyPoint)
{
	if (RoundState != EScapegoatRound::Playing)
	{
		return;
	}
	FHitResult Floor;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatFallDust), false, &Character);
	if (GetWorld()->LineTraceSingleByObjectType(Floor, BodyPoint + FVector(0, 0, 20), BodyPoint - FVector(0, 0, 180),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) && Floor.ImpactNormal.Z > .65)
	{
		PresentBurst(EScapegoatBurst::Fall, Floor.ImpactPoint + FVector(0, 0, 3));
		if (&Character == King.Get())
		{
			RoundAudio->PlayFestivalEffect(EScapegoatCue::KingFall, .78f);
		}
		else if (Character.ActorHasTag(TEXT("ScapegoatGuard")))
		{
			RoundAudio->PlayPhysicalEffect(EScapegoatCue::ArmorFall, Floor.ImpactPoint, .74f);
		}
	}
}

void AScapegoatGameMode::PresentSpearLanding(const FVector& Point)
{
	if (RoundState == EScapegoatRound::Playing)
	{
		PlayFestivalVfx(EScapegoatVfx::ArmorSparks, Point, .64f);
		RoundAudio->PlayPhysicalEffect(EScapegoatCue::SpearClatter, Point, .63f);
	}
}

bool AScapegoatGameMode::IsWoodenAudioProp(const AActor& Actor)
{
	return Actor.ActorHasTag(TEXT("PracticeCrate")) || Actor.ActorHasTag(TEXT("ScapegoatTable"))
		|| Actor.ActorHasTag(TEXT("ScapegoatWoodenProp"));
}

void AScapegoatGameMode::RestartRound()
{
	FString ArenaOptions = GetArenaOptions();
	if (bRequestedGoatPresentation)
	{
		ArenaOptions += TEXT("?SG21");
	}
	if (bRequestedKingPresentation)
	{
		ArenaOptions += TEXT("?SG22");
	}
	TravelFromRound(GetArenaMap(), ArenaOptions);
}

void AScapegoatGameMode::PresentKingVoice(EScapegoatCue Cue)
{
	if (!IsValid(King) || !King->HasRoyalPresentation())
	{
		return;
	}
	switch (Cue)
	{
	case EScapegoatCue::Intro:
	case EScapegoatCue::Guards:
	case EScapegoatCue::FinalBeat:
	case EScapegoatCue::Damage:
		King->PresentRoyalAction(EScapegoatKingAction::Speech);
		break;
	case EScapegoatCue::Insult:
		King->PresentRoyalAction(EScapegoatKingAction::Angry);
		break;
	case EScapegoatCue::Victory:
		King->PresentRoyalAction(EScapegoatKingAction::Celebration);
		break;
	default:
		break;
	}
}

void AScapegoatGameMode::LeaveForMainMenu()
{
	TravelFromRound(AScapegoatMenuMode::GetMenuMap(), TEXT("game=ScapegoatMenu"));
}

void AScapegoatGameMode::TravelFromRound(FName Map, const FString& Options)
{
	if (RoundState == EScapegoatRound::Restarting)
	{
		return;
	}
	RoundState = EScapegoatRound::Restarting;
	RoundAudio->StopRound();
	StopFestivalVfx();
	LastBondTransferAt = -1.0;
	if (UGameplayStatics::IsGamePaused(this))
	{
		UGameplayStatics::SetGamePaused(this, false);
	}
	UGameplayStatics::OpenLevel(this, Map, true, Options);
}

FName AScapegoatGameMode::GetArenaMap() const
{
	return FName(ArenaMap);
}
