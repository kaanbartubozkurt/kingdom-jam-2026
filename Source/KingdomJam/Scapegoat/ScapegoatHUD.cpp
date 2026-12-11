#include "ScapegoatHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKing.h"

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
	DrawRect(Health > 0.25f ? Mint : Alert, Margin + 13.f * S, Margin + 66.f * S, BarWidth * Health, 10.f * S);

	const int32 Seconds = FMath::CeilToInt(Prototype->GetTimeRemaining());
	const float TimerX = W - Margin - 73.f * S;
	DrawRect(Panel, TimerX - 73.f * S, Margin, 146.f * S, 72.f * S);
	CenterText(TEXT("TIME LEFT"), TimerX, Margin + 8.f * S, Muted, 0.82f);
	CenterText(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60),
		TimerX, Margin + 29.f * S, Seconds <= 10 ? Alert : Cream, 1.5f);

	DrawRect(Panel, CenterX - 224.f * S, H - 55.f * S, 448.f * S, 32.f * S);
	CenterText(TEXT("WASD  Move     Space  Jump     LMB  Headbutt     R  Restart"),
		CenterX, H - 49.f * S, Cream, 0.9f);

	if (Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		const bool bWin = Prototype->GetRoundState() == EScapegoatRound::Victory;
		const bool bRestarting = Prototype->GetRoundState() == EScapegoatRound::Restarting;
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

	DrawRect(Panel, CenterX - 224.f * S, H - 91.f * S, 448.f * S, 30.f * S);
	CenterText(TEXT("The king's damage is yours. Headbutt him during the warning."),
		CenterX, H - 86.f * S, Cream, 0.9f);
	if (!Prototype->GetFeedback().IsEmpty())
	{
		DrawRect(Panel, CenterX - 182.f * S, H - 135.f * S, 364.f * S, 34.f * S);
		CenterText(Prototype->GetFeedback(), CenterX, H - 130.f * S, Prototype->GetFeedbackColor(), 1.1f);
	}

	const AScapegoatKing* King = Prototype->GetKing();
	if (!IsValid(King))
	{
		return;
	}

	FString Status;
	FLinearColor StatusColor = Gold;
	switch (King->GetDemonstrationState())
	{
	case EScapegoatKingState::Approach:
		Status = FString::Printf(TEXT("KING  /  Heading to %s"), Prototype->GetHazardName());
		break;
	case EScapegoatKingState::Telegraph:
		Status = FString::Printf(TEXT("HEADBUTT NOW  /  %s in %.1fs"),
			Prototype->GetHazardName(), King->GetStateTimeRemaining());
		StatusColor = Alert;
		break;
	case EScapegoatKingState::Demonstrate:
		Status = TEXT("KING  /  Demonstrating");
		StatusColor = Alert;
		break;
	case EScapegoatKingState::Interrupted:
		Status = TEXT("KING  /  Interrupted");
		StatusColor = Mint;
		break;
	case EScapegoatKingState::Recover:
		Status = TEXT("KING  /  Recovering");
		break;
	}
	DrawRect(Panel, CenterX - 209.f * S, Margin, 418.f * S, 33.f * S);
	CenterText(Status, CenterX, Margin + 6.f * S, StatusColor, 1.06f);

	const FVector KingScreen = Project(King->GetActorLocation() + FVector(0.f, 0.f, 124.f), false);
	if (KingScreen.Z > 0.f && KingScreen.X > 40.f * S && KingScreen.X < W - 40.f * S
		&& KingScreen.Y > 85.f * S && KingScreen.Y < H - 130.f * S)
	{
		DrawRect(Panel, KingScreen.X - 30.f * S, KingScreen.Y, 60.f * S, 23.f * S);
		CenterText(TEXT("KING"), KingScreen.X, KingScreen.Y + 2.f * S, StatusColor, 0.91f);
	}
}
