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
	RoyalConfetti,
	RoyalGas,
	SlamDescent,
	SlamDust,
	ChainImpact
};

UCLASS()
class UScapegoatFestivalVfx : public UActorComponent
{
	GENERATED_BODY()

public:
	UScapegoatFestivalVfx();
	bool Play(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier = 1.f,
		const FRotator& Rotation = FRotator::ZeroRotator);
	bool PlayBond(const FVector& Origin, const FVector& Target, const FLinearColor& Color);
	void Stop();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UNiagaraComponent* Spawn(EScapegoatVfx Effect, const FVector& Origin,
		const FRotator& Rotation = FRotator::ZeroRotator);
	void StopFire();

	UPROPERTY(EditDefaultsOnly, Category="Festival VFX")
	TMap<EScapegoatVfx, TSoftObjectPtr<UNiagaraSystem>> Effects;

	UPROPERTY(Transient)
	TMap<EScapegoatVfx, TObjectPtr<UNiagaraSystem>> LoadedEffects;

	TArray<TWeakObjectPtr<UNiagaraComponent>, TInlineAllocator<12>> ActiveEffects;
	TWeakObjectPtr<UNiagaraComponent> ActiveFire;
};
