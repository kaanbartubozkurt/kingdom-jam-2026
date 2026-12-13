#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ScapegoatGameMode.generated.h"

class AKingdomJamCharacter;
class ACharacter;
class AScapegoatKing;
enum class EScapegoatCue : uint8;
class AStaticMeshActor;
class UMaterialInterface;
class USceneComponent;
class UScapegoatAudio;
class UScapegoatFestivalVfx;
enum class EScapegoatVfx : uint8;
class UScapegoatImpactShake;
class UStaticMesh;
class UStaticMeshComponent;

enum class EScapegoatRound : uint8
{
	Opening,
	Playing,
	Victory,
	Defeat,
	Restarting
};

enum class EScapegoatBurst : uint8 { Light, Heavy, Fall, Fire, Quench, Chain, Slam, RoyalGas };

struct FScapegoatFeedbackBurst
{
	FVector Origin;
	FVector Direction;
	double StartedAt;
	EScapegoatBurst Kind;
	bool bWorldEffect = false;
};

UENUM(BlueprintType)
enum class EScapegoatGoatCondition : uint8
{
	Healthy,
	Bruised,
	Critical
};

USTRUCT(BlueprintType)
struct FScapegoatHeadbuttImpact
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	TObjectPtr<AActor> Attacker = nullptr;

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	TObjectPtr<AActor> Target = nullptr;

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	FVector Point = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	FVector Direction = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	float ForwardSpeed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Headbutt")
	bool bStrong = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FScapegoatHeadbuttEvent, const FScapegoatHeadbuttImpact&, Impact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FScapegoatBondRecoilEvent, AActor*, King, AActor*, Goat, float, Damage, FVector, Direction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FScapegoatBleatEvent, AActor*, Goat);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FScapegoatGoatHealthEvent, float, NormalizedHealth, EScapegoatGoatCondition, Condition);

#if WITH_DEV_AUTOMATION_TESTS
DECLARE_MULTICAST_DELEGATE_FiveParams(FScapegoatGoatContactSample, const FHitResult&, FName, const FVector&, float, double);
#endif

UCLASS()
class AScapegoatGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScapegoatGameMode();

	virtual void Tick(float DeltaSeconds) override;
	void TryHeadbutt();
	bool UsesAirSlam() const { return bAirSlamEnabled; }
	void NotifyGoatSlamContact(const AKingdomJamCharacter& Character, const FHitResult& Hit, bool bLanded);
	virtual void PresentKingVoice(EScapegoatCue Cue);
	void RestartRound();
	void LeaveForMainMenu();
	void TryBleat();
	void PresentBurst(EScapegoatBurst Kind, const FVector& Origin, const FVector& Direction = FVector::ZeroVector, bool bArmor = false);
	void PresentGroundImpact(const AActor& Character, const FVector& BodyPoint);
	void PresentSpearLanding(const FVector& Point);
	TConstArrayView<FScapegoatFeedbackBurst> GetFeedbackBursts() const { return FeedbackBursts; }

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Presentation")
	FScapegoatHeadbuttEvent OnHeadbuttImpact;

#if WITH_DEV_AUTOMATION_TESTS
	FScapegoatGoatContactSample OnGoatContactSample;
#endif

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Presentation")
	FScapegoatBondRecoilEvent OnBondRecoil;

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Presentation")
	FScapegoatBleatEvent OnGoatBleat;

	UPROPERTY(BlueprintAssignable, Category="Scapegoat|Presentation")
	FScapegoatGoatHealthEvent OnGoatHealthChanged;

	EScapegoatRound GetRoundState() const { return RoundState; }
	float GetTimeRemaining() const;

	UFUNCTION(BlueprintPure, Category="Scapegoat|Presentation")
	float GetHealthFraction() const;

	UFUNCTION(BlueprintPure, Category="Scapegoat|Presentation")
	EScapegoatGoatCondition GetGoatCondition() const;
	bool CanHeadbutt() const;
	const FString& GetFeedback() const { return Feedback; }
	FLinearColor GetFeedbackColor() const { return FeedbackColor; }
	double GetFeedbackAge() const;
	const AScapegoatKing* GetKing() const { return King; }
	const ACharacter* GetGuard() const { return Guard; }
	virtual const ACharacter* GetSecondGuard() const { return nullptr; }
	virtual bool IsGuardDemonstration() const { return ActiveHazard == 1; }
	virtual bool IsGuardWindingUp(const ACharacter& Attacker) const;
	virtual const TCHAR* GetArenaPhaseName() const { return nullptr; }
	virtual bool CanApproachStation() const { return true; }
	virtual bool CanBeginWarning() const { return true; }
	virtual bool CanWarnAwayFromStation() const { return false; }
	virtual FVector GetKingApproachGoal() const { return GetHazardLocation(); }
	virtual float GetKingApproachStopDistance() const { return 45.f; }
	virtual bool ShouldApproachDuringWarning() const { return false; }
	virtual bool DrivesKingForSequence() const { return false; }
	virtual bool UsesSpatialDemonstrations() const { return false; }
	virtual bool UsesOrganicFestival() const { return false; }
	virtual bool IsCharacterDown(const ACharacter& Character) const { return false; }
	const AActor* GetHeadbuttFocus() const;
	float GetImpactFlash() const;
	bool WasLastImpactStrong() const { return bLastImpactStrong; }
	bool HasStrongPropLaunch() const { return bHasStrongPropLaunch; }
	bool ShouldShowWeakPropHint() const;
	bool GetBondVisual(float& Progress, FLinearColor& Color) const;
	bool HasWorldBondEffect() const { return bWorldBondEffect; }
	float GetLastBondDamage() const { return LastBondDamage; }
	FVector GetHazardLocation() const;
	virtual const TCHAR* GetHazardName() const;

protected:
	virtual void StartPlay() override;
	virtual bool WantsOpening() const { return false; }
	void StartRound(bool bPlayIntroVoice = true);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round", meta=(ClampMin="1"))
	float RoundDuration = 45.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round", meta=(ClampMin="1"))
	float StartingHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="1"))
	float HeadbuttRange = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="1"))
	float HeadbuttRadius = 56.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="90", Units="cm"))
	float HeadbuttLungeDistance = 52.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float PropImpulseStrength = 950.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float CharacterKnockback = 620.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="1", Units="cm/s"))
	float FullMomentumSpeed = 760.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", Units="cm/s"))
	float MaxMomentumKnockback = 880.f;

	UPROPERTY(EditDefaultsOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="650", Units="cm/s"))
	float SprintImpactLift = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", Units="cm/s"))
	float MaxMomentumPropImpulse = 1120.f;

	UPROPERTY(EditDefaultsOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="0.5"))
	float PropImpulseLift = 0.27f;

	UPROPERTY(EditDefaultsOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="1"))
	float GuardFreeShoveScale = 0.28f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", ClampMax="1"))
	float ImpactDirectionBlend = 0.28f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="1"))
	float StrongImpactThreshold = 0.72f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="2"))
	float StrongImpactShakeScale = 1.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0.5", ClampMax="2"))
	float StrongImpactPitch = 0.84f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="35", Units="deg"))
	float ImpactTiltDegrees = 21.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="20", Units="cm"))
	float ImpactStumbleDistance = 9.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="0.6", Units="s"))
	float ImpactRecoveryDuration = 0.34f;

	UPROPERTY(EditDefaultsOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="360", Units="deg"))
	float AirborneImpactSpin = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float HeadbuttCooldown = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", Units="deg"))
	float ImpactShakeDegrees = 0.43f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0", Units="s"))
	float ImpactShakeDuration = 0.13f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", ClampMax="1"))
	float PrototypeMotionBlur = 0.06f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation", meta=(ClampMin="0", Units="s"))
	float BondVisualDuration = 0.64f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation")
	FLinearColor BondColor = FLinearColor(0.66f, 0.28f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hazard", meta=(ClampMin="1"))
	float HazardDamage = 25.f;

	UPROPERTY(EditDefaultsOnly, Category="Arena")
	TSubclassOf<AScapegoatKing> KingClass;

	friend class AScapegoatKing;

	virtual void SpawnArena();
	virtual FTransform GetGoatStart() const;
	virtual void UpdateGuards();
	virtual void FireHazard(AScapegoatKing& Target);
	void PresentBondVfx();
	bool PlayFestivalVfx(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier = 1.f);
	void StopFestivalVfx();
	virtual void ApplyBondRecoil(const FVector& Direction) {}
	virtual void AdvanceHazard();
	virtual void OnKingPhaseChanged();
	virtual bool TryInterruptGuard(ACharacter& Attacker);
	virtual bool TryLaunchGuard(ACharacter& GuardTarget, const FVector& LaunchVelocity) { return false; }
	virtual bool ResolveFocusedCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, float Alignment,
		bool bFastApproach, bool& bGuardInterrupted) { return false; }
	virtual bool OnManualBleat() { return false; }
	virtual bool TryHeadbuttInteraction(AActor& Target) { return false; }
	virtual void ApplyPropHeadbuttImpulse(UPrimitiveComponent& Body, const FVector& Impulse, FName Bone);
	virtual void OnKingHeadbutted(bool bLaunched) {}
	virtual void OnAirSlamImpact(const FHitResult& Hit) {}
	virtual FName GetArenaMap() const;
	virtual FString GetArenaOptions() const { return TEXT("game=Scapegoat"); }
	ACharacter* SpawnGuard(const FVector& Location, UStaticMeshComponent*& OutArmor, bool bUnarmedCatcher = false);
	virtual void InterruptGoatcatcher(const ACharacter& Attacker, const TCHAR* Counter) {}
	bool bUseSkeletalGuards = false;
	AStaticMeshActor* SpawnShape(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale,
		const FLinearColor& Color, bool bPhysics = false, const FRotator& Rotation = FRotator::ZeroRotator);
	void ShowFeedback(const FString& Message, const FLinearColor& Color);
	float RestoreGoatHealth(float Amount);
	static bool IsWoodenAudioProp(const AActor& Actor);
	void PlayVisualImpact(AActor& Actor, const FVector& WorldDirection, float Strength, float LaunchLift = 0.f, float KnockdownSeconds = 0.f);
	void ClearVisualImpact(USceneComponent& Visual);
	void FinishRound(EScapegoatRound Result);

private:
	void TravelFromRound(FName Map, const FString& Options);
	float TransferKingDamage(const AScapegoatKing& Target, float Amount, const AController* EventInstigator, const AActor* Causer);
	void UpdateVisualImpacts(double Now);
	bool FindFocusedHeadbutt(const FVector& Origin, const FVector& Start, const FVector& End,
		const FVector& Forward, FHitResult& Focus) const;
	void ResolveHeadbutt(const TArray<FHitResult>& Hits, const FVector& Origin, const FVector& Forward,
		const FVector& ApproachVelocity, bool bPhysicalContact);
	bool StartGoatHeadbutt(const FRotator& Aim, const FVector& ApproachVelocity);
	void UpdateGoatHeadbutt();
	bool TryHandleAirSlamInput();
	const AActor* FindGoatHeadbuttFocus(const FRotator& Aim) const;
	bool bRequestedGoatPresentation = false;
	bool bRequestedKingPresentation = false;
	TArray<FScapegoatFeedbackBurst, TInlineAllocator<12>> FeedbackBursts;

	struct FGoatHeadbutt
	{
		static constexpr int32 ProbeCount = 6;
		FVector Previous[ProbeCount];
		FVector Approach = FVector::ZeroVector;
		FRotator Aim = FRotator::ZeroRotator;
		TWeakObjectPtr<ACharacter> StruckCharacter;
		double StartedAt = -1.0;
		float PlannedTravel = 0.f;
		bool bOrientToMovement = true;
		bool bCommitted = false;
	};
	FGoatHeadbutt GoatHeadbutt;
	double AirSlamEndsAt = -1.0;
	bool bUsedSlamThisFall = false;

protected:
	UPROPERTY(Transient)
	TObjectPtr<AKingdomJamCharacter> Goat;

	UPROPERTY(Transient)
	TObjectPtr<AScapegoatKing> King;

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> Guard;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> GuardArmor;

	UPROPERTY(Transient)
	TObjectPtr<UScapegoatImpactShake> ImpactShake;

	UPROPERTY(VisibleDefaultsOnly, Category="Audio")
	TObjectPtr<UScapegoatAudio> RoundAudio;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> Hazards;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	int32 ActiveHazard = 0;
	bool bFocusedHeadbutt = false;
	bool bAirSlamEnabled = false;

private:
	struct FVisualImpact
	{
		TWeakObjectPtr<USceneComponent> Visual;
		FTransform RestPose;
		FVector Direction;
		float Strength;
		double StartedAt;
		float Duration = 0.f;
		float SpinDegrees = 0.f;
		bool bKnockdown = false;
		TWeakObjectPtr<ACharacter> AirborneActor;
		FTransform LandingPose;
		double LandedAt = -1.0;
	};

	TArray<FVisualImpact, TInlineAllocator<3>> VisualImpacts;
	EScapegoatRound RoundState = EScapegoatRound::Restarting;
	double RoundEndsAt = 0.0;
	float FinalTimeRemaining = 0.f;
	double NextHeadbuttAt = 0.0;
	double WeakPropHintUntil = 0.0;
	bool bHasStrongPropLaunch = false;
	double FeedbackEndsAt = 0.0;
	double LastImpactAt = -1.0;
	bool bLastImpactStrong = false;
	UPROPERTY(Transient)
	TObjectPtr<UScapegoatFestivalVfx> FestivalVfx;

	bool bWorldBondEffect = false;
	double LastBondTransferAt = -1.0;
	float LastBondDamage = 0.f;
	FString Feedback;
	FLinearColor FeedbackColor = FLinearColor::White;
};
