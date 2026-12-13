#include "ScapegoatKingAnimation.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "ScapegoatRagdoll.h"

const FName UScapegoatKingAnimation::ActionSlot(TEXT("KingAction"));
const FName UScapegoatKingAnimation::RecoveryPoseName(TEXT("RoyalRagdollRecovery"));

void UScapegoatKingAnimation::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
}

void UScapegoatKingAnimation::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const APawn* Pawn = TryGetPawnOwner();
	const float Speed = Pawn ? Pawn->GetVelocity().Size2D() : 0.f;
	const float Walk = FMath::GetMappedRangeValueClamped(FVector2f(4.f, 95.f), FVector2f(0.f, 1.f), Speed);
	const float Run = FMath::GetMappedRangeValueClamped(FVector2f(140.f, 255.f), FVector2f(0.f, 1.f), Speed);
	GroundGait = Walk + Run;
	// Match blended distance per cycle to the duration of the two authored clips.
	const float CycleTime = FMath::Lerp(46.f, 28.f, Run) / 60.f;
	const float CycleDistance = FMath::Lerp(140.f * 46.f, 300.f * 28.f, Run) / 60.f;
	StrideRate = FMath::Lerp(1.f, FMath::Clamp(Speed * CycleTime / CycleDistance, .24f, 1.65f), Walk);
	if (RecoveryRemaining > 0.f)
	{
		RecoveryRemaining = FMath::Max(0.f, RecoveryRemaining - DeltaSeconds);
		RecoveryPoseWeight = FMath::SmoothStep(0.f, 1.f, RecoveryRemaining / RecoveryBlendSeconds);
	}
	if (ComedyGetUpAt >= 0. && ActiveAction == EScapegoatKingAction::HeavyHit && ActiveMontage && Montage_IsActive(ActiveMontage))
	{
		const ACharacter* Character = Cast<ACharacter>(Pawn);
		if (GetWorld()->GetTimeSeconds() >= ComedyGetUpAt && Character && Character->GetCharacterMovement()->IsMovingOnGround())
		{
			ComedyGetUpAt = -1.;
			BeginRecovery(EScapegoatKingAction::GetUpBack, true);
		}
		else
		{
			const float DownPose = ActiveMontage->GetPlayLength() * .49f;
			if (Montage_IsPlaying(ActiveMontage) && Montage_GetPosition(ActiveMontage) >= DownPose)
			{
				Montage_SetPosition(ActiveMontage, DownPose);
				Montage_Pause(ActiveMontage);
			}
		}
	}
}

void UScapegoatKingAnimation::HoldCatapultPose()
{
	Present(EScapegoatKingAction::CatapultLaunch);
	if (ActiveAction == EScapegoatKingAction::CatapultLaunch && ActiveMontage)
	{
		Montage_SetPlayRate(ActiveMontage, 0.f);
	}
}

void UScapegoatKingAnimation::ReleaseCatapultPose(float Duration)
{
	if (ActiveAction == EScapegoatKingAction::CatapultLaunch && ActiveMontage && Montage_IsActive(ActiveMontage))
	{
		Montage_SetPlayRate(ActiveMontage, ActiveMontage->GetPlayLength() / Duration);
	}
	else
	{
		Present(EScapegoatKingAction::CatapultLaunch, Duration);
	}
}

bool UScapegoatKingAnimation::Present(EScapegoatKingAction Action, float Duration)
{
	const bool bGesture = Action <= EScapegoatKingAction::Angry;
	if (bGesture && (RecoveryRemaining > 0.f || (ActiveMontage && Montage_IsActive(ActiveMontage)
		&& (ActiveAction > EScapegoatKingAction::Angry || ActiveAction == Action))))
	{
		return false;
	}
	if (UAnimSequence* Sequence = Actions.FindRef(Action))
	{
		const bool bGetUp = Action == EScapegoatKingAction::GetUpFront || Action == EScapegoatKingAction::GetUpBack;
		const float PlayRate = Duration > 0.f ? Sequence->GetPlayLength() / Duration : bGetUp ? 1.53f : 1.f;
		ActiveMontage = PlaySlotAnimationAsDynamicMontage(Sequence, ActionSlot, bGesture ? .14f : .07f, .16f, PlayRate);
		ActiveAction = Action;
		return ActiveMontage != nullptr;
	}
	return false;
}

float UScapegoatKingAnimation::GetGroundingWeight() const
{
	return ActiveAction == EScapegoatKingAction::GetUpFront || ActiveAction == EScapegoatKingAction::GetUpBack
		? ScapegoatRagdoll::GetGroundingWeight(*this, ActiveMontage, RecoveryPoseWeight) : 0.f;
}

void UScapegoatKingAnimation::BeginRecovery(EScapegoatKingAction Action, bool bComedy, const FTransform* MeshWorld)
{
	if (MeshWorld)
	{
		ScapegoatRagdoll::CaptureGetUpPose(*this, RecoveryPoseName, *MeshWorld);
	}
	else
	{
		SavePoseSnapshot(RecoveryPoseName);
	}
	RecoveryRemaining = RecoveryBlendSeconds;
	RecoveryPoseWeight = 1.f;
	Present(Action, bComedy ? ComedyRecoverySeconds : 0.f);
}

void UScapegoatKingAnimation::HoldComedyKnockdown(float DownSeconds)
{
	Present(EScapegoatKingAction::HeavyHit, .96f);
	ComedyGetUpAt = GetWorld()->GetTimeSeconds() + DownSeconds;
}

void UScapegoatKingAnimation::CancelRecovery()
{
	if (ComedyGetUpAt >= 0. && ActiveAction == EScapegoatKingAction::HeavyHit && ActiveMontage)
	{
		Montage_Stop(.10f, ActiveMontage);
	}
	ComedyGetUpAt = -1.;
	RecoveryRemaining = 0.f;
	RecoveryPoseWeight = 0.f;
}
