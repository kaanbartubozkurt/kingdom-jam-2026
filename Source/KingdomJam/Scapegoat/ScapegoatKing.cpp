#include "ScapegoatKing.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ScapegoatGameMode.h"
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

	auto AddShape = [this](const FName Name, UStaticMesh* StaticMesh, const FVector& Offset, const FVector& Scale)
	{
		UStaticMeshComponent* Shape = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Shape->SetupAttachment(GetRootComponent());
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
	StartingTransform = GetActorTransform();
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
	if (!Prototype || Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		return;
	}

	const bool bStateElapsed = GetStateTimeRemaining() <= 0.f;
	switch (State)
	{
	case EScapegoatKingState::Approach:
	{
		const FVector ToHazard = Prototype->GetHazardLocation() - GetActorLocation();
		if (ToHazard.SizeSquared2D() <= FMath::Square(45.f) && GetCharacterMovement()->IsMovingOnGround())
		{
			GetCharacterMovement()->StopMovementImmediately();
			EnterState(EScapegoatKingState::Telegraph, TelegraphDuration);
		}
		else if (bStateElapsed)
		{
			bResetPositionOnRecovery = true;
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
		}
		else
		{
			AddMovementInput(ToHazard.GetSafeNormal2D());
		}
		break;
	}
	case EScapegoatKingState::Telegraph:
		if (bStateElapsed)
		{
			bFiredHazard = false;
			EnterState(EScapegoatKingState::Demonstrate, DemonstrationWindup);
		}
		break;
	case EScapegoatKingState::Demonstrate:
		if (bStateElapsed && !bFiredHazard)
		{
			bFiredHazard = true;
			StateEndsAt = GetWorld()->GetTimeSeconds() + DemonstrationFollowThrough;
			Prototype->FireHazard(*this);
		}
		else if (bStateElapsed)
		{
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
		}
		break;
	case EScapegoatKingState::Interrupted:
		if (bStateElapsed)
		{
			EnterState(EScapegoatKingState::Recover, RecoveryDuration);
		}
		break;
	case EScapegoatKingState::Recover:
		if (bStateElapsed)
		{
			if (bResetPositionOnRecovery)
			{
				bResetPositionOnRecovery = false;
				GetCharacterMovement()->StopMovementImmediately();
				SetActorTransform(StartingTransform, false, nullptr, ETeleportType::TeleportPhysics);
			}
			else
			{
				Prototype->AdvanceHazard();
			}
			EnterState(EScapegoatKingState::Approach, ApproachTimeout);
		}
		break;
	}
}

float AScapegoatKing::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	return CanBeDamaged() && Prototype
		? Prototype->TransferKingDamage(*this, DamageAmount, EventInstigator, DamageCauser) : 0.f;
}

bool AScapegoatKing::ReceiveHeadbutt(const FVector& LaunchVelocity)
{
	LaunchCharacter(LaunchVelocity, true, true);
	const bool bCanInterrupt = State == EScapegoatKingState::Telegraph
		|| (State == EScapegoatKingState::Demonstrate && !bFiredHazard);
	if (bCanInterrupt)
	{
		EnterState(EScapegoatKingState::Interrupted, InterruptedDuration);
	}
	return bCanInterrupt;
}

float AScapegoatKing::GetStateTimeRemaining() const
{
	return FMath::Max(0.f, static_cast<float>(StateEndsAt - GetWorld()->GetTimeSeconds()));
}

void AScapegoatKing::EnterState(EScapegoatKingState NewState, float Duration)
{
	State = NewState;
	StateEndsAt = GetWorld()->GetTimeSeconds() + Duration;
}
