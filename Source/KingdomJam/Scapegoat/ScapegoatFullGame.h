#pragma once

#include "ScapegoatCourtyard.h"
#include "ScapegoatFullGame.generated.h"

class USoundBase;
class ACameraActor;
class ASceneCapture2D;
class UTextureRenderTarget2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FScapegoatDayStarted, int32, Day, const FText&, EventTitle);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FScapegoatDaySettled, int32, Day);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FScapegoatFestivalActorState, AActor*, Actor, bool, bActive);

enum class EScapegoatFinaleStage : uint8
{
	Dormant,
	Approach,
	Boarding,
	Aiming,
	Throwing,
	Flight,
	Landed,
	Ending
};

UCLASS()
class AScapegoatFullGame : public AScapegoatCourtyard
{
	GENERATED_BODY()

public:
	AScapegoatFullGame();
	static void OpenReleaseCourtyard(const UObject* WorldContext, bool bEnableGoatcatcher, bool bUseCompactPacing = true);
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool DrivesKingForSequence() const override;
	virtual const TCHAR* GetArenaPhaseName() const override;
	virtual FVector GetKingApproachGoal() const override;
	bool UsesPlayerExperience() const { return bPlayerExperience; }
	bool UsesGoatcatcher() const { return bGoatcatcherEnabled; }
	virtual ACharacter* GetGoatcatcher() const override { return Goatcatcher.Get(); }
	virtual double GetCatchWindupRemaining() const override;
	bool UsesRoyalFart() const { return bRoyalFartEnabled; }
	double GetRoyalFartCooldownRemaining() const;
	void TryRoyalFart();
	double GetDayElapsed() const { return GetElapsed() - DayStartedAt; }

	UFUNCTION(BlueprintPure, Category="Scapegoat|Festival")
	int32 GetFestivalDay() const { return FestivalDay; }

	UFUNCTION(BlueprintPure, Category="Scapegoat|Festival")
	FText GetFestivalEventTitle() const;
	const TCHAR* GetFestivalActLabel() const;
	void SkipOpening();
	double GetOpeningElapsed() const;
	bool HasOpeningBondTransferred() const { return bOpeningImpact; }
	bool GetOpeningBond(float& Progress, FLinearColor& Color) const;
	bool IsEndingPresentationPending() const;
	bool IsShowingEndingPresentation() const;

	UFUNCTION(BlueprintPure, Category="Scapegoat|Festival")
	float GetFestivalTransitionRemaining() const;

	UFUNCTION(BlueprintPure, Category="Scapegoat|Festival")
	bool IsFestivalActorActive(const AActor* Actor) const;

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Festival")
	FScapegoatDayStarted OnFestivalDayStarted;

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Festival")
	FScapegoatDaySettled OnFestivalTransitionFinished;

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Festival")
	FScapegoatFestivalActorState OnFestivalActorActivationChanged;

	EScapegoatFinaleStage GetFinaleStage() const { return Stage; }
	int32 GetSelectedLanding() const { return Aim; }
	bool IsSafeLanding() const { return Aim == 1; }
	bool HasFinalHeadbutt() const { return bFinalHeadbutt; }
	float GetAimFraction() const;
	float GetCelebrationRemaining() const;
	FString GetFinaleStatus() const;
	bool IsFinaleGuardPressuring() const;
	const AActor* GetAimControl(int32 Index) const;
	const AActor* GetLandingMarker(int32 Index) const;
	bool UsesLongCatapult() const { return bLongCatapult; }
	UTextureRenderTarget2D* GetFinaleView() const;
	float GetFlightProgress() const;
	float GetFlightTrailFraction() const;
	FVector GetFlightPosition(float Progress) const;
	bool GetCatapultBurst(FVector& Origin, float& Progress, FLinearColor& Color) const;
	const AActor* GetWaterBarrel() const;
	const AActor* GetReserveWaterBarrel() const;
	const AActor* GetCeremonyTable() const;
	bool WasCeremonySpoiled() const { return bCeremonySpoiled; }
	bool GetSteam(FVector& Origin, float& Progress) const;

protected:
	virtual void StartPlay() override;
	virtual bool WantsOpening() const override;
	virtual void SpawnArena() override;
	virtual void UpdateGuards() override;
	virtual bool TryHeadbuttInteraction(AActor& Target) override;
	virtual bool CanDistractGuard(const ACharacter& Attacker) const override;
	virtual void InterruptGoatcatcher(const ACharacter& Attacker, const TCHAR* Counter) override;
	virtual void OnGuardDisrupted(const ACharacter& Attacker) override;
	virtual void OnKingHeadbutted(bool bLaunched) override;
	virtual void OnAirSlamImpact(const FHitResult& Hit) override;
	virtual double GetCombinedEndTime() const override { return CatapultStartsAt; }
	virtual FName GetArenaMap() const override;
	virtual FString GetArenaOptions() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Festival", meta=(ClampMin="0", ClampMax="3", Units="s"))
	float FestivalTransitionDuration = 1.6f;

	UPROPERTY(EditDefaultsOnly, Category="Festival|Audio")
	TObjectPtr<USoundBase> FestivalBell;

	UPROPERTY(EditDefaultsOnly, Category="Festival|Audio", meta=(ClampMin="0", ClampMax="1"))
	float FestivalBellGain = 0.65f;

	UPROPERTY(EditDefaultsOnly, Category="Festival|Audio", meta=(ClampMin="0", ClampMax="1"))
	float FestivalCrowdGain = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category="Festival")
	bool bUseGreyboxFestivalGroups = true;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Timeline", meta=(ClampMin="1", Units="s"))
	float CatapultStartsAt = 135.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Timeline", meta=(ClampMin="1", Units="s"))
	float EndingStartsAt = 170.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="0", Units="s"))
	float BoardingTimeout = 8.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="s"))
	float LaunchOffset = 24.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="s"))
	float MinimumAimWindow = 12.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="0.5", Units="s"))
	float FlightDuration = 2.8f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="cm"))
	float FlightArcHeight = 490.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="cm"))
	float SeatHeight = 87.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1"))
	float UnsafeLandingDamage = 38.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Full Game|Catapult Presentation", meta=(ClampMin="0", ClampMax="720", Units="deg"))
	float FlightTumbleDegrees = 360.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Full Game|Catapult Presentation", meta=(ClampMin="0", ClampMax="1", Units="s"))
	float FlightTrailDuration = 0.32f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Full Game|Catapult Presentation", meta=(ClampMin="0", ClampMax="1", Units="s"))
	float LaunchBurstDuration = 0.32f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Full Game|Catapult Presentation", meta=(ClampMin="0", ClampMax="1", Units="s"))
	float LandingBurstDuration = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Full Game|Catapult Presentation", meta=(ClampMin="0", ClampMax="1.5", Units="deg"))
	float CatapultShakeDegrees = 0.6f;

private:
	struct FFestivalComponent
	{
		TWeakObjectPtr<UActorComponent> Component;
		TWeakObjectPtr<USceneComponent> AttachParent;
		FTransform Transform = FTransform::Identity;
		FName AttachSocket;
		FName CollisionProfile;
		FCollisionResponseContainer CollisionResponses;
		ECollisionChannel ObjectType = ECC_WorldStatic;
		ECollisionEnabled::Type Collision = ECollisionEnabled::NoCollision;
		bool bTicks = false;
		bool bHidden = false;
		bool bVisible = true;
		bool bSimulates = false;
		bool bGeneratesOverlaps = false;
	};

	struct FFestivalActor
	{
		TWeakObjectPtr<AActor> Actor;
		FTransform Transform = FTransform::Identity;
		TArray<FFestivalComponent> Components;
		bool bCollision = false;
		bool bTicks = false;
		bool bHidden = false;
	};

	struct FFestivalSet
	{
		int32 Day = 0;
		TArray<FFestivalActor> Actors;
		bool bActive = false;
		bool bWaitingForClearance = false;
	};

	void AdvanceFestival(double Elapsed);
	void BeginFestivalDay(int32 Day, double Elapsed);
	bool StageStoryScene();
	void SetStoryShot(float Side, float Distance, float Height, float LookSide, float LookHeight, float FieldOfView);
	void TickOpening(double Elapsed);
	void TickEnding(double Now);
	bool DiscoverFestivalSets();
	void SpawnFestivalPlaceholders();
	void UpdateFestivalActors(double Elapsed);
	void DisableFestivalSet(FFestivalSet& Set);
	bool RestoreFestivalTransforms(const FFestivalSet& Set);
	bool CanActivateFestivalSet(const FFestivalSet& Set) const;
	void ActivateFestivalSet(FFestivalSet& Set);
	void NotifyFestivalSet(const FFestivalSet& Set);
	void SpawnSabotageProps();
	void SpawnChaosProps();
	void UpdateSabotage();
	void ApplyComedyPulse(const FVector& Origin, float Radius, float PropSpeed, const FHitResult* SlamHit);
	void UpdateGoatcatcher();
	void RetireGoatcatcher();
	void EndCatchAttempt(double Cooldown);
	bool IsCatchPathClear(const ACharacter& Catcher) const;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Goatcatcher;
	FVector CatcherPost = FVector::ZeroVector;
	FVector CatcherFirePost = FVector::ZeroVector;
	FVector CatchHeading = FVector::ZeroVector;
	double CatchWindupEndsAt = 0.0;
	double CatchPursuitEndsAt = 0.0;
	double NextCatchAt = 0.0;
	bool bGoatcatcherEnabled = false;
	bool bChaosCatcherTuning = false;
	bool bCatcherDeployed = false;

	bool bRoyalFartEnabled = false;
	double NextRoyalFartAt = 0.0;

	bool SpawnFinalCatapult();
	void UpdateControls(double Now);
	void StartThrow(double Now);
	static constexpr double ThrowSeconds = 0.34;
	static constexpr double BoardingSideClearance = 155.;
	FVector GetBoardingAccess() const;
	FVector GetSeatedKingLocation(const FQuat& Facing, const FQuat& Tilt) const;
	FQuat GetSeatFacing() const;
	void UpdateThrow(float Progress);
	void RefreshAim();
	void BeginBoarding(double Now, bool bAssisted);
	void BeginAim(double Now);
	void UpdateFinaleGuards();
	FVector CatapultForward() const;
	void StartFinaleView();
	void UpdateFinaleView();
	void BeginFlight(double Now);
	void ResolveLanding();
	void BeginEnding();
	static constexpr double LandingViewHoldSeconds = 1.35;
	FVector LandingSurface() const;
	FVector LandingPosition() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> SetPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> Controls;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> LandingMarkers;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> Arm;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> FinalSeat;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> ControlVisuals;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> CeremonyProps;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> WaterBarrels;

	TArray<FVector, TInlineAllocator<3>> CeremonyStarts;
	TSet<TWeakObjectPtr<const AActor>> UsedWaterBarrels;
	double FireDousedAt = -1.0;
	bool bCeremonySpoiled = false;
	bool bSpareWaterActive = false;

	UPROPERTY(Transient)
	TObjectPtr<ASceneCapture2D> FinaleCamera;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> FinaleRenderTarget;

	TArray<FVector, TInlineAllocator<2>> ControlRest;
	TArray<FVector, TInlineAllocator<3>> LandingAnchors;
	TArray<float, TInlineAllocator<3>> LandingSurfaceHeights;
	double ControlReturnAt[2] = {};
	FVector BaseAnchor = FVector::ZeroVector;
	FVector Pivot = FVector::ZeroVector;
	FVector Seat = FVector::ZeroVector;
	FVector BoardFrom = FVector::ZeroVector;
	FVector FlightStart = FVector::ZeroVector;
	FVector FlightEnd = FVector::ZeroVector;
	FQuat BoardFacing = FQuat::Identity;
	FQuat FlightReleaseTilt = FQuat::Identity;
	FQuat FlightFacing = FQuat::Identity;
	FQuat FlightHeading = FQuat::Identity;
	FQuat CatapultYaw = FQuat::Identity;
	FQuat ControlYaw = FQuat::Identity;
	FQuat FlightVisualRest = FQuat::Identity;
	double CatapultBurstAt = -1.0;
	bool bLandingBurst = false;
	float KingHalfHeight = 89.f;
	double BoardingDeadline = 0.0;
	double StageStartedAt = 0.0;
	double StageEndsAt = 0.0;
	double CelebrationEndsAt = -1.0;
	int32 Aim = 0;
	bool bLongCatapult = false;
	bool bLegacyFinaleTimer = false;
	bool bCompactFestivalPacing = false;
	bool bReachedBoardingFlank = false;
	bool bFinalHeadbutt = false;
	bool bFinaleGuardDrivenOff = false;
	EScapegoatFinaleStage Stage = EScapegoatFinaleStage::Dormant;
	TArray<FFestivalSet> FestivalSets;
	int32 FestivalDay = 0;
	double DayStartedAt = 0.0;
	bool bPlayerExperience = false;
	double FestivalTransitionEndsAt = 0.0;
	double NextFestivalActivationCheck = 0.0;
	bool bFestivalTransitionPending = false;
	bool bStory = false;
	bool bSkipOpening = false;
	bool bOpeningImpact = false;
	bool bOpeningBoast = false;
	bool bEndingGoatBeat = false;
	bool bOpeningGoatCollision = true;
	bool bOpeningKingCollision = true;
	double OpeningStartedAt = 0.0;
	double EndingStartedAt = -1.0;
	FTransform StoryStage = FTransform::Identity;
	FTransform OpeningGoatStart = FTransform::Identity;
	FTransform OpeningKingStart = FTransform::Identity;
	FRotator OpeningControlRotation = FRotator::ZeroRotator;
	FTransform EndingGoatMesh = FTransform::Identity;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> StoryCamera;
};
