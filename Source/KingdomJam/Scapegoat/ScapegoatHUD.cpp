#include "ScapegoatHUD.h"

#include "Camera/CameraTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKing.h"

void UScapegoatImpactShake::Play(float Degrees, float Seconds)
{
	Amplitude = Degrees;
	Duration = Seconds;
	Elapsed = 0.f;
}

bool UScapegoatImpactShake::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	if (Elapsed < Duration)
	{
		const float Phase = Elapsed / Duration;
		const float Strength = Amplitude * FMath::Square(1.f - Phase);
		InOutPOV.Rotation.Pitch += FMath::Cos(Phase * 2.f * PI) * Strength;
		InOutPOV.Rotation.Roll += FMath::Sin(Phase * 2.f * PI) * Strength * 0.55f;
		Elapsed += DeltaTime;
	}
	return false;
}

void AScapegoatHUD::DrawBondTransfer(const AActor& King, const AActor& Goat, float Progress,
	const FLinearColor& Color, float Scale)
{
	const FVector Source = Project(King.GetActorLocation() + FVector(0.f, 0.f, 48.f), false);
	const FVector Target = Project(Goat.GetActorLocation() + FVector(0.f, 0.f, 24.f), false);
	const double Margin = 24.0 * Scale;
	const double W = Canvas->ClipX;
	const double H = Canvas->ClipY;
	const auto Clip = [&](const FVector& Screen)
	{
		return FVector2D(FMath::Clamp(Screen.X, Margin, W - Margin), FMath::Clamp(Screen.Y, Margin, H - Margin));
	};
	FVector2D Start = Clip(Source);
	if (Source.Z <= 0.f)
	{
		const FRotator View = GetOwningPlayerController()->GetControlRotation();
		const FVector Right = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
		const bool bKingOnRight = FVector::DotProduct(Right, King.GetActorLocation() - Goat.GetActorLocation()) >= 0.f;
		Start = FVector2D(bKingOnRight ? W - Margin : Margin, H * 0.44);
	}
	const FVector2D End = Clip(Target);
	const FVector2D Bend = (Start + End) * 0.5 - FVector2D(0.0, 62.0 * Scale);
	const auto Arc = [&](double T)
	{
		return FMath::Lerp(FMath::Lerp(Start, Bend, T), FMath::Lerp(Bend, End, T), T);
	};

	const float Fade = 1.f - FMath::SmoothStep(0.55f, 1.f, Progress);
	const float Pulse = FMath::Clamp(Progress * 1.65f, 0.f, 1.f);
	const FLinearColor Glow = Color.CopyWithNewOpacity(0.26f * Fade);
	const FLinearColor Core = FMath::Lerp(Color, FLinearColor::White, 0.55f).CopyWithNewOpacity(Fade);
	FVector2D Previous = Start;
	for (int32 Segment = 1; Segment <= 14; ++Segment)
	{
		const FVector2D Next = Arc(Pulse * Segment / 14.f);
		DrawLine(Previous.X, Previous.Y, Next.X, Next.Y, Glow, 7.f * Scale);
		DrawLine(Previous.X, Previous.Y, Next.X, Next.Y, Core, 2.f * Scale);
		Previous = Next;
	}
	const FVector2D Direction = (Arc(Pulse) - Arc(FMath::Max(0.f, Pulse - 0.07f))).GetSafeNormal();
	const FVector2D Wing(-Direction.Y, Direction.X);
	for (float Side : { -1.f, 1.f })
	{
		const FVector2D Tip = Previous + Direction * (5.0 * Scale);
		const FVector2D Tail = Previous + (Wing * Side - Direction) * (8.0 * Scale);
		DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, Core, 2.5f * Scale);
	}
}

void AScapegoatHUD::DrawHUD()
{
	Super::DrawHUD();
	const AScapegoatGameMode* Prototype = GetWorld()->GetAuthGameMode<AScapegoatGameMode>();
	const AKingdomJamCharacter* Goat = Cast<AKingdomJamCharacter>(GetOwningPawn());
	if (!Canvas || !Prototype || !Goat)
	{
		return;
	}

	const FLinearColor Panel(0.016f, 0.023f, 0.034f, 0.91f);
	const FLinearColor Cream(1.f, 0.95f, 0.85f);
	const FLinearColor Muted(0.67f, 0.75f, 0.83f);
	const FLinearColor Gold(1.f, 0.74f, 0.24f);
	const FLinearColor Alert(1.f, 0.28f, 0.17f);
	const FLinearColor Mint(0.38f, 0.97f, 0.77f);
	const FLinearColor Violet(0.88f, 0.63f, 1.f);
	const bool bCourtyard = Prototype->UsesSpatialDemonstrations();
	const AScapegoatFullGame* Full = Cast<AScapegoatFullGame>(Prototype);
	const EScapegoatFinaleStage Finale = Full ? Full->GetFinaleStage() : EScapegoatFinaleStage::Dormant;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float S = FMath::Clamp(W / 1280.f, 0.64f, 1.5f);
	const float Margin = 24.f * S;
	const float CenterX = W * 0.5f;
	const float CenterY = H * 0.5f;
	UFont* Font = GEngine->GetMediumFont();

	auto CenterText = [&](const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
	{
		float Width = 0.f;
		float Height = 0.f;
		GetTextSize(Text, Width, Height, Font, Scale * S);
		DrawText(Text, Color, X - Width * 0.5f, Y, Font, Scale * S);
	};

	const float PanelWidth = 234.f * S;
	DrawRect(Panel, Margin, Margin, PanelWidth, 93.f * S);
	DrawRect(Gold, Margin, Margin, 3.f * S, 93.f * S);
	DrawText(TEXT("SCAPEGOAT"), Gold, Margin + 13.f * S, Margin + 8.f * S, Font, 0.82f * S);
	DrawText(FString::Printf(TEXT("Goat health  %d HP"), FMath::CeilToInt(Goat->GetScapegoatHealth())),
		Cream, Margin + 13.f * S, Margin + 30.f * S, Font, 1.18f * S);
	const float Health = Prototype->GetHealthFraction();
	const float BarWidth = PanelWidth - 26.f * S;
	DrawRect(FLinearColor(0.15f, 0.2f, 0.25f), Margin + 13.f * S, Margin + 66.f * S, BarWidth, 10.f * S);
	const EScapegoatGoatCondition Condition = Prototype->GetGoatCondition();
	const FLinearColor HealthColor = Full
		? (Condition == EScapegoatGoatCondition::Healthy ? Mint : Condition == EScapegoatGoatCondition::Bruised ? Gold : Alert)
		: Health > 0.25f ? Mint : Alert;
	DrawRect(HealthColor, Margin + 13.f * S, Margin + 66.f * S, BarWidth * Health, 10.f * S);

	const int32 Seconds = FMath::CeilToInt(Prototype->GetTimeRemaining());
	const float TimerX = W - Margin - 73.f * S;
	DrawRect(Panel, TimerX - 73.f * S, Margin, 146.f * S, 72.f * S);
	CenterText(TEXT("TIME LEFT"), TimerX, Margin + 8.f * S, Muted, 0.82f);
	CenterText(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60),
		TimerX, Margin + 29.f * S, Seconds <= 10 ? Alert : Cream, 1.5f);

	if (Full && Full->GetFestivalDay() > 0)
	{
		const bool bDayOpening = Full->GetFestivalTransitionRemaining() > 0.f;
		const float BannerY = Margin + 62.f * S;
		DrawRect(Panel, CenterX - 190.f * S, BannerY, 380.f * S, 35.f * S);
		if (bDayOpening)
		{
			DrawRect(Gold, CenterX - 190.f * S, BannerY, 380.f * S, 2.f * S);
		}
		CenterText(FString::Printf(TEXT("DAY %d  /  %s"), Full->GetFestivalDay(), *Full->GetFestivalEventTitle().ToString()),
			CenterX, BannerY + 6.f * S, bDayOpening ? Gold : Cream, bDayOpening ? 1.18f : 1.0f);
	}

	const float ControlsWidth = bCourtyard ? 570.f : 480.f;
	DrawRect(Panel, CenterX - ControlsWidth * S / 2.f, H - 55.f * S, ControlsWidth * S, 32.f * S);
	CenterText(bCourtyard ? TEXT("WASD  Move    LShift  Sprint    Space  Jump    LMB  Headbutt    Q  Bleat    R  Restart")
		: TEXT("WASD  Move    Space  Jump    LMB  Headbutt    Q  Bleat    R  Restart"),
		CenterX, H - 49.f * S, Cream, 0.9f);

	const AScapegoatKing* King = Prototype->GetKing();
	float BondProgress = 0.f;
	FLinearColor BondColor;
	if (IsValid(King) && Prototype->GetBondVisual(BondProgress, BondColor))
	{
		DrawBondTransfer(*King, *Goat, BondProgress, BondColor, S);
	}

	if (Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		const bool bWin = Prototype->GetRoundState() == EScapegoatRound::Victory;
		const bool bRestarting = Prototype->GetRoundState() == EScapegoatRound::Restarting;
		if (Full && !bRestarting)
		{
			DrawRect(Panel, CenterX - 230.f * S, CenterY - 79.f * S, 460.f * S, 150.f * S);
			CenterText(TEXT("SCAPEGOAT"), CenterX, CenterY - 67.f * S, Gold, 2.45f);
			CenterText(bWin ? TEXT("VICTORY") : TEXT("DEFEAT"), CenterX, CenterY - 15.f * S, bWin ? Mint : Alert, 1.45f);
			CenterText(bWin ? TEXT("The king lives. So does the goat.") : TEXT("The bond took the goat's last HP."),
				CenterX, CenterY + 16.f * S, Cream, 1.f);
			CenterText(TEXT("Press R to play again"), CenterX, CenterY + 41.f * S, Muted, 0.9f);
			return;
		}
		DrawRect(Panel, CenterX - 210.f * S, CenterY - 55.f * S, 420.f * S, 111.f * S);
		CenterText(bRestarting ? TEXT("RESTARTING") : (bWin ? TEXT("VICTORY") : TEXT("DEFEAT")),
			CenterX, CenterY - 44.f * S, bWin ? Mint : Alert, 2.15f);
		if (!bRestarting)
		{
			CenterText(bWin ? TEXT("You survived the king's demonstrations.") : TEXT("The damage bond drained your health."),
				CenterX, CenterY + 1.f * S, Cream, 1.f);
			CenterText(TEXT("Press R to play again"), CenterX, CenterY + 25.f * S, Muted, 0.9f);
		}
		return;
	}

	const FLinearColor Reticle = Prototype->CanHeadbutt() ? Cream : Muted.CopyWithNewOpacity(0.45f);
	DrawRect(Reticle, CenterX - 1.f * S, CenterY - 5.f * S, 2.f * S, 10.f * S);
	DrawRect(Reticle, CenterX - 5.f * S, CenterY - 1.f * S, 10.f * S, 2.f * S);
	const float Impact = Prototype->GetImpactFlash();
	if (Impact > 0.f)
	{
		const bool bStrong = Prototype->WasLastImpactStrong();
		const FLinearColor Spark = (bStrong ? Gold : Mint).CopyWithNewOpacity(Impact);
		const float Reach = bStrong ? 23.f : 16.f;
		const float Thickness = bStrong ? 3.f : 2.f;
		for (float X : { -1.f, 1.f })
		{
			for (float Y : { -1.f, 1.f })
			{
				DrawLine(CenterX + X * 7.f * S, CenterY + Y * 7.f * S,
					CenterX + X * Reach * S, CenterY + Y * Reach * S, Spark, Thickness * S);
			}
		}
	}

	DrawRect(Panel, CenterX - 224.f * S, H - 91.f * S, 448.f * S, 30.f * S);
	const TCHAR* Hint = bCourtyard ? TEXT("Keep the king out of danger. Any damage he takes is yours.")
		: TEXT("The king's damage is yours. Headbutt the marked target.");
	if (Finale == EScapegoatFinaleStage::Aiming)
	{
		Hint = TEXT("Headbutt a lever to aim the king at the hay.");
	}
	else if (Finale == EScapegoatFinaleStage::Flight)
	{
		Hint = TEXT("Follow the king to his landing.");
	}
	else if (Finale == EScapegoatFinaleStage::Ending)
	{
		Hint = Full->HasFinalHeadbutt() ? TEXT("The king lives. The goat gets the last word.")
			: TEXT("One last headbutt before the curtain.");
	}
	CenterText(Hint, CenterX, H - 86.f * S, Cream, 0.9f);
	if (!Prototype->GetFeedback().IsEmpty())
	{
		DrawRect(Panel, CenterX - 182.f * S, H - 135.f * S, 364.f * S, 34.f * S);
		CenterText(Prototype->GetFeedback(), CenterX, H - 130.f * S, Prototype->GetFeedbackColor(), 1.1f);
	}

	if (!IsValid(King))
	{
		return;
	}

	if (Full && Finale != EScapegoatFinaleStage::Dormant)
	{
		const bool bAim = Finale == EScapegoatFinaleStage::Aiming;
		const FLinearColor AimColor = Full->IsSafeLanding() ? Mint : Alert;
		DrawRect(Panel, CenterX - 228.f * S, Margin, 456.f * S, 56.f * S);
		CenterText(Full->GetFinaleStatus(), CenterX, Margin + 7.f * S,
			Finale == EScapegoatFinaleStage::Ending ? Gold : AimColor, 1.06f);
		CenterText(Full->GetArenaPhaseName(), CenterX, Margin + 31.f * S, Muted, 0.77f);
		if (bAim)
		{
			DrawRect(AimColor, CenterX - 228.f * S, Margin + 53.f * S, 456.f * S * Full->GetAimFraction(), 3.f * S);
		}

		const auto Tag = [&](const FVector& Position, const TCHAR* Label, const FLinearColor& Color, float HalfWidth)
		{
			const FVector Screen = Project(Position, false);
			if (Screen.Z > 0.f && Screen.X > HalfWidth * S && Screen.X < W - HalfWidth * S
				&& Screen.Y > 123.f * S && Screen.Y < H - 135.f * S)
			{
				DrawRect(Panel, Screen.X - HalfWidth * S, Screen.Y, 2.f * HalfWidth * S, 25.f * S);
				CenterText(Label, Screen.X, Screen.Y + 3.f * S, Color, 0.89f);
			}
		};
		if (bAim)
		{
			for (int32 Index = 0; Index < 2; ++Index)
			{
				if (const AActor* Control = Full->GetAimControl(Index))
				{
					Tag(Control->GetActorLocation() + FVector(0.f, 0.f, 51.f),
						Index == 0 ? TEXT("LEFT LEVER") : TEXT("RIGHT LEVER"), Gold, 54.f);
				}
			}
		}
		if (bAim || Finale == EScapegoatFinaleStage::Flight)
		{
			const TCHAR* Names[] = { TEXT("LEFT / UNSAFE"), TEXT("CENTER / HAY"), TEXT("RIGHT / UNSAFE") };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				if (const AActor* Marker = Full->GetLandingMarker(Index))
				{
					Tag(Marker->GetActorLocation() + FVector(0.f, 0.f, 94.f), Names[Index],
						Index == Full->GetSelectedLanding() ? AimColor : Muted, 67.f);
				}
			}
		}
		const FVector Marker = King->GetActorLocation() + FVector(0.f, 0.f, 122.f);
		if (Finale == EScapegoatFinaleStage::Flight)
		{
			const FVector Screen = Project(Marker, false);
			const float Edge = 82.f * S;
			const float MinY = 128.f * S;
			const float MaxY = H - 148.f * S;
			const bool bOffscreen = Screen.Z <= 0.f || Screen.X < Edge || Screen.X > W - Edge
				|| Screen.Y < MinY || Screen.Y > MaxY;
			if (bOffscreen)
			{
				const FVector Right = FRotationMatrix(GetOwningPlayerController()->GetControlRotation()).GetUnitAxis(EAxis::Y);
				const bool bOnRight = FVector::DotProduct(Right, Marker - Goat->GetActorLocation()) >= 0.f;
				const float X = Screen.Z > 0.f ? FMath::Clamp(static_cast<float>(Screen.X), Edge, W - Edge)
					: bOnRight ? W - Edge : Edge;
				const float Y = Screen.Z > 0.f ? FMath::Clamp(static_cast<float>(Screen.Y), MinY, MaxY) : H * 0.41f;
				DrawRect(Panel, X - Edge, Y, 2.f * Edge, 25.f * S);
				CenterText(X <= Edge ? TEXT("<  KING IN FLIGHT") : X >= W - Edge ? TEXT("KING IN FLIGHT  >") : TEXT("KING IN FLIGHT"),
					X, Y + 3.f * S, Gold, 0.87f);
				return;
			}
		}
		Tag(Marker, TEXT("KING"), Gold, 37.f);
		return;
	}

	const bool bGuardDemo = Prototype->IsGuardDemonstration();
	const EScapegoatKingState Phase = King->GetDemonstrationState();
	const bool bWarning = Phase == EScapegoatKingState::Telegraph;
	const float WarningFraction = King->GetWarningFraction();
	FString Status;
	FLinearColor StatusColor = Gold;
	switch (Phase)
	{
	case EScapegoatKingState::Approach:
		Status = Prototype->CanApproachStation() ? FString::Printf(TEXT("APPROACHING  /  %s"), Prototype->GetHazardName())
			: TEXT("SAFE PRACTICE  /  Try the props");
		StatusColor = Muted;
		break;
	case EScapegoatKingState::Telegraph:
		Status = bCourtyard ? FString::Printf(TEXT("DANGER  /  %s in %.1fs"), Prototype->GetHazardName(), King->GetStateTimeRemaining())
			: FString::Printf(TEXT("WARNING  /  HEADBUTT %s  /  %.1fs"),
				bGuardDemo ? TEXT("GUARD") : TEXT("KING"), King->GetStateTimeRemaining());
		break;
	case EScapegoatKingState::Demonstrate:
		Status = FString::Printf(TEXT("FIRED  /  %s"), Prototype->GetHazardName());
		StatusColor = Alert;
		break;
	case EScapegoatKingState::Interrupted:
		Status = bGuardDemo ? TEXT("GUARD INTERCEPTED") : TEXT("KING INTERRUPTED");
		StatusColor = Mint;
		break;
	case EScapegoatKingState::Recover:
		Status = TEXT("KING RECOVERING");
		StatusColor = Muted;
		break;
	}
	DrawRect(Panel, CenterX - 209.f * S, Margin, 418.f * S, 33.f * S);
	CenterText(Status, CenterX, Margin + 6.f * S, StatusColor, 1.06f);
	if (bWarning)
	{
		DrawRect(Gold, CenterX - 209.f * S, Margin + 30.f * S, 418.f * S * WarningFraction, 3.f * S);
	}
	if (const TCHAR* ArenaPhase = Prototype->GetArenaPhaseName(); !Full && ArenaPhase && Prototype->CanApproachStation())
	{
		DrawRect(Panel, CenterX - 122.f * S, Margin + 39.f * S, 244.f * S, 23.f * S);
		CenterText(ArenaPhase, CenterX, Margin + 41.f * S, Muted, 0.76f);
	}

	const auto DrawMarker = [&](const FVector& WorldLocation, const FString& Label, const FLinearColor& Color, float Width, bool bCountDown)
	{
		const FVector Screen = Project(WorldLocation, false);
		const float HalfWidth = Width * 0.5f * S;
		if (Screen.Z <= 0.f || Screen.X < HalfWidth || Screen.X > W - HalfWidth
			|| Screen.Y < (bCourtyard ? 90.f : 65.f) * S || Screen.Y > H - 130.f * S)
		{
			return;
		}
		DrawRect(Panel, Screen.X - HalfWidth, Screen.Y, 2.f * HalfWidth, 27.f * S);
		CenterText(Label, Screen.X, Screen.Y + 3.f * S, Color, 0.95f);
		if (bCountDown)
		{
			DrawRect(Color, Screen.X - HalfWidth, Screen.Y + 24.f * S, 2.f * HalfWidth * WarningFraction, 3.f * S);
		}
	};

	const TCHAR* KingLabel = bWarning ? (bCourtyard || bGuardDemo ? TEXT("! KING IN DANGER") : TEXT("! HIT KING"))
		: King->IsStaggerResistant() ? TEXT("KING BRACED") : TEXT("KING");
	DrawMarker(King->GetActorLocation() + FVector(0.f, 0.f, 121.f), KingLabel,
		bWarning ? Gold : StatusColor, bWarning ? 146.f : 106.f, bWarning);
	for (const ACharacter* Guard : { Prototype->GetGuard(), Prototype->GetSecondGuard() })
	{
		if (IsValid(Guard) && (bCourtyard || bGuardDemo))
		{
			const bool bWindup = Prototype->IsGuardWindingUp(*Guard);
			const TCHAR* Label = bWindup ? (bCourtyard ? TEXT("! STRIKE") : TEXT("! HIT GUARD")) : TEXT("GUARD");
			const float Height = bCourtyard && bWindup ? (Guard == Prototype->GetSecondGuard() ? 214.f : 176.f) : 137.f;
			DrawMarker(Guard->GetActorLocation() + FVector(0.f, 0.f, Height),
				Label, Violet, bWindup && !bCourtyard ? 130.f : 78.f, bWindup);
		}
	}
}
