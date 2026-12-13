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
	Add(EScapegoatVfx::RoyalGas, TEXT("NS_RoyalFart"));
	Add(EScapegoatVfx::SlamDescent, TEXT("NS_BondTransfer"));
	Add(EScapegoatVfx::SlamDust, TEXT("NS_GroundDust"));
	Add(EScapegoatVfx::ChainImpact, TEXT("NS_HeavyImpact"));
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

UNiagaraComponent* UScapegoatFestivalVfx::Spawn(EScapegoatVfx Effect, const FVector& Origin, const FRotator& Rotation)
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
		Rotation, FVector::OneVector, true, false, ENCPoolMethod::None, false);
	if (IsValid(Component))
	{
		ActiveEffects.Add(Component);
	}
	return Component;
}

bool UScapegoatFestivalVfx::Play(EScapegoatVfx Effect, const FVector& Origin, float SizeMultiplier,
	const FRotator& Rotation)
{
	if (Effect == EScapegoatVfx::ExtinguishSteam)
	{
		StopFire();
	}
	UNiagaraComponent* Component = Spawn(Effect, Origin, Rotation);
	if (!IsValid(Component))
	{
		return false;
	}
	const FNiagaraParameterStore& Parameters = Component->GetAsset()->GetExposedParameters();
	const auto TuneLayer = [&](const TCHAR* Prefix, FVector2D Scale, float Opacity, float Duration, float Count)
	{
		const FString User = FString(TEXT("User.")) + Prefix;
		const FName SizeName(User + TEXT("Scale"));
		if (const auto Size = Parameters.GetParameterOptionalValue<FVector2f>({FNiagaraTypeDefinition::GetVec2Def(), SizeName}))
		{
			Component->SetVariableVec2(SizeName, FVector2D(Size.GetValue()) * Scale * SizeMultiplier);
		}
		const FName TintName(User + TEXT("Color"));
		if (const auto Tint = Parameters.GetParameterOptionalValue<FLinearColor>({FNiagaraTypeDefinition::GetColorDef(), TintName}))
		{
			Component->SetVariableLinearColor(TintName, Tint.GetValue().CopyWithNewOpacity(Tint.GetValue().A * Opacity));
		}
		const FName DurationName(User + TEXT("Duration"));
		if (const auto Life = Parameters.GetParameterOptionalValue<float>({FNiagaraTypeDefinition::GetFloatDef(), DurationName}))
		{
			Component->SetVariableFloat(DurationName, Life.GetValue() * Duration);
		}
		const FName IntensityName(User + TEXT("Intensity"));
		if (const auto Intensity = Parameters.GetParameterOptionalValue<int32>({FNiagaraTypeDefinition::GetIntDef(), IntensityName}))
		{
			Component->SetVariableInt(IntensityName, FMath::Max(1, FMath::RoundToInt(Intensity.GetValue() * Count)));
		}
	};
	switch (Effect)
	{
	case EScapegoatVfx::LightImpact:
		TuneLayer(TEXT(""), FVector2D(.62), .61f, .78f, .78f);
		TuneLayer(TEXT("Accent"), FVector2D(.68), .62f, .80f, .72f);
		break;
	case EScapegoatVfx::HeavyImpact:
	case EScapegoatVfx::ChainImpact:
		TuneLayer(TEXT(""), FVector2D(.50), .47f, .66f, 1.f);
		TuneLayer(TEXT("Accent"), FVector2D(.72), .68f, .82f, Effect == EScapegoatVfx::ChainImpact ? 1.f : .70f);
		TuneLayer(TEXT("Detail"), FVector2D(.69, .50), .35f, .78f, .58f);
		break;
	case EScapegoatVfx::ArmorSparks:
		TuneLayer(TEXT(""), FVector2D(.72), .74f, .84f, .84f);
		TuneLayer(TEXT("Accent"), FVector2D(.70), .70f, .83f, .74f);
		break;
	case EScapegoatVfx::SlamDust:
		TuneLayer(TEXT(""), FVector2D(1.02, .44), .63f, .72f, .85f);
		TuneLayer(TEXT("Accent"), FVector2D(.80, .56), .76f, .82f, 1.f);
		break;
	case EScapegoatVfx::SlamDescent:
		for (const TCHAR* Layer : {TEXT(""), TEXT("Accent"), TEXT("Detail")})
		{
			TuneLayer(Layer, FVector2D(.24, 1.0), .76f, .39f, .46f);
		}
		Component->SetVariableVec3(TEXT("User.TravelVelocity"), FVector(0, 0, 195));
		Component->SetVariableVec3(TEXT("User.AccentVelocity"), FVector(36, 16, 215));
		Component->SetVariableVec3(TEXT("User.DetailVelocity"), FVector(-32, -20, 190));
		Component->SetVariableLinearColor(TEXT("User.Color"), FLinearColor(1.f, .88f, .67f, .75f));
		Component->SetVariableLinearColor(TEXT("User.AccentColor"), FLinearColor(1.f, .75f, .45f, .62f));
		Component->SetVariableLinearColor(TEXT("User.DetailColor"), FLinearColor(1.f, .95f, .79f, .73f));
		break;
	default:
		if (!FMath::IsNearlyEqual(SizeMultiplier, 1.f))
		{
			for (const TCHAR* Layer : {TEXT(""), TEXT("Accent"), TEXT("Detail")})
			{
				TuneLayer(Layer, FVector2D(1), 1.f, 1.f, 1.f);
			}
		}
		break;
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
