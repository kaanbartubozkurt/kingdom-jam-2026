#include "ScapegoatFestivalVfx.h"

#include "Engine/World.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

UScapegoatFestivalVfx::UScapegoatFestivalVfx()
{
	const auto Add = [this](EScapegoatVfx Effect, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Scapegoat/VFX/%s.%s"), Name, Name);
		Effects.Add(Effect, TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(Path)));
	};
	Add(EScapegoatVfx::BondTransfer, TEXT("NS_BondTransfer"));
	Add(EScapegoatVfx::LightImpact, TEXT("NS_LightImpact"));
	Add(EScapegoatVfx::HeavyImpact, TEXT("NS_HeavyImpact"));
	Add(EScapegoatVfx::GroundDust, TEXT("NS_GroundDust"));
	Add(EScapegoatVfx::ArmorSparks, TEXT("NS_ArmorSparks"));
	Add(EScapegoatVfx::FireSmoke, TEXT("NS_FireSmoke"));
	Add(EScapegoatVfx::WaterSplash, TEXT("NS_WaterSplash"));
	Add(EScapegoatVfx::ExtinguishSteam, TEXT("NS_ExtinguishSteam"));
	Add(EScapegoatVfx::RoyalConfetti, TEXT("NS_RoyalConfetti"));
}

void UScapegoatFestivalVfx::BeginPlay()
{
	Super::BeginPlay();
	if (!FApp::CanEverRender() || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (const auto& Effect : Effects)
	{
		if (UNiagaraSystem* System = Effect.Value.LoadSynchronous(); IsValid(System) && System->IsValid())
		{
			LoadedEffects.Add(Effect.Key, System);
		}
	}
}

bool UScapegoatFestivalVfx::HasEffect(EScapegoatVfx Effect) const
{
	return LoadedEffects.Contains(Effect);
}

UNiagaraComponent* UScapegoatFestivalVfx::Spawn(EScapegoatVfx Effect, const FVector& Origin)
{
	UNiagaraSystem* System = LoadedEffects.FindRef(Effect);
	if (!IsValid(System))
	{
		return nullptr;
	}
	ActiveEffects.RemoveAllSwap([](const TWeakObjectPtr<UNiagaraComponent>& Component)
	{
		return !Component.IsValid();
	}, EAllowShrinking::No);

	UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Origin,
		FRotator::ZeroRotator, FVector::OneVector, true, false, ENCPoolMethod::None, false);
	if (IsValid(Component))
	{
		ActiveEffects.Add(Component);
	}
	return Component;
}

bool UScapegoatFestivalVfx::Play(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier)
{
	if (Effect == EScapegoatVfx::ExtinguishSteam)
	{
		StopFire();
	}
	UNiagaraComponent* Component = Spawn(Effect, Origin);
	if (!IsValid(Component))
	{
		return false;
	}
	if (!FMath::IsNearlyEqual(SizeMultiplier, 1.f))
	{
		const FNiagaraParameterStore& Parameters = Component->GetAsset()->GetExposedParameters();
		for (const FName Name : {FName(TEXT("User.Scale")), FName(TEXT("User.AccentScale")), FName(TEXT("User.DetailScale"))})
		{
			const auto Size = Parameters.GetParameterOptionalValue<FVector2f>({FNiagaraTypeDefinition::GetVec2Def(), Name});
			if (Size.IsSet())
			{
				Component->SetVariableVec2(Name, FVector2D(Size.GetValue()) * SizeMultiplier);
			}
		}
	}
	Component->Activate();
	if (Effect == EScapegoatVfx::FireSmoke)
	{
		StopFire();
		ActiveFire = Component;
	}
	return true;
}

bool UScapegoatFestivalVfx::PlayBond(const FVector& Origin, const FVector& Target, const FLinearColor& Color)
{
	UNiagaraComponent* Component = Spawn(EScapegoatVfx::BondTransfer, Origin);
	if (!IsValid(Component))
	{
		return false;
	}
	const FVector Path = Target - Origin;
	Component->SetVariableVec3(TEXT("User.TravelVelocity"), Path / .40);
	Component->SetVariableVec3(TEXT("User.AccentVelocity"), Path / .43);
	Component->SetVariableVec3(TEXT("User.DetailVelocity"), Path / .45);
	const FLinearColor Violet(Color.R * .64f, Color.G * .30f, Color.B, Color.A);
	Component->SetVariableLinearColor(TEXT("User.Color"), Violet);
	Component->SetVariableLinearColor(TEXT("User.AccentColor"), Violet * FLinearColor(.75f, .74f, .87f));
	Component->SetVariableLinearColor(TEXT("User.DetailColor"), FMath::Lerp(Violet, FLinearColor::White, .18f));
	Component->Activate();
	return true;
}

void UScapegoatFestivalVfx::StopFire()
{
	if (UNiagaraComponent* Fire = ActiveFire.Get())
	{
		Fire->DestroyComponent();
	}
	ActiveFire.Reset();
}

void UScapegoatFestivalVfx::Stop()
{
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : ActiveEffects)
	{
		if (UNiagaraComponent* Component = Effect.Get())
		{
			Component->DestroyComponent();
		}
	}
	ActiveEffects.Reset();
	ActiveFire.Reset();
}

void UScapegoatFestivalVfx::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Stop();
	LoadedEffects.Reset();
	Super::EndPlay(EndPlayReason);
}
