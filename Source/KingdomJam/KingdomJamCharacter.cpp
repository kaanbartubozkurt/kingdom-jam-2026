// Copyright Epic Games, Inc. All Rights Reserved.

#include "KingdomJamCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "KingdomJam.h"
#include "Scapegoat/ScapegoatGameMode.h"
#include "Scapegoat/ScapegoatGoatAnimation.h"
#include "Scapegoat/ScapegoatFullGame.h"
#include "Scapegoat/ScapegoatHUD.h"

namespace
{
	const FName HornContact(TEXT("horn_contact"));
}

AKingdomJamCharacter::AKingdomJamCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AKingdomJamCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AKingdomJamCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AKingdomJamCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKingdomJamCharacter::Look);
	}
	else
	{
		UE_LOG(LogKingdomJam, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}

	if (AScapegoatGameMode* Prototype = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
	{
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, Prototype, &AScapegoatGameMode::TryHeadbutt);
		PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, Prototype, &AScapegoatGameMode::RestartRound);
		PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, Prototype, &AScapegoatGameMode::TryBleat);
		if (const AScapegoatFullGame* Festival = Cast<AScapegoatFullGame>(Prototype);
			Festival && Festival->UsesPlayerExperience())
		{
			PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AKingdomJamCharacter::PauseScapegoat);
		}
		if (AScapegoatFullGame* Festival = Cast<AScapegoatFullGame>(Prototype); Festival && Festival->UsesRoyalFart())
		{
			PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, Festival, &AScapegoatFullGame::TryRoyalFart);
		}
		if (Prototype->UsesSpatialDemonstrations())
		{
			PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Pressed, this, &AKingdomJamCharacter::StartSprint);
			PlayerInputComponent->BindKey(EKeys::LeftShift, IE_Released, this, &AKingdomJamCharacter::StopSprint);
		}
	}
}

void AKingdomJamCharacter::PauseScapegoat()
{
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
	{
		if (AScapegoatHUD* HUD = Player->GetHUD<AScapegoatHUD>())
		{
			HUD->PauseFestival();
			if (Player->IsPaused())
			{
				StopSprint();
				StopJumping();
			}
		}
	}
}

void AKingdomJamCharacter::StartSprint()
{
	const AScapegoatGameMode* Prototype = GetWorld()->GetAuthGameMode<AScapegoatGameMode>();
	if (bSprinting || !Prototype || Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		return;
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	WalkSpeedBeforeSprint = Movement->MaxWalkSpeed;
	AccelerationBeforeSprint = Movement->MaxAcceleration;
	BrakingBeforeSprint = Movement->BrakingDecelerationWalking;
	Movement->MaxWalkSpeed = FMath::Max(WalkSpeedBeforeSprint, SprintSpeed);
	Movement->MaxAcceleration = SprintAcceleration;
	Movement->BrakingDecelerationWalking = SprintBraking;
	bSprinting = true;
}

void AKingdomJamCharacter::StopSprint()
{
	if (bSprinting)
	{
		UCharacterMovementComponent* Movement = GetCharacterMovement();
		Movement->MaxWalkSpeed = WalkSpeedBeforeSprint;
		Movement->MaxAcceleration = AccelerationBeforeSprint;
		Movement->BrakingDecelerationWalking = BrakingBeforeSprint;
		bSprinting = false;
	}
}

void AKingdomJamCharacter::UnPossessed()
{
	CatchStunEndsAt = 0.0;
	CatchImmunityEndsAt = 0.0;
	StopSprint();
	Super::UnPossessed();
}

bool AKingdomJamCharacter::TryApplyGoatcatcherStun()
{
	if (IsGoatcatcherImmune() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	CatchStunEndsAt = GetWorld()->GetTimeSeconds() + 1.0;
	CatchImmunityEndsAt = CatchStunEndsAt + 3.0;
	StopJumping();
	ConsumeMovementInputVector();
	GetCharacterMovement()->StopMovementImmediately();
	return true;
}

bool AKingdomJamCharacter::IsGoatcatcherStunned() const
{
	return CatchStunEndsAt > 0.0 && GetWorld()->GetTimeSeconds() < CatchStunEndsAt;
}

bool AKingdomJamCharacter::IsGoatcatcherImmune() const
{
	return CatchImmunityEndsAt > 0.0 && GetWorld()->GetTimeSeconds() < CatchImmunityEndsAt;
}

bool AKingdomJamCharacter::IsMoveInputIgnored() const
{
	return IsGoatcatcherStunned() || Super::IsMoveInputIgnored();
}

bool AKingdomJamCharacter::CanJumpInternal_Implementation() const
{
	return !IsGoatcatcherStunned() && Super::CanJumpInternal_Implementation();
}

bool AKingdomJamCharacter::EnableGoatPresentation()
{
	constexpr TCHAR MeshPath[] = TEXT("/Game/Scapegoat/Art/Characters/Goat/Rig/SK_Goat.SK_Goat");
	constexpr TCHAR AnimPath[] = TEXT("/Game/Scapegoat/Art/Characters/Goat/Animation/ABP_Goat.ABP_Goat_C");
	USkeletalMesh* GoatMesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
	UClass* AnimClass = LoadClass<UScapegoatGoatAnimation>(nullptr, AnimPath);
	if (!GoatMesh || !AnimClass)
	{
		UE_LOG(LogKingdomJam, Error, TEXT("SG-21 needs SK_Goat and ABP_Goat. Check the goat assets."));
		return false;
	}

	constexpr float CapsuleHalfHeight = 50.f;
	GetCapsuleComponent()->SetCapsuleSize(37.f, CapsuleHalfHeight);
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CharacterMesh->SetCollisionProfileName(TEXT("NoCollision"));
	CharacterMesh->SetSkeletalMeshAsset(GoatMesh);
	CharacterMesh->bComponentUseFixedSkelBounds = true;
	CharacterMesh->SetBoundsScale(1.2f);
	CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	CharacterMesh->SetRelativeLocation(FVector(0, 0, -CapsuleHalfHeight));
	// Legacy FBX imports the master's forward axis as +Y. Character movement faces +X.
	CharacterMesh->SetRelativeRotation(FRotator(0, -90.f, 0));
	CharacterMesh->SetRelativeScale3D(FVector::OneVector);
	CharacterMesh->SetAnimInstanceClass(AnimClass);
	GetCameraBoom()->TargetArmLength = 298.f;
	GetCameraBoom()->SocketOffset = FVector(0, 60.f, 61.f);
	GetCameraBoom()->TargetOffset = FVector(0, 0, 8.f);
	return true;
}

bool AKingdomJamCharacter::TryGetHornOrigin(const FRotator& AttackYaw, FVector& OutOrigin) const
{
	const USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!Cast<UScapegoatGoatAnimation>(CharacterMesh->GetAnimInstance()) || !CharacterMesh->DoesSocketExist(HornContact))
	{
		return false;
	}
	const FVector Horn = CharacterMesh->GetSocketTransform(HornContact, RTS_Actor).GetLocation();
	OutOrigin = GetActorLocation() + AttackYaw.RotateVector(Horn);
	return true;
}

void AKingdomJamCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	UScapegoatGoatAnimation::PlayFor(*this, EScapegoatGoatAction::Jump);
}

void AKingdomJamCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	UScapegoatGoatAnimation::PlayFor(*this, EScapegoatGoatAction::Land);
	if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
	{
		Mode->NotifyGoatSlamContact(*this, Hit, true);
	}
}

void AKingdomJamCharacter::MoveBlockedBy(const FHitResult& Impact)
{
	Super::MoveBlockedBy(Impact);
	if (AScapegoatGameMode* Mode = GetWorld()->GetAuthGameMode<AScapegoatGameMode>())
	{
		Mode->NotifyGoatSlamContact(*this, Impact, false);
	}
}

void AKingdomJamCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AKingdomJamCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AKingdomJamCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AKingdomJamCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AKingdomJamCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void AKingdomJamCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
