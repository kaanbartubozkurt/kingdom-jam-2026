#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScapegoatKing.generated.h"

class AScapegoatGameMode;

UENUM(BlueprintType)
enum class EScapegoatKingState : uint8
{
	Approach,
	Telegraph,
	Demonstrate,
	Interrupted,
	Recover
};

UCLASS()
class AScapegoatKing : public ACharacter
{
	GENERATED_BODY()

public:
	AScapegoatKing();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	void StartDemonstrating(AScapegoatGameMode& GameMode);
	bool ReceiveHeadbutt(const FVector& LaunchVelocity);
	float GetStateTimeRemaining() const;

	UFUNCTION(BlueprintPure, Category="Demonstration")
	EScapegoatKingState GetDemonstrationState() const { return State; }

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float ApproachTimeout = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float TelegraphDuration = 2.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float DemonstrationWindup = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float DemonstrationFollowThrough = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float InterruptedDuration = 1.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float RecoveryDuration = 2.25f;

private:
	void EnterState(EScapegoatKingState NewState, float Duration);

	UPROPERTY(Transient)
	TObjectPtr<AScapegoatGameMode> Prototype;

	EScapegoatKingState State = EScapegoatKingState::Approach;
	double StateEndsAt = 0.0;
	bool bFiredHazard = false;
	bool bResetPositionOnRecovery = false;
	FTransform StartingTransform;
};
