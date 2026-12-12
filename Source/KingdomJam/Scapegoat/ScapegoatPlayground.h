#pragma once

#include "ScapegoatCourtyard.h"
#include "ScapegoatPlayground.generated.h"

enum class EScapegoatImpactPreset : uint8
{
	Classic,
	Heavy,
	Arcade
};

UCLASS()
class AScapegoatPlayground : public AScapegoatCourtyard
{
	GENERATED_BODY()

public:
	AScapegoatPlayground();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual const TCHAR* GetArenaPhaseName() const override { return TEXT("PHYSICAL PLAYGROUND"); }
	virtual bool IsGuardDemonstration() const override { return bFocusedHeadbutt && Super::IsGuardDemonstration(); }
	virtual bool CanApproachStation() const override { return bFocusedHeadbutt && Super::CanApproachStation(); }
	virtual bool CanBeginWarning() const override { return bFocusedHeadbutt && Super::CanBeginWarning(); }
	virtual bool IsCharacterDown(const ACharacter& Character) const override;
	bool IsCharacterBraced(const ACharacter& Character) const;
	bool UsesDynamicInteractions() const { return bFocusedHeadbutt; }
	const TCHAR* GetImpactPresetName() const;
	const AActor* GetCrateLead() const;
	const AActor* GetPursuitCover() const;

protected:
	virtual FTransform GetGoatStart() const override;
	virtual void SpawnArena() override;
	virtual void UpdateGuards() override;
	virtual void OnKingPhaseChanged() override;
	virtual FString GetArenaOptions() const override;
	virtual bool TryLaunchGuard(ACharacter& GuardTarget, const FVector& LaunchVelocity) override;
	virtual bool ResolveFocusedCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, float Alignment,
		bool& bGuardInterrupted) override;
	virtual bool ResolvePropCharacterHit(ACharacter& Target, const FVector& Direction, float ClosingSpeed, const AActor* Prop) override;

	UPROPERTY(EditDefaultsOnly, Category="Playground|Dynamic", meta=(ClampMin="1", Units="cm/s"))
	float KnockdownClosingSpeed = 575.f;

	UPROPERTY(EditDefaultsOnly, Category="Playground|Dynamic", meta=(ClampMin="0.1", Units="s"))
	float KnockdownSeconds = 0.78f;

	UPROPERTY(EditDefaultsOnly, Category="Playground|Dynamic", meta=(ClampMin="0", Units="s"))
	float RecoveryGraceSeconds = 0.95f;

	UPROPERTY(EditDefaultsOnly, Category="Playground|Dynamic", meta=(ClampMin="1", Units="cm"))
	float ObstacleProbe = 155.f;

private:
	struct FGuardFlight
	{
		TWeakObjectPtr<ACharacter> Source;
		FVector PreviousPosition;
		double StartedAt;
	};

	int32 GetGuardIndex(const ACharacter& Fighter) const;
	bool TryRelayGuardImpact(ACharacter& Source, const FVector& From, const FVector& To, double Now);
	bool ResolveDynamicHit(ACharacter& Target, const FVector& Direction, float Power, const AActor* Source,
		bool bCanInterrupt, bool bCanRelay, bool& bInterrupted, bool bGlancing = false);

	struct FRecovery
	{
		double DownUntil = 0.0;
		double BracedUntil = 0.0;
	};

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> CrateLead;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> PursuitCover;

	TMap<TWeakObjectPtr<const ACharacter>, FRecovery> Recovery;
	TArray<FGuardFlight, TInlineAllocator<2>> GuardFlights;
	double NextLaunchAt[2] = {};
	EScapegoatImpactPreset Preset = EScapegoatImpactPreset::Classic;
};
