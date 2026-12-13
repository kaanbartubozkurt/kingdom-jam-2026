#include "ScapegoatFullGame.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	constexpr double LandingHoldSeconds = 1.35;
}

UTextureRenderTarget2D* AScapegoatFullGame::GetFinaleView() const
{
	return IsValid(FinaleCamera) ? FinaleRenderTarget.Get() : nullptr;
}

void AScapegoatFullGame::StartFinaleView()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!bLongCatapult || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("NullRHI"))
		|| !IsValid(Player) || !Player->IsLocalController())
	{
		return;
	}

	FinaleCamera = GetWorld()->SpawnActor<ASceneCapture2D>();
	if (!IsValid(FinaleCamera))
	{
		return;
	}

	FinaleRenderTarget = NewObject<UTextureRenderTarget2D>(this);
	FinaleRenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	FinaleRenderTarget->ClearColor = FLinearColor::Black;
	FinaleRenderTarget->InitAutoFormat(640, 360);
	USceneCaptureComponent2D& Capture = *FinaleCamera->GetCaptureComponent2D();
	Capture.TextureTarget = FinaleRenderTarget;
	Capture.CaptureSource = SCS_FinalColorLDR;
	Capture.bCaptureEveryFrame = true;
	Capture.bCaptureOnMovement = false;
	Capture.MaxViewDistanceOverride = 9500.f;
	Capture.ShowFlags.SetMotionBlur(false);
	UpdateFinaleView();
}

void AScapegoatFullGame::UpdateFinaleView()
{
	if (!IsValid(FinaleCamera))
	{
		return;
	}
	const bool bFlight = Stage == EScapegoatFinaleStage::Flight;
	const bool bLanding = Stage == EScapegoatFinaleStage::Landed
		&& GetWorld()->GetTimeSeconds() - CatapultBurstAt < LandingHoldSeconds;
	if (GetRoundState() == EScapegoatRound::Restarting || (!bFlight && !bLanding))
	{
		FinaleCamera->Destroy();
		FinaleCamera = nullptr;
		FinaleRenderTarget = nullptr;
		return;
	}

	const float Progress = bFlight ? GetFlightProgress() : 1.f;
	const FVector Forward = (FlightEnd - FlightStart).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float Dolly = FMath::SmoothStep(.07f, .8f, Progress);
	const FVector Subject = GetFlightPosition(Progress);
	const FVector Eye = Subject - Forward * FMath::Lerp(425.f, 295.f, Dolly) - Right * 425.f
		+ FVector(0, 0, FMath::Lerp(155.f, 195.f, Dolly));
	const FVector LookAt = Subject + Forward * 48.f + FVector(0, 0, 13);
	FinaleCamera->SetActorLocationAndRotation(Eye, (LookAt - Eye).Rotation());
	FinaleCamera->GetCaptureComponent2D()->FOVAngle = FMath::Lerp(56.f, 49.f, Dolly);
}
