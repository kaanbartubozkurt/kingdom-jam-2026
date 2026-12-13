#pragma once

#include "Animation/AnimInstance.h"
#include "ScapegoatKingAnimation.generated.h"

class UAnimSequence;

UENUM()
enum class EScapegoatKingAction : uint8
{
	Speech, Celebration, Angry, LightHit, HeavyHit, GetUpFront, GetUpBack, CatapultLaunch, CatapultLand
};

UCLASS(Blueprintable)
class UScapegoatKingAnimation : public UAnimInstance
{
	GENERATED_BODY()

public:
	void HoldCatapultPose();
	void ReleaseCatapultPose(float Duration);
	bool Present(EScapegoatKingAction Action, float Duration = 0.f);
	void BeginRecovery(EScapegoatKingAction Action, bool bComedy = false, const FTransform* MeshWorld = nullptr);
	float GetGroundingWeight() const;
	void HoldComedyKnockdown(float DownSeconds);
	void CancelRecovery();
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category="King|Locomotion")
	float GroundGait = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="King|Locomotion")
	float StrideRate = 1.f;

	UPROPERTY(BlueprintReadOnly, Category="King|Recovery")
	float RecoveryPoseWeight = 0.f;

	UPROPERTY(EditDefaultsOnly, Category="King|Actions")
	TMap<EScapegoatKingAction, TObjectPtr<UAnimSequence>> Actions;

	static const FName ActionSlot;
	static const FName RecoveryPoseName;
	static constexpr float RecoveryBlendSeconds = .31f;
	static constexpr float ComedyRecoverySeconds = 1.05f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	EScapegoatKingAction ActiveAction = EScapegoatKingAction::Speech;
	float RecoveryRemaining = 0.f;
	double ComedyGetUpAt = -1.0;
};
