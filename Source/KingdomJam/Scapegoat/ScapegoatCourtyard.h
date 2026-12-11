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

	virtual bool UsesSpatialDemonstrations() const override { return true; }
	virtual bool IsGuardDemonstration() const override { return ActiveHazard == 0; }
	virtual bool IsGuardWindingUp(const ACharacter& Attacker) const override;
	virtual const ACharacter* GetSecondGuard() const override { return PatrolGuard; }
	virtual const TCHAR* GetHazardName() const override;
	virtual const TCHAR* GetArenaPhaseName() const override;
	virtual bool CanApproachStation() const override { return Phase != ECourtyardPhase::Practice; }
	virtual bool CanBeginWarning() const override;
	ECourtyardPhase GetPhase() const { return Phase; }

protected:
	virtual void SpawnArena() override;
	virtual FTransform GetGoatStart() const override;
	virtual void UpdateGuards() override;
	virtual void FireHazard(AScapegoatKing& Target) override;
	virtual void AdvanceHazard() override;
	virtual void OnKingPhaseChanged() override;
	virtual bool TryInterruptGuard(ACharacter& Attacker) override;
	virtual FName GetArenaMap() const override;
	virtual const TCHAR* GetArenaOptions() const override { return TEXT("game=ScapegoatCourtyard"); }

	UPROPERTY(EditDefaultsOnly, Category="Courtyard", meta=(ClampMin="1"))
	float FireRadius = 182.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard", meta=(ClampMin="1"))
	float GuardReach = 238.f;

private:
	FVector FindAnchor(FName Tag) const;
	FVector AtFloor(const FVector& Point, float HalfHeight) const;
	double GetElapsed() const;
	void RefreshSignals();
	bool GuardInReach(const ACharacter* Attacker, const AScapegoatKing& Target) const;
	bool GuardHasClearStrike(const ACharacter& Attacker, const AScapegoatKing& Target) const;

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

	FVector GuardPost;
	FVector PatrolStart;
	FVector PatrolTurn;
	double NextWarningAt = 0.0;
	bool bPatrolReturning = false;
	ECourtyardPhase Phase = ECourtyardPhase::Practice;
	ECourtyardPhase WarningPhase = ECourtyardPhase::Practice;
};
