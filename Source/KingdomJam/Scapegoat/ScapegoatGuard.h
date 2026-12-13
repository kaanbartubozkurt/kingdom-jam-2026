#pragma once

#include "GameFramework/Character.h"
#include "ScapegoatGuard.generated.h"

class UStaticMeshComponent;
class UScapegoatGuardAnimation;
namespace ScapegoatRagdoll { struct FKnockdownTuning; }

UCLASS()
class AScapegoatGuard : public ACharacter
{
	GENERATED_BODY()

public:
	AScapegoatGuard();
	bool EnableGuardPresentation(bool bArmed = true);
	bool HasGuardPresentation() const;
	void SetWindingUp(bool bWindingUp, float Duration);
	void PresentAttack();
	void PresentLightHit();
	bool CanPursueKing(const FVector& Post, const FVector& KingLocation, bool bPursuitRequested);
	void Patrol(const FVector& Post, const FVector& Axis, const ACharacter* Goat, const FVector& KingLocation);
	void FaceBetweenAttacks(const FVector& Direction);
	bool TryStartGuardRagdoll(const FVector& LaunchVelocity, const AActor* ImpactSource,
		const ScapegoatRagdoll::FKnockdownTuning* Tuning = nullptr);
	void BeginKnockdown(const FVector& LaunchVelocity, float Duration, bool bDropSpear, bool bComedy = false);
	bool IsGuardRagdoll() const { return SimEndsAt >= 0.0; }
	bool IsPhysicallyDown() const;
	bool IsSpearLoose() const;
	const UCapsuleComponent* GetSpearBody() const { return SpearBody; }
	double GetPresentedFloorZ() const;
	virtual void Tick(float DeltaSeconds) override;

	static constexpr float SourceScale = .86f;
	static constexpr float ShaftGripOffset = 46.f;
	static const FName SpearSocket;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UScapegoatGuardAnimation* GetGuardAnimation() const;
	bool TryRecoverFromPhysics(double Now);
	void GroundRecoveryPose();
	void DropSpear(const FVector& LaunchVelocity);
	void RestoreSpear();
	void UpdateSpearReturn(double Now);
	UFUNCTION()
	void HandleSpearHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> SpearBody;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> SpearMesh;

	FTransform MeshRest;
	FTransform SpearReturnStart;
	FVector PatrolGoal = FVector::ZeroVector;
	FVector GlanceDirection = FVector::ZeroVector;
	double PatrolAt = -1.;
	double PatrolWalkEndsAt = 0.;
	double GlanceEndsAt = 0.;
	double NextGlanceAt = 0.;
	double PursuitEndsAt = 0.;
	double PursuitResumesAt = 0.;
	double AttackSettlesAt = 0.;
	float PatrolSide = 1.f;
	FVector StandingAnchor = FVector::ZeroVector;
	FVector RagdollOrigin = FVector::ZeroVector;
	FVector LastRenderedRagdollPelvis = FVector::ZeroVector;
	FVector RagdollDirection = FVector::ForwardVector;
	float RagdollSpeedScale = 1.f;
	float RagdollLiftScale = 1.f;
	FVector ChestFront = FVector::RightVector;
	double SimEndsAt = -1.0;
	double FallbackAt = -1.0;
	double AnimatedGetUpAt = -1.0;
	double RecoveryFloorOffset = 0.;
	double PhysicsStandUntil = -1.0;
	double RegripAt = -1.0;
	double FallCueAt = -1.0;
	double SpearReturnStartedAt = -1.0;
	bool bComedyKnockdown = false;
	bool bWaitingForClearance = false;
	bool bWinding = false;
	bool bSpearLandCuePlayed = false;
};
