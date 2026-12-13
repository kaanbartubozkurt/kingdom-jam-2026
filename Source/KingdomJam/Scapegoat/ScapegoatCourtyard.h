#pragma once

#include "ScapegoatGameMode.h"
#include "ScapegoatCourtyardVisuals.h"
#include "ScapegoatCourtyard.generated.h"

enum class EScapegoatFestivalSave : uint8
{
	Cover,
	Bleat,
	Headbutt,
	Knockdown,
	Prop,
	Displacement,
	Douse
};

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
	virtual void PresentKingVoice(EScapegoatCue Cue) override;

	virtual bool UsesSpatialDemonstrations() const override { return true; }
	virtual bool IsGuardDemonstration() const override { return ActiveHazard == 0; }
	virtual bool IsGuardWindingUp(const ACharacter& Attacker) const override;
	virtual const ACharacter* GetSecondGuard() const override { return PatrolGuard; }
	virtual const TCHAR* GetHazardName() const override;
	virtual const TCHAR* GetArenaPhaseName() const override;
	virtual bool CanApproachStation() const override { return bOrganicFestival || Phase != ECourtyardPhase::Practice; }
	virtual bool CanBeginWarning() const override;
	virtual bool CanWarnAwayFromStation() const override;
	virtual FVector GetKingApproachGoal() const override;
	virtual float GetKingApproachStopDistance() const override;
	virtual bool ShouldApproachDuringWarning() const override;
	virtual bool IsCharacterDown(const ACharacter& Character) const override;
	bool IsCharacterBraced(const ACharacter& Character) const;
	bool UsesDynamicInteractions() const { return bFocusedHeadbutt; }
	ECourtyardPhase GetPhase() const { return Phase; }
	bool IsGuardDistracted(const ACharacter& Attacker) const;
	double GetTacticalBleatCooldownRemaining() const;
	bool IsKingFrustrated() const;
	bool IsFestivalSabotageEnabled() const { return bFestivalSabotage; }
	virtual bool UsesOrganicFestival() const override { return bOrganicFestival; }
	bool UsesComedyPhysics() const { return bComedyPhysics; }
	bool UsesFestivalDepth() const { return bFestivalDepth; }
	double GetFestivalReprieveRemaining() const;
	bool IsFireDoused() const { return bFireDoused; }
	bool IsFireWindingUp() const;
	bool IsGuardStrikeBlocked(const ACharacter& Attacker) const;
	FString GetPartialSaveFeedback() const;
	const AActor* GetBrazier() const;
	const AActor* GetFirstPracticeCrate() const;

protected:
	virtual void SpawnArena() override;
	virtual FTransform GetGoatStart() const override;
	virtual void UpdateGuards() override;
	virtual void FireHazard(AScapegoatKing& Target) override;
	virtual void ApplyBondRecoil(const FVector& Direction) override;
	virtual void AdvanceHazard() override;
	virtual void OnKingPhaseChanged() override;
	virtual bool TryInterruptGuard(ACharacter& Attacker) override;
	virtual bool OnManualBleat() override;
	virtual void ApplyPropHeadbuttImpulse(UPrimitiveComponent& Body, const FVector& Impulse, FName Bone) override;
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

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Experiment", meta=(ClampMin="1", Units="cm/s"))
	float MinimumRelayedImpactSpeed = 185.f;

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
	static const FName LooseTabletopTag;
	void RegisterImpactProp(AStaticMeshActor& Prop, bool bConfigurePrototypeBody = true);
	static void EnablePropContacts(ACharacter& Character);
	void ResetImpactProp(const UPrimitiveComponent& Body);
	void ConfigureDynamicImpacts();
	void TrackGuardFlight(ACharacter& GuardTarget);
	bool UpdateGuardReturn(ACharacter& Attacker, const FVector& Post);
	virtual bool ResolveGuardRelay(ACharacter& Source, ACharacter& Receiver, const FVector& Direction);
	virtual bool ResolveFocusedCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, float Alignment,
		bool bFastApproach, bool& bGuardInterrupted) override;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Dynamic", meta=(ClampMin="1", Units="cm/s"))
	float KnockdownClosingSpeed = 575.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Dynamic", meta=(ClampMin="0.1", Units="s"))
	float KnockdownSeconds = 0.78f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Dynamic", meta=(ClampMin="0", Units="s"))
	float RecoveryGraceSeconds = 0.95f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Dynamic", meta=(ClampMin="1", Units="cm"))
	float ObstacleProbe = 155.f;

private:
	struct FGuardReturn
	{
		TOptional<FVector> Waypoint;
		double StartedAt = 0.;
		double NextProbeAt = 0.;
		double LastClearRouteAt = 0.;
	};

	TOptional<FVector> FindGuardReturnWaypoint(const ACharacter& Attacker) const;
	bool TryReturnGuardToClearFloor(ACharacter& Attacker, const FVector& Post) const;

	FBox2D GuardRingBounds{ForceInit};
	TMap<TWeakObjectPtr<ACharacter>, FGuardReturn> ReturningGuards;

	struct FGuardFlight
	{
		TWeakObjectPtr<ACharacter> Source;
		FVector PreviousPosition;
		double StartedAt;
	};

	struct FRecovery
	{
		double DownUntil = 0.0;
		double BracedUntil = 0.0;
	};

	void UpdateGuardFlights();
	bool TryRelayGuardImpact(ACharacter& Source, const FVector& From, const FVector& To);
	bool ResolveDynamicHit(ACharacter& Target, const FVector& Direction, float Power, float KnockdownSpeed, const AActor* Source,
		bool bCanInterrupt, bool bCanRelay, bool& bInterrupted, bool bGlancing = false, bool bFastApproach = false);
	bool ResolvePropCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, const AActor* Prop);

	TMap<TWeakObjectPtr<const ACharacter>, FRecovery> Recovery;
	TArray<FGuardFlight, TInlineAllocator<2>> GuardFlights;

protected:
	FVector GetBrazierEffectOrigin(float OriginalHeight) const;
	void SetFireDoused(bool bDoused);
	void NoteKingSetback(const TCHAR* Context = nullptr);
	bool AcknowledgeFestivalSabotage(const TCHAR* Context);
	void ReportPartialFestivalSave(const TCHAR* Action);
	float RecordFestivalSave(EScapegoatFestivalSave Save, bool bWarningCleared, bool bPropDisplacement = false);
	void DelayDuelForSpoiledToast();
	bool StopGuardWarning(ACharacter& Attacker, EScapegoatFestivalSave Save);
	virtual bool CanDistractGuard(const ACharacter& Attacker) const;
	virtual ACharacter* GetGoatcatcher() const { return nullptr; }
	virtual double GetCatchWindupRemaining() const { return 0.0; }
	void SteerGuard(ACharacter& Attacker, const FVector& Heading, float LookAhead, const AActor* GoalActor) const;
	virtual void OnGuardDisrupted(const ACharacter& Attacker) {}
	void TrackFestivalDisplacement(const AActor* Source);

	bool bBleatDistraction = false;
	bool bPropChainReactions = false;
	bool bShowPropRelay = false;
	bool bKingFrustration = false;
	bool bIntentionalPropLayout = false;
	bool bFestivalDepth = false;
	bool bFestivalSabotage = false;
	bool bOrganicFestival = false;
	bool bComedyPhysics = false;
	float ComedyStrength = 1.55f;
	float ComedyDownSeconds = 1.80f;
	float ComedyLift = 1.4f;
	float ComedySpin = 1.35f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Experiment", meta=(ClampMin="1", Units="cm"))
	float TacticalBleatRange = 575.f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Experiment", meta=(ClampMin="0.1", Units="s"))
	float GuardDistractionDuration = 1.1f;

	UPROPERTY(EditDefaultsOnly, Category="Courtyard|Experiment", meta=(ClampMin="2", Units="s"))
	float TacticalBleatCooldown = 9.f;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> PatrolGuard;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PatrolArmor;

private:
	struct FPropMotion
	{
		TWeakObjectPtr<UStaticMeshComponent> Body;
		FVector IncomingVelocity = FVector::ZeroVector;
		FVector HeadbuttIncomingVelocity = FVector::ZeroVector;
		uint64 HeadbuttFrame = 0;
		float RestSeconds = 0.f;
		TSet<TWeakObjectPtr<ACharacter>> StruckActors;
		TSet<TWeakObjectPtr<ACharacter>> PendingContacts;
		FVector RelayedVelocity = FVector::ZeroVector;
		double LastRelayAt = -1.0;
	};

	FPropMotion* FindPropMotion(const UPrimitiveComponent* Body);
	void ReactToPropContact(FPropMotion& Motion, ACharacter& Target);
	bool IsChaosDemonstration() const;
	bool CanWarnForFire() const;
	bool IsFireReadyToWarn() const;
	bool IsClearingFire() const;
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
	TArray<TObjectPtr<ACharacter>> WindingGuards;

	FScapegoatBrazierVisuals BrazierVisuals;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	TArray<FPropMotion, TInlineAllocator<8>> PropMotion;
	TWeakObjectPtr<AStaticMeshActor> FirstPracticeCrate;
	TMap<TWeakObjectPtr<ACharacter>, double> NextPropReactionAt;
	double NextRelayFeedbackAt = 0.0;
	TWeakObjectPtr<ACharacter> DistractedGuard;
	double DistractionEndsAt = 0.0;
	double NextTacticalBleatAt = 0.0;
	double FrustrationEndsAt = 0.0;
	double NextFrustrationAt = 0.0;
	bool bFrustrationVoicePending = false;
	int32 LastAcknowledgedSabotageAct = 0;
	double SabotageReactionUntil = 0.0;
	bool bSabotageGesturePending = false;
	const TCHAR* PartialSaveAction = nullptr;

	FVector GuardPost;
	FVector PatrolStart;
	FVector PatrolTurn;
	double NextWarningAt = 0.0;
	double PursuitAvailableAt = 0.0;
	TOptional<FVector> FireClearanceGoal;
	bool bPatrolReturning = false;
	bool bGuardWarningAtStation = false;
	bool bFireWindingUp = false;
	bool bWarningIncludedFire = false;
	double FestivalReprieveUntil = 0.0;
	double RegroupUntil = 0.0;
	FVector RegroupGoal = FVector::ZeroVector;
	FVector KingAtWarning = FVector::ZeroVector;
	bool bKingHitDuringWarning = false;
	bool bKingHitByPropDuringWarning = false;
	bool bRegroupToFarSide = false;
	bool bChaosRecoveryAwarded = false;
	bool bToastDelayPending = false;
	bool bFireDoused = false;
	ECourtyardPhase Phase = ECourtyardPhase::Practice;
	ECourtyardPhase WarningPhase = ECourtyardPhase::Practice;
};
