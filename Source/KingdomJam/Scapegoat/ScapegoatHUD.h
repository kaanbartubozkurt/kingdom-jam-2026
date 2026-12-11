#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/HUD.h"
#include "ScapegoatHUD.generated.h"

UCLASS()
class AScapegoatHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBondTransfer(const AActor& King, const AActor& Goat, float Progress, float Damage, const FLinearColor& Color, float Scale);
	void DrawCatapultEffects(const class AScapegoatFullGame& Full, float Scale);
};

UCLASS()
class UScapegoatImpactShake : public UCameraModifier
{
	GENERATED_BODY()

public:
	void Play(float Degrees, float Seconds);
	virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV) override;

private:
	float Amplitude = 0.f;
	float Duration = 0.f;
	float Elapsed = 0.f;
};
