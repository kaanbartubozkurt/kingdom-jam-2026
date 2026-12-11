#include "ScapegoatGameMode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScapegoatHUD.h"
#include "ScapegoatKing.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr TCHAR ArenaMap[] = TEXT("/Game/ThirdPerson/Lvl_ThirdPerson");
	const FLinearColor HazardIdle(0.52f, 0.045f, 0.03f);
	const FLinearColor HazardActive(1.f, 0.22f, 0.015f);
	const FLinearColor Cyan(0.03f, 0.67f, 0.9f);
}

AScapegoatGameMode::AScapegoatGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	HUDClass = AScapegoatHUD::StaticClass();
	KingClass = AScapegoatKing::StaticClass();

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

	// This lane sits east of the template's central ramps and inside its outer wall.
	const FRotator SpawnYaw(0.f, 90.f, 0.f);
	Goat->SetActorLocationAndRotation(FVector(940.f, -555.f, 100.f), SpawnYaw, false, nullptr, ETeleportType::TeleportPhysics);
	Controller->SetControlRotation(FRotator(-7.f, SpawnYaw.Yaw, 0.f));
	Goat->ScapegoatHealth = StartingHealth;

	SpawnArena();
	if (!ensure(King && Hazards.Num() == 2 && Hazards[0] && Hazards[1]))
	{
		return;
	}

	RoundEndsAt = GetWorld()->GetTimeSeconds() + RoundDuration;
	RoundState = EScapegoatRound::Playing;
	King->StartDemonstrating(*this);
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT round started: %.0f health, %.0f seconds"), StartingHealth, RoundDuration);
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

	ACharacter* Guard = GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(),
		FVector(960.f, 650.f, 92.f), FRotator(0.f, -90.f, 0.f), Spawn);
	if (Guard)
	{
		Guard->AutoPossessAI = EAutoPossessAI::Disabled;
		UCharacterMovementComponent* GuardMovement = Guard->GetCharacterMovement();
		GuardMovement->bRunPhysicsWithNoController = true;
		GuardMovement->SetDefaultMovementMode();
		Guard->Tags.Add(TEXT("ScapegoatGuard"));
		UStaticMeshComponent* Armor = NewObject<UStaticMeshComponent>(Guard, TEXT("GuardArmor"));
		Guard->AddInstanceComponent(Armor);
		Armor->SetupAttachment(Guard->GetRootComponent());
		Armor->SetStaticMesh(CubeMesh);
		Armor->SetMaterial(0, ShapeMaterial);
		Armor->SetRelativeScale3D(FVector(0.68f, 0.65f, 1.65f));
		Armor->SetCollisionProfileName(TEXT("NoCollision"));
		Armor->RegisterComponent();
		if (UMaterialInstanceDynamic* Material = Armor->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.11f, 0.67f));
		}
	}
}

AStaticMeshActor* AScapegoatGameMode::SpawnShape(UStaticMesh* Mesh, const FVector& Location,
	const FVector& Scale, const FLinearColor& Color, bool bPhysics)
{
	AStaticMeshActor* Shape = GetWorld()->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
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
	if (RoundState == EScapegoatRound::Playing && GetTimeRemaining() <= 0.f)
	{
		FinishRound(EScapegoatRound::Victory);
	}
	if (!Feedback.IsEmpty() && GetWorld()->GetTimeSeconds() >= FeedbackEndsAt)
	{
		Feedback.Reset();
	}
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

bool AScapegoatGameMode::CanHeadbutt() const
{
	return RoundState == EScapegoatRound::Playing && IsValid(Goat)
		&& GetTimeRemaining() > 0.f && GetWorld()->GetTimeSeconds() >= NextHeadbuttAt;
}

void AScapegoatGameMode::TryHeadbutt()
{
	if (!CanHeadbutt() || !Goat->GetController())
	{
		return;
	}

	NextHeadbuttAt = GetWorld()->GetTimeSeconds() + HeadbuttCooldown;
	const FVector Forward = FRotator(0.f, Goat->GetControlRotation().Yaw, 0.f).Vector();
	const FVector Origin = Goat->GetActorLocation() - FVector(0.f, 0.f, 28.f);
	const FVector Start = Origin + Forward * 34.f;
	const FVector End = Origin + Forward * HeadbuttRange;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatHeadbutt), false, Goat);
	FCollisionObjectQueryParams Targets;
	Targets.AddObjectTypesToQuery(ECC_Pawn);
	Targets.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FCollisionObjectQueryParams WorldGeometry(ECC_WorldStatic);
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Targets,
		FCollisionShape::MakeSphere(HeadbuttRadius), Query);

	TSet<AActor*> HitActors;
	bool bInterrupted = false;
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
		if (FVector::DotProduct(TargetLocation - Origin, Forward) <= 0.f
			|| GetWorld()->LineTraceTestByObjectType(Origin, TargetLocation, WorldGeometry, Query))
		{
			continue;
		}

		if (Character)
		{
			const FVector Knockback = Forward * CharacterKnockback + FVector(0.f, 0.f, 205.f);
			if (AScapegoatKing* HitKing = Cast<AScapegoatKing>(Character))
			{
				bInterrupted |= HitKing->ReceiveHeadbutt(Knockback);
			}
			else
			{
				Character->LaunchCharacter(Knockback, true, true);
			}
		}
		else if (Component->IsSimulatingPhysics(Hit.BoneName))
		{
			const FVector Impulse = (Forward + FVector(0.f, 0.f, 0.27f)).GetSafeNormal() * PropImpulseStrength;
			Component->AddImpulse(Impulse, Hit.BoneName, true);
		}
		else
		{
			continue;
		}
		HitActors.Add(Target);
	}

	if (bInterrupted)
	{
		ShowFeedback(TEXT("DEMONSTRATION INTERRUPTED"), Cyan);
		UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT headbutt interrupted the king"));
	}
	else if (!HitActors.IsEmpty())
	{
		ShowFeedback(TEXT("HEADBUTT LANDED"), Cyan);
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
	UGameplayStatics::ApplyDamage(&Target, HazardDamage, nullptr, Hazards[ActiveHazard], nullptr);
}

void AScapegoatGameMode::AdvanceHazard()
{
	static const FName ColorParameter(TEXT("Color"));
	Hazards[ActiveHazard]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(ColorParameter, FVector(HazardIdle));
	ActiveHazard = (ActiveHazard + 1) % Hazards.Num();
	Hazards[ActiveHazard]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(ColorParameter, FVector(HazardActive));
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
	Goat->ScapegoatHealth -= Actual;
	ShowFeedback(FString::Printf(TEXT("BOND DAMAGE  -%.0f HP"), Actual), FLinearColor(1.f, 0.26f, 0.16f));
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT bond transferred %.0f; goat health %.0f"), Actual, Goat->ScapegoatHealth);
	if (Goat->ScapegoatHealth <= 0.f)
	{
		FinishRound(EScapegoatRound::Defeat);
	}
	return Actual;
}

void AScapegoatGameMode::FinishRound(EScapegoatRound Result)
{
	FinalTimeRemaining = GetTimeRemaining();
	RoundState = Result;
	if (IsValid(King))
	{
		King->GetCharacterMovement()->StopMovementImmediately();
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SCAPEGOAT %s"), Result == EScapegoatRound::Victory ? TEXT("victory") : TEXT("defeat"));
}

void AScapegoatGameMode::ShowFeedback(const FString& Message, const FLinearColor& Color)
{
	Feedback = Message;
	FeedbackColor = Color;
	FeedbackEndsAt = GetWorld()->GetTimeSeconds() + 1.8;
}

void AScapegoatGameMode::RestartRound()
{
	if (RoundState != EScapegoatRound::Restarting)
	{
		RoundState = EScapegoatRound::Restarting;
		UGameplayStatics::OpenLevel(this, FName(ArenaMap), true, TEXT("game=Scapegoat"));
	}
}
