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
	virtual const ACharacter* GetSecondGuard() const override { return SecondGuard; }
	virtual const TCHAR* GetArenaPhaseName() const override { return TEXT("PHYSICAL PLAYGROUND"); }
	virtual bool IsGuardDemonstration() const override { return false; }
	virtual bool CanApproachStation() const override { return false; }
	virtual bool CanBeginWarning() const override { return false; }
	const TCHAR* GetImpactPresetName() const;
	const AActor* GetCrateLead() const;

protected:
	virtual FTransform GetGoatStart() const override;
	virtual void SpawnArena() override;
	virtual void UpdateGuards() override;
	virtual void OnKingPhaseChanged() override {}
	virtual FString GetArenaOptions() const override;
	virtual bool TryLaunchGuard(ACharacter& GuardTarget, const FVector& LaunchVelocity) override;

private:
	struct FGuardFlight
	{
		TWeakObjectPtr<ACharacter> Source;
		FVector PreviousPosition;
		double StartedAt;
	};

	int32 GetGuardIndex(const ACharacter& Fighter) const;
	bool TryRelayGuardImpact(ACharacter& Source, const FVector& From, const FVector& To, double Now);

	UPROPERTY(Transient)
	TObjectPtr<ACharacter> SecondGuard;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> CrateLead;

	TArray<FGuardFlight, TInlineAllocator<2>> GuardFlights;
	double NextLaunchAt[2] = {};
	EScapegoatImpactPreset Preset = EScapegoatImpactPreset::Classic;
};
