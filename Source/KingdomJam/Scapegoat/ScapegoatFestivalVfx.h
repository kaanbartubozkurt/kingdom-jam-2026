#pragma once

#include "Components/ActorComponent.h"
#include "ScapegoatFestivalVfx.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

UENUM()
enum class EScapegoatVfx : uint8
{
	BondTransfer,
	LightImpact,
	HeavyImpact,
	GroundDust,
	ArmorSparks,
	FireSmoke,
	WaterSplash,
	ExtinguishSteam,
	RoyalConfetti
};

UCLASS()
class UScapegoatFestivalVfx : public UActorComponent
{
	GENERATED_BODY()

public:
	UScapegoatFestivalVfx();
	bool HasEffect(EScapegoatVfx Effect) const;
	bool Play(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier = 1.f);
	bool PlayBond(const FVector& Origin, const FVector& Target, const FLinearColor& Color);
	void Stop();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UNiagaraComponent* Spawn(EScapegoatVfx Effect, const FVector& Origin);
	void StopFire();

	UPROPERTY(EditDefaultsOnly, Category="Festival VFX")
	TMap<EScapegoatVfx, TSoftObjectPtr<UNiagaraSystem>> Effects;

	UPROPERTY(Transient)
	TMap<EScapegoatVfx, TObjectPtr<UNiagaraSystem>> LoadedEffects;

	TArray<TWeakObjectPtr<UNiagaraComponent>, TInlineAllocator<12>> ActiveEffects;
	TWeakObjectPtr<UNiagaraComponent> ActiveFire;
};
