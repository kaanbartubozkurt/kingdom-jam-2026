#include "ScapegoatGoatAnimation.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ScapegoatFullGame.h"
#include "UObject/ConstructorHelpers.h"

const FName UScapegoatGoatAnimation::ActionSlot(TEXT("GoatAction"));

UScapegoatGoatAnimation::UScapegoatGoatAnimation()
{
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Dive(
		TEXT("/Game/Scapegoat/Art/Characters/Goat/Animation/A_Goat_SlamDive.A_Goat_SlamDive"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Impact(
		TEXT("/Game/Scapegoat/Art/Characters/Goat/Animation/A_Goat_SlamImpact.A_Goat_SlamImpact"));
	SlamDive = Dive.Object;
	SlamImpact = Impact.Object;
}

void UScapegoatGoatAnimation::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
}

void UScapegoatGoatAnimation::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character)
	{
		return;
	}

	const float Speed = Character->GetVelocity().Size2D();
	const float IdleToWalk = FMath::GetMappedRangeValueClamped(FVector2f(5.f, 72.f), FVector2f(0.f, 1.f), Speed);
	const float WalkToRun = FMath::GetMappedRangeValueClamped(FVector2f(150.f, 310.f), FVector2f(0.f, 1.f), Speed);
	const float RunToSprint = FMath::GetMappedRangeValueClamped(FVector2f(525.f, 740.f), FVector2f(0.f, 1.f), Speed);
	GroundGait = IdleToWalk + WalkToRun + RunToSprint;
	const float ReferenceSpeed = FMath::Lerp(FMath::Lerp(100.f, 500.f, WalkToRun), 760.f, RunToSprint);
	float IdleRate = 1.f;
	if (!Character->GetCharacterMovement()->IsFalling())
	{
		if (const AScapegoatFullGame* Festival = GetWorld()->GetAuthGameMode<AScapegoatFullGame>();
			Festival && Festival->UsesPlayerExperience())
		{
			// Speed up the existing idle breathing. Walking, sprinting and the action slot keep their rates.
			const EScapegoatGoatCondition Condition = Festival->GetGoatCondition();
			IdleRate = Condition == EScapegoatGoatCondition::Critical ? 1.60f
				: Condition == EScapegoatGoatCondition::Bruised ? 1.25f : 1.f;
		}
	}
	StrideRate = FMath::Lerp(IdleRate, FMath::Clamp(Speed / ReferenceSpeed, 0.4f, 1.8f), IdleToWalk);

	if (ActiveAction == EScapegoatGoatAction::Jump && ActiveMontage && Montage_IsActive(ActiveMontage))
	{
		if (!Character->GetCharacterMovement()->IsFalling())
		{
			Montage_Stop(0.13f, ActiveMontage);
		}
		else if (Montage_IsPlaying(ActiveMontage)
			&& Montage_GetPosition(ActiveMontage) + DeltaSeconds >= ActiveMontage->GetPlayLength() - 0.14f)
		{
			Montage_Pause(ActiveMontage);
		}
	}
}

void UScapegoatGoatAnimation::PlayFor(ACharacter& Character, EScapegoatGoatAction Action)
{
	if (UScapegoatGoatAnimation* Animation = Cast<UScapegoatGoatAnimation>(Character.GetMesh()->GetAnimInstance()))
	{
		Animation->PlayAction(Action);
	}
}

void UScapegoatGoatAnimation::PlayAction(EScapegoatGoatAction Action)
{
	if (Action < EScapegoatGoatAction::Headbutt && Action != EScapegoatGoatAction::Land
		&& ActiveMontage && Montage_IsActive(ActiveMontage) && ActiveAction > Action)
	{
		return;
	}

	const bool bSlam = Action == EScapegoatGoatAction::SlamDive || Action == EScapegoatGoatAction::SlamImpact;
	if (ActiveMontage && Montage_IsActive(ActiveMontage)
		&& ((Action == EScapegoatGoatAction::Land && ActiveAction == EScapegoatGoatAction::SlamImpact)
			|| (bSlam && ActiveAction == EScapegoatGoatAction::Damage)))
	{
		return;
	}

	UAnimSequence* Sequence = nullptr;
	switch (Action)
	{
	case EScapegoatGoatAction::Bleat: Sequence = Bleat; break;
	case EScapegoatGoatAction::Land: Sequence = Land; break;
	case EScapegoatGoatAction::Jump: Sequence = Jump; break;
	case EScapegoatGoatAction::Headbutt: Sequence = Headbutt; break;
	case EScapegoatGoatAction::SlamDive: Sequence = SlamDive; break;
	case EScapegoatGoatAction::SlamImpact: Sequence = SlamImpact; break;
	case EScapegoatGoatAction::Damage: Sequence = Damage; break;
	}
	if (Sequence)
	{
		const bool bImmediate = bSlam || Action == EScapegoatGoatAction::Headbutt || Action == EScapegoatGoatAction::Damage;
		const float Rate = Action == EScapegoatGoatAction::Jump ? .75f : 1.f;
		ActiveMontage = PlaySlotAnimationAsDynamicMontage(Sequence, ActionSlot, bImmediate ? 0.025f : 0.065f, 0.13f, Rate);
		ActiveAction = Action;
	}
}
