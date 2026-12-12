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
	virtual bool ResolveGuardRelay(ACharacter& Source, ACharacter& Receiver, const FVector& Direction) override;

private:
	int32 GetGuardIndex(const ACharacter& Fighter) const;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> CrateLead;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> PursuitCover;

	double NextLaunchAt[2] = {};
	EScapegoatImpactPreset Preset = EScapegoatImpactPreset::Classic;
};
