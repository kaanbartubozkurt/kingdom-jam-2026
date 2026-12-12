#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ScapegoatHUD.generated.h"

class SWidget;
class AScapegoatGameMode;
class UScapegoatAudio;
class UTexture2D;

UCLASS()
class AScapegoatMenuMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScapegoatMenuMode();
	static FName GetMenuMap();

protected:
	virtual void StartPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UScapegoatAudio> MenuAudio;
};

enum class EScapegoatScreen : uint8
{
	None,
	Main,
	Controls,
	Paused,
	Victory,
	Defeat
};

UCLASS()
class AScapegoatHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void PauseFestival();

private:
	void ShowScreen(EScapegoatScreen Screen);
	void ResumeFestival();
	void RemoveScreen();
	void DrawFestivalStatus(const class AScapegoatFullGame& Festival, float Scale);
	void DrawFestivalHint(const class AScapegoatFullGame& Festival, float Scale);
	void DrawBondTransfer(const AActor& King, const AActor& Goat, float Progress, float Damage, const FLinearColor& Color, float Scale);
	void DrawFeedbackBursts(const AScapegoatGameMode& Mode, float Scale);
	void DrawSoftParticle(const FVector& Position, float Radius, const FLinearColor& Tint);
	void DrawCatapultEffects(const class AScapegoatFullGame& Full, float Scale);

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FeedbackBrush;

	TSharedPtr<SWidget> ScreenWidget;
	EScapegoatScreen ActiveScreen = EScapegoatScreen::None;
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
