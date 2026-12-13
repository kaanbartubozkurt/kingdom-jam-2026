#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ScapegoatKing.generated.h"

class AScapegoatGameMode;
enum class EScapegoatKingAction : uint8;
namespace ScapegoatRagdoll { struct FKnockdownTuning; }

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
	bool ApplyPhysicalImpact(const FVector& LaunchVelocity);
	bool TryInterrupt(bool bHitGuard);
	bool CancelWarning();
	bool TryDelayApproach();
	bool IsApproachDelayed() const;
	bool IsDetouring() const { return State == EScapegoatKingState::Recover && !Detour.IsEmpty(); }
	void SetScriptedRide(bool bRiding);
	bool EnableRoyalPresentation();
	bool HasRoyalPresentation() const;
	bool PresentRoyalAction(EScapegoatKingAction Action, float Duration = 0.f);
	bool TryStartRoyalRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
		const ScapegoatRagdoll::FKnockdownTuning* Tuning = nullptr);
	void BeginComedyKnockdown(float DownSeconds);
	bool IsImpactRecoveryLocked() const;
	bool IsRoyalRagdoll() const { return RoyalSimEndsAt >= 0.0; }
	FVector GetRoyalGroundBodyPoint(const FVector& Observer) const;
	float GetStateTimeRemaining() const;
	float GetWarningFraction() const;
	float GetWarningDuration() const { return TelegraphDuration; }
	bool IsStaggerResistant() const;
	USceneComponent* GetPresentationRoot() const { return PresentationRoot; }

	UFUNCTION(BlueprintPure, Category="Demonstration")
	EScapegoatKingState GetDemonstrationState() const { return State; }

protected:
	virtual void Landed(const FHitResult& Hit) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Scapegoat|Presentation")
	TObjectPtr<USceneComponent> PresentationRoot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float ApproachTimeout = 5.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float TelegraphDuration = 2.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float StaggerResistanceDuration = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float GlancingKnockback = 135.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="1"))
	float FreeShoveHorizontalScale = 0.74f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="1"))
	float FreeShoveLiftScale = 0.62f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float DemonstrationFollowThrough = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float InterruptedDuration = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Demonstration", meta=(ClampMin="0.1"))
	float RecoveryDuration = 1.1f;

private:
	void EnterState(EScapegoatKingState NewState, float Duration);
	void Face(const FVector& Direction, float DeltaSeconds);
	void WalkToward(const FVector& Goal, float StopDistance, float DeltaSeconds, float Pace = 1.f);
	void WatchStation(const FVector& Station, float DeltaSeconds);
	bool IsMovementBlocked(const FVector& Destination);
	void PlanDetour();
	void UpdateRoyalPhysics();
	void GroundRecoveryPose();
	bool FinishRoyalRagdoll(bool bPlayGetUp, bool bAllowFallback);
	bool FindRoyalRecoverySpot(const FVector& Pelvis, FVector& Spot) const;

	UPROPERTY(Transient)
	TObjectPtr<AScapegoatGameMode> Prototype;

	EScapegoatKingState State = EScapegoatKingState::Approach;
	double StateEndsAt = 0.0;
	double StaggerResistanceEndsAt = 0.0;
	double NextProgressCheck = 0.0;
	double ApproachReadyAt = 0.0;
	double ResumeAfterImpactAt = 0.0;
	double IdleGlanceEndsAt = 0.0;
	double NextIdleGlanceAt = 0.0;
	FVector IdleGlanceDirection = FVector::ZeroVector;
	double ApproachDelayedUntil = 0.0;
	double NextApproachDelayAt = 0.0;
	float DistanceAtLastCheck = 0.f;
	int32 BlockedAttempts = 0;
	bool bAdvanceAfterRecovery = false;
	bool bOnScriptedRide = false;
	float LaneCenterX = 0.f;
	FVector LastApproachTarget = FVector::ZeroVector;
	TArray<FVector, TInlineAllocator<4>> Detour;
	FTransform RoyalMeshRest = FTransform::Identity;
	FTransform RoyalRideMeshFrom = FTransform::Identity;
	double RoyalRecoveryFloorOffset = 0.;
	double RoyalRecoveryProneGap = 0.;
	FVector RoyalStandingAnchor = FVector::ZeroVector;
	FVector RoyalRagdollOrigin = FVector::ZeroVector;
	FVector RoyalRagdollDirection = FVector::ForwardVector;
	FVector RoyalChestFront = FVector::ForwardVector;
	double RoyalSimEndsAt = -1.0;
	double RoyalSimTimeout = 0.0;
	double RoyalRideBlendStartedAt = -1.;
	double RoyalWalkLockedUntil = 0.0;
	float RoyalRagdollSpeedScale = 1.f;
	float RoyalRagdollLiftScale = 1.f;
	bool bRoyalComedyRagdoll = false;
	bool bRoyalRecoveryWaiting = false;
	bool bRoyalFallCuePending = false;
};
