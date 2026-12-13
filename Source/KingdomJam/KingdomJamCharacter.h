// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "KingdomJamCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class AScapegoatGameMode;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AKingdomJamCharacter : public ACharacter
{
	GENERATED_BODY()

	friend class AScapegoatGameMode;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Scapegoat", meta=(AllowPrivateAccess="true"))
	float ScapegoatHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scapegoat|Sprint", meta=(AllowPrivateAccess="true", ClampMin="0", Units="cm/s"))
	float SprintSpeed = 760.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scapegoat|Sprint", meta=(AllowPrivateAccess="true", ClampMin="0", Units="cm/s^2"))
	float SprintAcceleration = 2950.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scapegoat|Sprint", meta=(AllowPrivateAccess="true", ClampMin="0", Units="cm/s^2"))
	float SprintBraking = 2450.f;

	void StartSprint();
	void StopSprint();
	void PauseScapegoat();

	float WalkSpeedBeforeSprint = 0.f;
	float AccelerationBeforeSprint = 0.f;
	float BrakingBeforeSprint = 0.f;
	bool bSprinting = false;
	double CatchStunEndsAt = 0.0;
	double CatchImmunityEndsAt = 0.0;

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AKingdomJamCharacter();	

	float GetScapegoatHealth() const { return ScapegoatHealth; }
	bool TryApplyGoatcatcherStun();
	bool IsGoatcatcherStunned() const;
	bool IsGoatcatcherImmune() const;
	virtual bool IsMoveInputIgnored() const override;

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void MoveBlockedBy(const FHitResult& Impact) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	bool EnableGoatPresentation();
	bool TryGetHornOrigin(const FRotator& AttackYaw, FVector& OutOrigin) const;
};

