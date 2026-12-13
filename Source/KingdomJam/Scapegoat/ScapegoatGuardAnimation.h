#pragma once

#include "Animation/AnimInstance.h"
#include "ScapegoatGuardAnimation.generated.h"

class UAnimSequence;

UENUM()
enum class EScapegoatGuardAction : uint8
{
	Windup, Attack, LightHit, Knockdown, RecoveryBack, RecoveryFront
};

UCLASS(Blueprintable)
class UScapegoatGuardAnimation : public UAnimInstance
{
	GENERATED_BODY()

public:
	void Present(EScapegoatGuardAction Action, float Duration = 0.f);
	void EndWindup();
	void BeginRecovery(bool bFaceDown, bool bComedy, const FTransform* MeshWorld = nullptr,
		const FVector& WorldOffset = FVector::ZeroVector);
	float GetGroundingWeight() const;
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category="Guard|Locomotion")
	float GroundGait = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Guard|Locomotion")
	float StrideRate = 1.f;

	UPROPERTY(BlueprintReadOnly, Category="Guard|Recovery")
	float RecoveryPoseWeight = 0.f;

	UPROPERTY(EditDefaultsOnly, Category="Guard|Actions")
	TMap<EScapegoatGuardAction, TObjectPtr<UAnimSequence>> Actions;

	static const FName ActionSlot;
	static const FName RecoveryPoseName;
	static constexpr float RecoveryBlendSeconds = .44f;
	static constexpr float RecoverySeconds = .65f;
	static constexpr float ComedyRecoverySeconds = .91f;

	EScapegoatGuardAction GetActiveAction() const { return ActiveAction; }
	bool IsActionPlaying() const;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	EScapegoatGuardAction ActiveAction = EScapegoatGuardAction::Windup;
	float RecoveryRemaining = 0.f;
};
