#include "ScapegoatGuardAnimation.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Pawn.h"
#include "ScapegoatGuard.h"
#include "ScapegoatRagdoll.h"

const FName UScapegoatGuardAnimation::ActionSlot(TEXT("GuardAction"));
const FName UScapegoatGuardAnimation::RecoveryPoseName(TEXT("GuardRagdollRecovery"));

void UScapegoatGuardAnimation::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
}

void UScapegoatGuardAnimation::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const APawn* Pawn = TryGetPawnOwner();
	const float Speed = Pawn ? Pawn->GetVelocity().Size2D() : 0.f;
	const float Walk = FMath::GetMappedRangeValueClamped(FVector2f(5.f, 120.f), FVector2f(0.f, 1.f), Speed);
	const float Run = FMath::GetMappedRangeValueClamped(FVector2f(145.f, 330.f), FVector2f(0.f, 1.f), Speed);
	GroundGait = Walk + Run;
	// Match cadence to the blended step distance after scaling the 210 cm source mesh.
	const float CycleTime = FMath::Lerp(52.f, 36.f, Run);
	const float CycleDistance = FMath::Lerp(140.f * 52.f, 355.f * 36.f, Run) * AScapegoatGuard::SourceScale;
	StrideRate = FMath::Lerp(1.f, FMath::Clamp(Speed * CycleTime / CycleDistance, .28f, 1.65f), Walk);
	RecoveryRemaining = FMath::Max(0.f, RecoveryRemaining - DeltaSeconds);
	RecoveryPoseWeight = FMath::SmoothStep(0.f, 1.f, RecoveryRemaining / RecoveryBlendSeconds);
}

bool UScapegoatGuardAnimation::IsActionPlaying() const
{
	return ActiveMontage && Montage_IsActive(ActiveMontage);
}

void UScapegoatGuardAnimation::Present(EScapegoatGuardAction Action, float Duration)
{
	UAnimSequence* Sequence = Actions.FindRef(Action);
	if (!Sequence)
	{
		return;
	}
	const float Rate = Duration > 0.f ? Sequence->GetPlayLength() / Duration : 1.f;
	const bool bHold = Action == EScapegoatGuardAction::Windup || Action == EScapegoatGuardAction::Knockdown;
	ActiveMontage = PlaySlotAnimationAsDynamicMontage(Sequence, ActionSlot,
		Action == EScapegoatGuardAction::Attack ? .025f : .07f, .10f, Rate);
	if (ActiveMontage)
	{
		ActiveMontage->bEnableAutoBlendOut = !bHold;
		ActiveAction = Action;
	}
}

void UScapegoatGuardAnimation::EndWindup()
{
	if (ActiveAction == EScapegoatGuardAction::Windup && IsActionPlaying())
	{
		Montage_Stop(.09f, ActiveMontage);
	}
}

float UScapegoatGuardAnimation::GetGroundingWeight() const
{
	return ActiveAction == EScapegoatGuardAction::RecoveryFront || ActiveAction == EScapegoatGuardAction::RecoveryBack
		? ScapegoatRagdoll::GetGroundingWeight(*this, ActiveMontage, RecoveryPoseWeight) : 0.f;
}

void UScapegoatGuardAnimation::BeginRecovery(bool bFaceDown, bool bComedy, const FTransform* MeshWorld,
	const FVector& WorldOffset)
{
	if (MeshWorld)
	{
		ScapegoatRagdoll::CaptureGetUpPose(*this, RecoveryPoseName, *MeshWorld, WorldOffset);
		RecoveryRemaining = RecoveryBlendSeconds;
		RecoveryPoseWeight = 1.f;
	}
	Present(bFaceDown ? EScapegoatGuardAction::RecoveryFront : EScapegoatGuardAction::RecoveryBack,
		bComedy ? ComedyRecoverySeconds : RecoverySeconds);
}
