#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "ScapegoatHUD.generated.h"

class SWidget;
class SButton;
class AKingdomJamCharacter;
class AScapegoatGameMode;
class UScapegoatAudio;
class UTexture2D;
class UFontFace;

UCLASS(Config=Game)
class AScapegoatMenuMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScapegoatMenuMode();
	static FName GetMenuMap();
	void PlayCourtyard() const;
	const UTexture2D* GetMenuBackdrop() const { return MenuBackdrop; }
	const UTexture2D* GetMenuCharacters() const { return MenuCharacters; }
	const UFontFace* GetMenuDisplayFace() const { return MenuDisplayFace; }

protected:
	virtual void StartPlay() override;

private:
	UPROPERTY(Config)
	bool bEnableGoatcatcherForPlay = false;

	UPROPERTY(Config)
	bool bUseCompactFestivalPacingForPlay = true;

	UPROPERTY()
	TObjectPtr<UScapegoatAudio> MenuAudio;

	UPROPERTY(EditDefaultsOnly, Category="Menu|Art")
	TObjectPtr<UTexture2D> MenuBackdrop;

	UPROPERTY(EditDefaultsOnly, Category="Menu|Art")
	TObjectPtr<UTexture2D> MenuCharacters;

	UPROPERTY(EditDefaultsOnly, Category="Menu|Art")
	TObjectPtr<UFontFace> MenuDisplayFace;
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
	TSharedRef<SWidget> BuildMenuScreen(EScapegoatScreen Screen, TSharedPtr<SButton>& FirstButton);
	TSharedRef<SWidget> BuildRoundScreen(EScapegoatScreen Screen, TSharedPtr<SButton>& FirstButton);
	void ResumeFestival();
	void RemoveScreen();
	void DrawFestivalStatus(const class AScapegoatFullGame& Festival, float Scale);
	void DrawFestivalHint(const class AScapegoatFullGame& Festival, const AKingdomJamCharacter& Goat, float Scale);
	void DrawRoyalFartStatus(const class AScapegoatFullGame& Festival, float Scale);
	void DrawStoryFrame(const class AScapegoatFullGame& Festival, const AActor& Goat, float Scale);
	void DrawBondTransfer(const AActor& King, const AActor& Goat, float Progress, float Damage, const FLinearColor& Color,
		float Scale, bool bWorldEffect, bool bPreview = false);
	void DrawFeedbackBursts(const AScapegoatGameMode& Mode, float Scale);
	void DrawSoftParticle(const FVector& Position, float Radius, const FLinearColor& Tint);
	void DrawCatapultEffects(const class AScapegoatFullGame& Full, float Scale);

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FeedbackBrush;

	TSharedPtr<SWidget> ScreenWidget;
	EScapegoatScreen ActiveScreen = EScapegoatScreen::None;
	double AirSlamHintEndsAt = -1.0;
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
