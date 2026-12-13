#pragma once

#include "Animation/AnimInstance.h"
#include "ScapegoatGoatAnimation.generated.h"

class UAnimSequence;

enum class EScapegoatGoatAction : uint8
{
	Bleat,
	Land,
	Jump,
	Headbutt,
	SlamDive,
	SlamImpact,
	Damage
};

UCLASS(Blueprintable)
class UScapegoatGoatAnimation : public UAnimInstance
{
	GENERATED_BODY()

public:
	void PlayAction(EScapegoatGoatAction Action);
	UScapegoatGoatAnimation();
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category="Goat|Locomotion")
	float GroundGait = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Goat|Locomotion")
	float StrideRate = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Goat|Actions")
	TObjectPtr<UAnimSequence> Bleat;

	UPROPERTY(EditDefaultsOnly, Category="Goat|Actions")
	TObjectPtr<UAnimSequence> Land;

	UPROPERTY(EditDefaultsOnly, Category="Goat|Actions")
	TObjectPtr<UAnimSequence> Jump;

	UPROPERTY(EditDefaultsOnly, Category="Goat|Actions")
	TObjectPtr<UAnimSequence> Headbutt;

	UPROPERTY(EditDefaultsOnly, Category="Goat|Actions")
	TObjectPtr<UAnimSequence> Damage;

	static const FName ActionSlot;
	static void PlayFor(ACharacter& Character, EScapegoatGoatAction Action);

private:
	UPROPERTY()
	TObjectPtr<UAnimSequence> SlamDive;

	UPROPERTY()
	TObjectPtr<UAnimSequence> SlamImpact;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveMontage;

	EScapegoatGoatAction ActiveAction = EScapegoatGoatAction::Bleat;
};
