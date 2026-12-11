#pragma once

#include "ScapegoatGameMode.h"
#include "ScapegoatCourtyard.generated.h"

enum class ECourtyardPhase : uint8
{
	Practice,
	Guard,
	Fire,
	Patrol,
	Finale
};

UCLASS()
class AScapegoatCourtyard : public AScapegoatGameMode
{
	GENERATED_BODY()

public:
	AScapegoatCourtyard();
	virtual void Tick(float DeltaSeconds) override;

	virtual bool UsesSpatialDemonstrations() const override { return true; }
	virtual bool IsGuardDemonstration() const override { return ActiveHazard == 0; }
	virtual bool IsGuardWindingUp(const ACharacter& Attacker) const override;
	virtual const ACharacter* GetSecondGuard() const override { return PatrolGuard; }
	virtual const TCHAR* GetHazardName() const override;
	virtual const TCHAR* GetArenaPhaseName() const override;
	virtual bool CanApproachStation() const override { return Phase != ECourtyardPhase::Practice; }
	virtual bool CanBeginWarning() const override;
	virtual bool CanWarnAwayFromStation() const override;
	ECourtyardPhase GetPhase() const { return Phase; }

protected:
	virtual void SpawnArena() override;
	virtual FTransform GetGoatStart() const override;
	virtual void UpdateGuards() override;
	virtual void FireHazard(AScapegoatKing& Target) override;
	virtual void ApplyBondRecoil(const FVector& Direction) override;
	virtual void AdvanceHazard() override;
	virtual void OnKingPhaseChanged() override;
	virtual bool TryInterruptGuard(ACharacter& Attacker) override;
	virtual FName GetArenaMap() const override;
	virtual FString GetArenaOptions() const override { return TEXT("game=ScapegoatCourtyard"); }

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Timeline", meta=(ClampMin="0", Units="s"))
	float PracticeEndsAt = 10.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Timeline", meta=(ClampMin="0", Units="s"))
	float GuardEndsAt = 25.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Timeline", meta=(ClampMin="0", Units="s"))
	float FireEndsAt = 40.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Timeline", meta=(ClampMin="0", Units="s"))
	float PatrolEndsAt = 55.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Timeline", meta=(ClampMin="0", Units="s"))
	float DemonstrationRest = 2.35f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard", meta=(ClampMin="1"))
	float FireRadius = 182.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard", meta=(ClampMin="1"))
	float GuardReach = 238.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Courtyard|Guards", meta=(ClampMin="0", Units="s"))
	float GuardPursuitDelay = 3.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Physics", meta=(ClampMin="1", Units="cm/s"))
	float MinimumPropImpactSpeed = 255.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Physics", meta=(ClampMin="0", Units="cm/s"))
	float MaxPropShoveSpeed = 440.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Physics", meta=(ClampMin="0", Units="cm/s"))
	float BondRecoilSpeed = 260.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Courtyard|Physics", meta=(ClampMin="0", Units="cm/s"))
	float BondRecoilLift = 108.f;

	FVector FindAnchor(FName Tag) const;
	FVector AtFloor(const FVector& Point, float HalfHeight) const;
	double GetElapsed() const;
	virtual double GetCombinedEndTime() const { return RoundDuration; }
	void RegisterImpactProp(AStaticMeshActor& Prop, bool bConfigurePrototypeBody = true);
	void ResetImpactProp(const UPrimitiveComponent& Body);

private:
	struct FPropMotion
	{
		TWeakObjectPtr<UStaticMeshComponent> Body;
		FVector IncomingVelocity = FVector::ZeroVector;
		float RestSeconds = 0.f;
		TSet<TWeakObjectPtr<ACharacter>> StruckActors;
	};

	double GetPhaseEnd() const;
	void RefreshSignals();
	bool ShouldPursueKing() const;
	void WalkToKing(ACharacter& Attacker) const;
	bool GuardInReach(const ACharacter* Attacker, const AScapegoatKing& Target) const;
	bool GuardHasClearStrike(const ACharacter& Attacker, const AScapegoatKing& Target) const;

	UFUNCTION()
	void HandlePropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> PatrolGuard;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PatrolArmor;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACharacter>> WindingGuards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> FireFlares;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	TArray<FPropMotion, TInlineAllocator<8>> PropMotion;
	TMap<TWeakObjectPtr<ACharacter>, double> NextPropReactionAt;
	FVector GuardPost;
	FVector PatrolStart;
	FVector PatrolTurn;
	double NextWarningAt = 0.0;
	double PursuitAvailableAt = 0.0;
	bool bPatrolReturning = false;
	bool bGuardWarningAtStation = false;
	ECourtyardPhase Phase = ECourtyardPhase::Practice;
	ECourtyardPhase WarningPhase = ECourtyardPhase::Practice;
};
