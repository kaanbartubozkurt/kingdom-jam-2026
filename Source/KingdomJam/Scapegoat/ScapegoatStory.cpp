#include "ScapegoatFullGame.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatGoatAnimation.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"

namespace
{
	constexpr double OpeningDuration = 11.0;
	constexpr double OpeningImpactAt = 3.10;
	constexpr double OpeningBondDuration = 1.35;
	constexpr double EndingDuration = 2.85;
	const FName StoryStageTag(TEXT("ScapegoatStoryStage"));
}

bool AScapegoatFullGame::WantsOpening() const
{
	return bStory && !bSkipOpening && King->HasRoyalPresentation()
		&& Cast<UScapegoatGoatAnimation>(Goat->GetMesh()->GetAnimInstance());
}

bool AScapegoatFullGame::StageStoryScene()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!IsValid(Player) || !Player->IsLocalController() || !IsValid(Goat) || !IsValid(King)
		|| !King->HasRoyalPresentation() || !Cast<UScapegoatGoatAnimation>(Goat->GetMesh()->GetAnimInstance()))
	{
		return false;
	}
	StoryCamera = GetWorld()->SpawnActor<ACameraActor>();
	if (!IsValid(StoryCamera))
	{
		return false;
	}
	const FTransform Spawn = GetGoatStart();
	const bool bOpening = GetRoundState() == EScapegoatRound::Opening;
	FRotator StageFacing = Spawn.Rotator();
	if (!bOpening && Stage != EScapegoatFinaleStage::Dormant)
	{
		// Frame the cast from the courtyard side once the catapult occupies the entrance.
		StageFacing.Yaw += 180.f;
	}
	StoryStage = FTransform(StageFacing, Spawn.TransformPositionNoScale(FVector(205.f, 0.f, 0.f)));
	for (TActorIterator<AActor> Actor(GetWorld()); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(StoryStageTag))
		{
			const float Yaw = Actor->GetActorRotation().Yaw;
			StoryStage = FTransform(FRotator(0.f, Yaw, 0.f), Actor->GetActorLocation());
			break;
		}
	}
	StoryStage.SetLocation(AtFloor(StoryStage.GetLocation(), 0.f));
	if (bOpening)
	{
		OpeningGoatStart = Goat->GetActorTransform();
		OpeningKingStart = King->GetActorTransform();
		OpeningControlRotation = Player->GetControlRotation();
		bOpeningGoatCollision = Goat->GetActorEnableCollision();
		bOpeningKingCollision = King->GetActorEnableCollision();
	}

	Player->SetCinematicMode(true, false, false, true, true);
	Player->FlushPressedKeys();
	Goat->StopJumping();
	Goat->GetCharacterMovement()->StopMovementImmediately();
	Goat->GetCharacterMovement()->DisableMovement();
	Goat->SetActorEnableCollision(false);
	King->SetScriptedRide(true);
	const float Yaw = StoryStage.Rotator().Yaw;
	const FVector StagedGoat = StoryStage.TransformPositionNoScale(FVector(-8.f, -80.f, 0.f));
	const FVector StagedKing = StoryStage.TransformPositionNoScale(FVector(20.f, 68.f, 0.f));
	const float GoatHeight = Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float RoyalHeight = King->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Goat->SetActorLocationAndRotation(AtFloor(StagedGoat, GoatHeight), FRotator(0.f, Yaw + 156.f, 0.f),
		false, nullptr, ETeleportType::TeleportPhysics);
	King->SetActorLocationAndRotation(AtFloor(StagedKing, RoyalHeight), FRotator(0.f, Yaw + 191.f, 0.f),
		false, nullptr, ETeleportType::TeleportPhysics);
	UCameraComponent& Camera = *StoryCamera->GetCameraComponent();
	Camera.bConstrainAspectRatio = false;
	Camera.PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera.PostProcessSettings.MotionBlurAmount = bOpening ? 0.f : PrototypeMotionBlur;
	Player->SetViewTarget(StoryCamera);
	return true;
}

void AScapegoatFullGame::SetStoryShot(float Side, float Distance, float Height, float LookSide, float LookHeight, float FieldOfView)
{
	const FVector Eye = StoryStage.TransformPositionNoScale(FVector(-Distance, Side, Height));
	const FVector Look = StoryStage.TransformPositionNoScale(FVector(10.f, LookSide, LookHeight));
	StoryCamera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
	StoryCamera->GetCameraComponent()->SetFieldOfView(FieldOfView);
}

double AScapegoatFullGame::GetOpeningElapsed() const
{
	return GetWorld()->GetTimeSeconds() - OpeningStartedAt;
}

bool AScapegoatFullGame::GetOpeningBond(float& Progress, FLinearColor& Color) const
{
	const double Age = GetOpeningElapsed() - OpeningImpactAt;
	if (GetRoundState() != EScapegoatRound::Opening || Age < 0.0 || Age >= OpeningBondDuration)
	{
		return false;
	}
	Progress = Age / OpeningBondDuration;
	Color = BondColor;
	return true;
}

void AScapegoatFullGame::TickOpening(double Elapsed)
{
	if (Elapsed >= OpeningDuration)
	{
		SkipOpening();
		return;
	}
	// Bring both characters into the shot before the bond plays, without cutting on the reactions.
	const float Push = FMath::SmoothStep(0.0, OpeningImpactAt, Elapsed);
	const float Reveal = FMath::SmoothStep(2.35, OpeningImpactAt, Elapsed);
	const float Settle = FMath::SmoothStep(6.7, 7.25, Elapsed);
	SetStoryShot(FMath::Lerp(FMath::Lerp(6.f, -18.f, Reveal), -37.f, Settle),
		FMath::Lerp(FMath::Lerp(363.f - 16.f * Push, 401.f, Reveal), 410.f, Settle),
		FMath::Lerp(140.f, 147.f, Settle), FMath::Lerp(FMath::Lerp(18.f, 0.f, Reveal), 4.f, Settle),
		FMath::Lerp(FMath::Lerp(92.f, 88.f, Reveal), 92.f, Settle), FMath::Lerp(59.f, 61.f, Settle));
	if (!bOpeningImpact && Elapsed >= OpeningImpactAt)
	{
		bOpeningImpact = true;
		PresentBondVfx();
		King->PresentRoyalAction(EScapegoatKingAction::LightHit);
		UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Damage);
		RoundAudio->PlayEffect(EScapegoatCue::KingImpact, .7f);
		RoundAudio->PlayEffect(EScapegoatCue::BondTransfer, .8f);
		RoundAudio->PlayEffect(EScapegoatCue::GoatPain, .52f, .98f);
	}
	if (!bOpeningBoast && Elapsed >= 5.2)
	{
		bOpeningBoast = true;
		King->PresentRoyalAction(EScapegoatKingAction::Celebration, 2.35f);
		UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Bleat);
	}
}

void AScapegoatFullGame::SkipOpening()
{
	if (GetRoundState() != EScapegoatRound::Opening)
	{
		return;
	}
	StopFestivalVfx();
	const bool bHadScene = IsValid(StoryCamera);
	if (bHadScene)
	{
		Goat->GetMesh()->GetAnimInstance()->Montage_Stop(0.f);
		King->GetMesh()->GetAnimInstance()->Montage_Stop(0.f);
		Goat->SetActorTransform(OpeningGoatStart, false, nullptr, ETeleportType::TeleportPhysics);
		King->SetActorTransform(OpeningKingStart, false, nullptr, ETeleportType::TeleportPhysics);
		Goat->SetActorEnableCollision(bOpeningGoatCollision);
		Goat->GetCharacterMovement()->SetDefaultMovementMode();
		King->SetScriptedRide(false);
		King->SetActorEnableCollision(bOpeningKingCollision);
		if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
		{
			Player->SetViewTarget(Goat);
			Player->SetControlRotation(OpeningControlRotation);
			Player->SetCinematicMode(false, false, false, true, true);
			Player->FlushPressedKeys();
		}
		StoryCamera->Destroy();
		StoryCamera = nullptr;
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG27C opening ended at %.2fs"), GetOpeningElapsed());
	StartRound(!bHadScene);
	BeginFestivalDay(1, GetElapsed());
}

void AScapegoatFullGame::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFinaleView();
	if (IsValid(Goatcatcher) && GetRoundState() != EScapegoatRound::Playing)
	{
		RetireGoatcatcher();
	}
	if (GetRoundState() == EScapegoatRound::Opening && IsValid(StoryCamera))
	{
		TickOpening(GetOpeningElapsed());
	}
	else if (bStory && (GetRoundState() == EScapegoatRound::Victory || GetRoundState() == EScapegoatRound::Defeat))
	{
		TickEnding(GetWorld()->GetTimeSeconds());
	}
}

bool AScapegoatFullGame::IsShowingEndingPresentation() const
{
	return EndingStartedAt >= 0.0 && IsValid(StoryCamera)
		&& GetWorld()->GetTimeSeconds() - EndingStartedAt < EndingDuration;
}

bool AScapegoatFullGame::IsEndingPresentationPending() const
{
	return bStory && (EndingStartedAt < 0.0 || IsShowingEndingPresentation());
}

void AScapegoatFullGame::TickEnding(double Now)
{
	const bool bVictory = GetRoundState() == EScapegoatRound::Victory;
	if (EndingStartedAt < 0.0)
	{
		float BondProgress = 0.f;
		FLinearColor Color;
		if (GetBondVisual(BondProgress, Color))
		{
			return;
		}
		EndingStartedAt = Now;
		if (!StageStoryScene())
		{
			return;
		}
		EndingGoatMesh = Goat->GetMesh()->GetRelativeTransform();
		SetStoryShot(-22.f, 438.f, 144.f, bVictory ? 0.f : -18.f, 83.f, 60.f);
		King->PresentRoyalAction(bVictory ? EScapegoatKingAction::Celebration : EScapegoatKingAction::Speech, 2.25f);
		if (!bVictory)
		{
			UScapegoatGoatAnimation::PlayFor(*Goat, EScapegoatGoatAction::Damage);
		}
	}
	if (!IsShowingEndingPresentation())
	{
		return;
	}

	const double Age = Now - EndingStartedAt;
	if (!bEndingGoatBeat && Age >= .52)
	{
		bEndingGoatBeat = true;
		UScapegoatGoatAnimation::PlayFor(*Goat, bVictory ? EScapegoatGoatAction::Bleat : EScapegoatGoatAction::Land);
	}
	const float Ease = FMath::SmoothStep(.52, 1.24, Age);
	FTransform Pose = EndingGoatMesh;
	const FVector LeanAxis = bVictory ? FVector::RightVector : FVector::ForwardVector;
	Pose.SetRotation(FQuat(LeanAxis, FMath::DegreesToRadians((bVictory ? 7.f : -78.f) * Ease)) * Pose.GetRotation());
	Pose.AddToTranslation(FVector(0.f, (bVictory ? 0.f : 20.f) * Ease, (bVictory ? 0.f : 23.f) * Ease));
	Goat->GetMesh()->SetRelativeTransform(Pose);
}
