#include "ScapegoatHUD.h"

#include "Camera/CameraTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGameMode.h"
#include "ScapegoatKing.h"
#include "ScapegoatPalette.h"
#include "ScapegoatPlayground.h"

namespace
{
	const FLinearColor FestivalPanel = ScapegoatPalette::Ink.CopyWithNewOpacity(.95f);
	const FLinearColor FestivalDanger(FColor::FromHex(TEXT("FF8575")));
	const FLinearColor FestivalDangerPanel(FColor::FromHex(TEXT("531E26")));
}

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

void AScapegoatHUD::DrawBondTransfer(const AActor& King, const AActor& Goat, float Progress, float Damage,
	const FLinearColor& Color, float Scale, bool bWorldEffect, bool bPreview)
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
	const bool bCrowded = FVector2D::Distance(Start, End) < 90.0 * Scale;
	const double Side = End.X > W * 0.65 ? -1.0 : 1.0;
	const FVector2D Bend = (Start + End) * 0.5 - FVector2D(0.0, 80.0 * Scale);
	const auto Arc = [&](double T)
	{
		if (bCrowded)
		{
			// Bend around overlapping silhouettes while keeping both ends on their actors.
			return FMath::CubicInterp(Start, FVector2D(Side * 350.0, -235.0) * Scale,
				End, FVector2D(-Side * 305.0, -45.0) * Scale, T);
		}
		return FMath::Lerp(FMath::Lerp(Start, Bend, T), FMath::Lerp(Bend, End, T), T);
	};

	const float Fade = 1.f - FMath::SmoothStep(0.48f, 1.f, Progress);
	const FLinearColor Core = FMath::Lerp(Color, FLinearColor::White, 0.70f).CopyWithNewOpacity(Fade);
	if (!bWorldEffect || Source.Z <= 0.f)
	{
		const float Pulse = FMath::Clamp(Progress * 4.5f, 0.f, 1.f);
		const FLinearColor Glow = Color.CopyWithNewOpacity(.60f * Fade);
		FVector2D Previous = Start;
		for (int32 Segment = 1; Segment <= 14; ++Segment)
		{
			const float T = Segment / 14.f;
			const FVector2D Next = Arc(T);
			const float Charge = FMath::Max(0.f, 1.f - FMath::Abs(Pulse - T) * 5.f);
			DrawLine(Previous.X, Previous.Y, Next.X, Next.Y, Glow, (4.f + Charge * 7.f) * Scale);
			DrawLine(Previous.X, Previous.Y, Next.X, Next.Y, Core.CopyWithNewOpacity(Fade * (.36f + .64f * Charge)),
				(1.5f + Charge * 2.f) * Scale);
			Previous = Next;
		}
		Previous = Arc(Pulse);
		const FVector2D Direction = (Arc(Pulse) - Arc(FMath::Max(0.f, Pulse - 0.07f))).GetSafeNormal();
		const FVector2D Wing(-Direction.Y, Direction.X);
		for (float WingSide : { -1.f, 1.f })
		{
			const FVector2D Tip = Previous + Direction * (8.0 * Scale);
			const FVector2D Tail = Previous + (Wing * WingSide - Direction) * (11.0 * Scale);
			DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, Core, 3.f * Scale);
		}

		// The receipt appears with the health change. The travelling pulse shows its direction.
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			const float Expansion = FMath::Clamp(Progress * (1.5f + .35f * Ring), 0.f, 1.f);
			const float Radius = (13.f + 10.f * Ring + Expansion * 36.f) * Scale;
			const FLinearColor Tint = Color.CopyWithNewOpacity(Fade * (1.f - Expansion) * .85f);
			FVector2D A = End + FVector2D(Radius, 0.f);
			for (int32 Segment = 1; Segment <= 16; ++Segment)
			{
				const float Angle = Segment * (2.f * PI / 16.f);
				const FVector2D B = End + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle) * .73f) * Radius;
				DrawLine(A.X, A.Y, B.X, B.Y, Tint, 2.f * Scale);
				A = B;
			}
		}

		for (float Offset : { 0.035f, 0.20f, 0.35f })
		{
			if (Pulse > Offset)
			{
				const FVector2D Spark = Arc(Pulse - Offset);
				DrawRect(Core, Spark.X - 3.f * Scale, Spark.Y - 3.f * Scale, 6.f * Scale, 6.f * Scale);
			}
		}
	}

	if (bPreview && bWorldEffect && Source.Z > 0.f)
	{
		// The world effect supplies the trail. Keep a readable direction cue during the two reactions.
		const float Travel = FMath::Clamp(Progress * 5.f, 0.f, 1.f);
		if (Travel > .03f && Travel < 1.f)
		{
			const FVector2D Direction = (End - Start).GetSafeNormal();
			const FVector2D Across(-Direction.Y, Direction.X);
			const FVector2D Tip = FMath::Lerp(Start, End, Travel);
			for (double SideSign : { -1., 1. })
			{
				const FVector2D Tail = Tip + (Across * (SideSign * 9.) - Direction * 16.) * Scale;
				DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, Color, 6.f * Scale);
				DrawLine(Tail.X, Tail.Y, Tip.X, Tip.Y, Core, 2.5f * Scale);
			}
		}
	}

	const auto Badge = [&](const FVector2D& At, const FString& Label, float Opacity)
	{
		UFont* Font = GEngine->GetMediumFont();
		float Width = 0.f;
		float Height = 0.f;
		GetTextSize(Label, Width, Height, Font, 0.94f * Scale);
		const float X = FMath::Clamp(static_cast<float>(At.X) - Width * 0.5f, 14.f * Scale,
			static_cast<float>(W) - Width - 14.f * Scale);
		const float Y = FMath::Clamp(static_cast<float>(At.Y) + 10.f * Scale, 20.f * Scale,
			static_cast<float>(H) - 78.f * Scale);
		DrawRect(FLinearColor(0.08f, 0.03f, 0.15f, Fade * Opacity * 0.88f),
			X - 7.f * Scale, Y - 3.f * Scale, Width + 14.f * Scale, Height + 6.f * Scale);
		DrawText(Label, Core.CopyWithNewOpacity(Fade * Opacity), X, Y, Font, 0.94f * Scale);
	};
	if (bPreview)
	{
		const double KingSide = Start.X > End.X ? 1. : -1.;
		Badge(Start + FVector2D(KingSide * 116., 12.) * Scale, TEXT("KING"), 1.f);
		Badge(End + FVector2D(-KingSide * 110., 0.) * Scale, TEXT("GOAT"), 1.f);
		return;
	}
	Badge(bCrowded ? Start + FVector2D(Side * 55.0, -61.0) * Scale : Start, TEXT("KING"), 1.f);
	Badge(End + FVector2D(0.f, (31.f - Progress * 25.f) * Scale),
		FString::Printf(TEXT("GOAT  -%.0f HP"), Damage), 1.f);
}

void AScapegoatHUD::DrawStoryFrame(const AScapegoatFullGame& Festival, const AActor& Goat, float S)
{
	using namespace ScapegoatPalette;
	const bool bOpening = Festival.GetRoundState() == EScapegoatRound::Opening;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float FooterHeight = (bOpening ? 111.f : 39.f) * S;
	const float Footer = H - FooterHeight;
	DrawRect(Ink, 0.f, 0.f, W, 27.f * S);
	const auto Caption = [&](const TCHAR* Text, float Y, float Size, const FLinearColor& Tint)
	{
		UFont* Font = GEngine->GetMediumFont();
		float Width = 0.f, Height = 0.f;
		GetTextSize(Text, Width, Height, Font, Size * S);
		DrawText(Text, Tint, (W - Width) * .5f, Y, Font, Size * S);
	};
	if (bOpening)
	{
		float Progress = 0.f;
		FLinearColor Color;
		const AScapegoatKing* King = Festival.GetKing();
		if (IsValid(King) && Festival.GetOpeningBond(Progress, Color))
		{
			DrawBondTransfer(*King, Goat, Progress, 0.f, Color, S, Festival.HasWorldBondEffect(), true);
		}
	}
	DrawRect(Ink, 0.f, Footer, W, FooterHeight);
	DrawRect(Rule, 0.f, Footer, W, S);
	if (bOpening)
	{
		const bool bObjective = Festival.GetOpeningElapsed() >= 7.10;
		const bool bBond = Festival.HasOpeningBondTransferred();
		const TCHAR* Speaker = bObjective ? TEXT("YOUR OBJECTIVE") : bBond ? TEXT("THE BOND") : TEXT("THE KING");
		const TCHAR* Line = bObjective ? TEXT("Sabotage the festival and survive.")
			: bBond ? TEXT("When the king is hurt, you take the damage.") : TEXT("Behold! I am immortal!");
		Caption(Speaker, Footer + 12.f * S, 1.14f, Gold);
		Caption(Line, Footer + 34.f * S, 2.08f, Ivory);
		DrawRect(Rule, W * .5f - 121.f * S, H - 37.f * S, 242.f * S, S);
		Caption(TEXT("ESC  Skip       R  Restart"), H - 29.f * S, 1.02f, Quiet);
	}
	else
	{
		Caption(TEXT("R  Restart"), H - 31.f * S, .93f, Quiet);
	}
}

void AScapegoatHUD::DrawSoftParticle(const FVector& Position, float Radius, const FLinearColor& Tint)
{
	const FVector Center = Project(Position, false);
	const FVector Edge = Project(Position + FVector(0, 0, Radius), false);
	if (Center.Z <= 0.f || Edge.Z <= 0.f)
	{
		return;
	}
	if (!FeedbackBrush)
	{
		constexpr int32 Size = 24;
		TArray<FColor> Pixels;
		Pixels.Reserve(Size * Size);
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const FVector2f Offset((X + .5f) * 2.f / Size - 1.f, (Y + .5f) * 2.f / Size - 1.f);
				const float Feather = FMath::Square(1.f - FMath::SmoothStep(0.f, 1.f, Offset.Size()));
				Pixels.Emplace(255, 255, 255, FMath::RoundToInt(Feather * 255.f));
			}
		}
		FeedbackBrush = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8, NAME_None,
			TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor)));
		if (!FeedbackBrush)
		{
			return;
		}
	}
	const float R = FMath::Clamp(FVector::Dist2D(Center, Edge), 2., 82.);
	DrawTexture(FeedbackBrush, Center.X - R, Center.Y - R, R * 2.f, R * 2.f, 0, 0, 1, 1, Tint, BLEND_Translucent);
}

void AScapegoatHUD::DrawFeedbackBursts(const AScapegoatGameMode& Mode, float Scale)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const AScapegoatCourtyard* Courtyard = Cast<AScapegoatCourtyard>(&Mode);
	FVector Eye;
	FRotator ViewRotation;
	GetOwningPlayerController()->GetPlayerViewPoint(Eye, ViewRotation);
	FCollisionObjectQueryParams Occluders(ECC_WorldStatic);
	Occluders.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams Sight(SCENE_QUERY_STAT(ScapegoatFeedbackSight), false, &Mode);
	for (const FScapegoatFeedbackBurst& Burst : Mode.GetFeedbackBursts())
	{
		if (Burst.bWorldEffect)
		{
			continue;
		}
		const bool bFire = Burst.Kind == EScapegoatBurst::Fire;
		const bool bQuench = Burst.Kind == EScapegoatBurst::Quench;
		const bool bSlam = Burst.Kind == EScapegoatBurst::Slam;
		const bool bGas = Burst.Kind == EScapegoatBurst::RoyalGas;
		const bool bFall = Burst.Kind == EScapegoatBurst::Fall || bSlam;
		const bool bHeavy = Burst.Kind == EScapegoatBurst::Heavy;
		const bool bChain = Burst.Kind == EScapegoatBurst::Chain;
		const bool bComedyAccent = Courtyard && Courtyard->UsesComedyPhysics() && (bHeavy || bChain || bFall);
		const float Duration = bGas ? .46f : bSlam ? .42f : bComedyAccent ? (bFall ? .72f : .50f)
			: bQuench ? 1.15f : bFire ? .65f : bFall ? .55f : bHeavy ? .38f : .22f;
		const float T = (Now - Burst.StartedAt) / Duration;
		const FVector Center = Project(Burst.Origin, false);
		if (T >= 1.f || (bFire && Courtyard && Courtyard->IsFireDoused())
			|| Center.Z <= 0.f
			|| GetWorld()->LineTraceTestByObjectType(Eye,
				FMath::Lerp(Burst.Origin + FVector(0, 0, 18), Eye, .025), Occluders, Sight))
		{
			continue;
		}
		if (bGas)
		{
			const float Fade = 1.f - FMath::SmoothStep(.15f, 1.f, T);
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Burst.Direction);
			for (int32 Index = 0; Index < 5; ++Index)
			{
				const float Offset = Index - 2.f;
				const FVector Drift = Burst.Direction * (32.f + Index * 9.f) + Side * Offset * 15.f + FVector(0, 0, 16.f);
				DrawSoftParticle(Burst.Origin + Drift * T, 9.f + 19.f * T,
					FLinearColor(.29f, .72f, .11f, Fade * .46f));
			}
			continue;
		}
		if (bComedyAccent && !bFall && T < .23f)
		{
			const FVector Edge = Project(Burst.Origin + FVector(0, 0, 36.f), false);
			const float Radius = FMath::Clamp(FVector::Dist2D(Center, Edge), 8. * Scale, 19. * Scale);
			const float Flash = .68f * (1.f - T / .23f);
			const FLinearColor Gold = ScapegoatPalette::Gold.CopyWithNewOpacity(Flash);
			const FLinearColor Ivory = ScapegoatPalette::Ivory.CopyWithNewOpacity(Flash);
			const int32 Rays = bChain ? 9 : 6;
			for (int32 Index = 0; Index < Rays; ++Index)
			{
				const float Angle = Index * (2.f * PI / Rays) + .21f;
				const FVector2D Axis(FMath::Cos(Angle), FMath::Sin(Angle));
				const float Point = Radius * (Index % 2 == 0 ? 1.32f : 1.f) * (.8f + T);
				const FVector2D Start = FVector2D(Center) + Axis * (.34f * Point);
				const FVector2D End = FVector2D(Center) + Axis * Point;
				DrawLine(Start.X, Start.Y, End.X, End.Y, Index % 2 == 0 ? Gold : Ivory, (bChain ? 2.f : 1.5f) * Scale);
			}
		}
		const int32 Count = bComedyAccent ? (bFall ? 13 : 10) : Burst.Kind == EScapegoatBurst::Light ? 4 : 7;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Vary = (Index % 3) * .26f + .74f;
			const float Angle = Index * 2.39996f;
			const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const float Fade = FMath::Square(1.f - T);
			const float Spread = bComedyAccent ? (bFall ? 132.f : 83.f) : bQuench ? 112.f : bFire ? 71.f : bFall ? 72.f : bHeavy ? 49.f : 26.f;
			const FVector Out = (Radial * Spread - Burst.Direction * (bQuench ? 19.f : 12.f)) * Vary;
			const float Rise = bComedyAccent ? (bFall ? 26.f : 39.f) : bQuench ? 127.f : bFire ? 120.f : bFall ? 18.f : 21.f;
			const FVector Position = Burst.Origin + Out * (.16f + T * .84f) + FVector(0, 0, Rise * T * Vary);
			const FLinearColor Tint = bQuench ? FLinearColor(.62f, .86f, .95f)
				: bFire ? FLinearColor(1.f, .27f + .18f * Vary, .055f)
				: FLinearColor(.82f, .68f, .51f);
			const float Radius = bComedyAccent ? (bFall ? 21.f + 37.f * T : 12.f + 23.f * T)
				: bQuench ? 28.f + 34.f * T : bFire ? 24.f + 16.f * T
				: bFall ? 14.f + 19.f * T : 8.f + (bHeavy ? 14.f : 6.f) * T;
			DrawSoftParticle(Position, Radius, Tint.CopyWithNewOpacity(Fade * (bFire || bQuench ? .87f : bSlam ? .46f : .40f)));

			// A few short bright strokes separate the initial collision/splash from the soft tail.
			if (!bFall && T < .62f)
			{
				const FVector Spark = Burst.Origin + Out * (.12f + T) + FVector(0, 0, 8.f + 4.f * Rise * T * (1.f - T) * Vary);
				const FVector A = Project(Spark, false);
				const FVector B = Project(Spark + Radial * (bQuench ? 9.f : 6.f) + FVector(0, 0, 5), false);
				if (A.Z > 0.f && B.Z > 0.f)
				{
					const FLinearColor Glint = bQuench ? FLinearColor(.35f, .85f, 1.f) : FLinearColor(1.f, .86f, .56f);
					DrawLine(A.X, A.Y, B.X, B.Y, Glint.CopyWithNewOpacity(Fade), (bHeavy || bQuench ? 3.f : 2.f) * Scale);
				}
			}
		}
	}
}

void AScapegoatHUD::DrawCatapultEffects(const AScapegoatFullGame& Full, float Scale)
{
	if (UTextureRenderTarget2D* View = Full.GetFinaleView())
	{
		using namespace ScapegoatPalette;
		constexpr float ViewWidth = 416.f;
		constexpr float ViewHeight = 234.f;
		constexpr float HeaderHeight = 28.f;
		const float X = Canvas->ClipX - (ViewWidth + 26.f) * Scale;
		const float Y = Canvas->ClipY - (ViewHeight + HeaderHeight + 26.f) * Scale;
		const bool bLanded = Full.GetFinaleStage() == EScapegoatFinaleStage::Landed;
		DrawRect(Ink, X - 2.f * Scale, Y - 2.f * Scale, (ViewWidth + 4.f) * Scale,
			(ViewHeight + HeaderHeight + 4.f) * Scale);
		DrawRect(bLanded && !Full.IsSafeLanding() ? FestivalDanger : Gold,
			X, Y, ViewWidth * Scale, 2.f * Scale);
		DrawText(bLanded ? Full.GetFinaleStatus() : TEXT("ROYAL FLIGHT"), Ivory,
			X + 11.f * Scale, Y + 6.f * Scale, GEngine->GetMediumFont(), 1.05f * Scale);
		DrawTexture(View, X, Y + HeaderHeight * Scale, ViewWidth * Scale, ViewHeight * Scale,
			0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
	}
	const float At = Full.GetFlightProgress();
	const float TrailLength = Full.GetFlightTrailFraction();
	if (At > 0.f && TrailLength > 0.f)
	{
		const float From = FMath::Max(0.f, At - TrailLength);
		FVector Previous = Project(Full.GetFlightPosition(From), false);
		for (int32 Segment = 1; Segment <= 10; ++Segment)
		{
			const float Weight = Segment / 10.f;
			const FVector Next = Project(Full.GetFlightPosition(FMath::Lerp(From, At, Weight)), false);
			if (Previous.Z > 0.f && Next.Z > 0.f)
			{
				DrawLine(Previous.X, Previous.Y, Next.X, Next.Y,
					FLinearColor(1.f, 0.82f, 0.43f, Weight * 0.62f), (1.f + Weight * 3.f) * Scale);
			}
			Previous = Next;
		}
	}

	FVector Origin;
	float Progress = 0.f;
	FLinearColor Color;
	if (Full.GetCatapultBurst(Origin, Progress, Color))
	{
		const float Radius = FMath::Lerp(18.f, 140.f, FMath::SmoothStep(0.f, 1.f, Progress));
		const FLinearColor Tint = Color.CopyWithNewOpacity(1.f - Progress);
		FVector Previous = Project(Origin + FVector(Radius, 0.f, 0.f), false);
		for (int32 Segment = 1; Segment <= 16; ++Segment)
		{
			const float Angle = 2.f * PI * Segment / 16.f;
			const FVector Axis(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const FVector Next = Project(Origin + Axis * Radius, false);
			if (Previous.Z > 0.f && Next.Z > 0.f)
			{
				DrawLine(Previous.X, Previous.Y, Next.X, Next.Y, Tint, 3.f * Scale);
				if (Segment % 2 == 0)
				{
					const FVector Spark = Project(Origin + Axis * (Radius + 25.f) + FVector(0.f, 0.f, 27.f), false);
					if (Spark.Z > 0.f)
					{
						DrawLine(Next.X, Next.Y, Spark.X, Spark.Y, Tint, 2.f * Scale);
					}
				}
			}
			Previous = Next;
		}
	}
}

void AScapegoatHUD::DrawFestivalStatus(const AScapegoatFullGame& Festival, float S)
{
	using namespace ScapegoatPalette;
	const float X = 24.f * S;
	const float Y = X;
	const float Health = FMath::Clamp(Festival.GetHealthFraction(), 0.f, 1.f);
	const EScapegoatGoatCondition Condition = Festival.GetGoatCondition();
	const FLinearColor HealthColor = Condition == EScapegoatGoatCondition::Critical ? FestivalDanger : Gold;
	UFont* Font = GEngine->GetMediumFont();
	const FString Percent = FString::Printf(TEXT("%d%%"), FMath::CeilToInt(Health * 100.f));

	constexpr float PanelWidth = 218.f;
	constexpr float PanelHeight = 75.f;
	const auto DrawPanel = [&](float Left, const FLinearColor& Edge)
	{
		DrawRect(FestivalPanel, Left, Y, PanelWidth * S, PanelHeight * S);
		DrawRect(Edge, Left, Y, PanelWidth * S, 2.f * S);
	};
	DrawPanel(X, HealthColor);
	DrawText(TEXT("GOAT HEALTH"), Quiet, X + 12.f * S, Y + 9.f * S, Font, 1.0f * S);
	DrawText(Percent, Ivory, X + 12.f * S, Y + 25.f * S, Font, 1.85f * S);
	const TCHAR* ConditionText = Condition == EScapegoatGoatCondition::Critical ? TEXT("Exhausted")
		: Condition == EScapegoatGoatCondition::Bruised ? TEXT("Bruised") : TEXT("");
	DrawText(ConditionText, HealthColor, X + 123.f * S, Y + 38.f * S, Font, 1.0f * S);
	DrawRect(Burgundy, X + 12.f * S, Y + 60.f * S, 194.f * S, 5.f * S);
	DrawRect(HealthColor, X + 12.f * S, Y + 60.f * S, 194.f * S * Health, 5.f * S);

	const float Right = Canvas->ClipX - X - PanelWidth * S;
	const int32 Day = Festival.GetFestivalDay();
	const float Celebration = Festival.GetCelebrationRemaining();
	const int32 Seconds = FMath::CeilToInt(Celebration > 0.f ? Celebration : Festival.GetTimeRemaining());
	const FString Timer = FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
	float TimerWidth = 0.f, TextHeight = 0.f;
	GetTextSize(Timer, TimerWidth, TextHeight, Font, 1.67f * S);
	DrawPanel(Right, Gold);
	DrawText(Festival.GetFestivalActLabel(), Gold,
		Right + 12.f * S, Y + 13.f * S, Font, 1.03f * S);
	DrawText(Timer, Celebration > 0.f ? Gold : Seconds <= 10 ? FestivalDanger : Ivory,
		Right + (PanelWidth - 12.f) * S - TimerWidth, Y + 7.f * S, Font, 1.67f * S);
	DrawText(Festival.GetFestivalEventTitle().ToString(), Ivory,
		Right + 12.f * S, Y + 34.f * S, Font, 1.12f * S);
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		const FLinearColor Tint = Index == Day ? Gold : Index < Day ? Rule : Burgundy;
		DrawRect(Tint, Right + (12.f + 40.f * (Index - 1)) * S, Y + 60.f * S, 34.f * S, 5.f * S);
	}
}

void AScapegoatHUD::DrawFestivalHint(const AScapegoatFullGame& Festival, const AKingdomJamCharacter& Goat, float S)
{
	using namespace ScapegoatPalette;
	const int32 Day = Festival.GetFestivalDay();
	const double DayTime = Festival.GetDayElapsed();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bOrganic = Festival.UsesOrganicFestival();
	const bool bDepth = Festival.UsesFestivalDepth();
	const bool bTeachDuelControls = Day == 2 && DayTime < 7.0;
	const TCHAR* Key = nullptr;
	const TCHAR* Hint = nullptr;
	if (Festival.UsesAirSlam() && AirSlamHintEndsAt < 0.0 && Goat.GetCharacterMovement()->IsFalling()
		&& Goat.GetVelocity().Z < 0.f)
	{
		// Leave time to read the prompt even if the goat has already landed.
		AirSlamHintEndsAt = Now + 3.5;
	}
	switch (Day)
	{
	case 1:
		if (DayTime < 5.0)
		{
			Key = TEXT("WASD  /  L SHIFT");
			Hint = TEXT("Move  /  Hold to sprint");
		}
		else if (DayTime < 11.0)
		{
			Key = TEXT("SPACE  /  LMB");
			Hint = TEXT("Jump  /  Headbutt");
		}
		else if (const AActor* Focus = bDepth ? Festival.GetHeadbuttFocus() : nullptr;
			Focus && Focus->ActorHasTag(TEXT("ScapegoatDominoLead")))
		{
			Key = TEXT("L SHIFT");
			Hint = TEXT("Line up both crates. Sprint into the lead crate.");
		}
		else if (DayTime < 17.0)
		{
			Key = TEXT("LMB");
			Hint = Festival.WasCeremonySpoiled() ? (bDepth ? TEXT("Stage water, cover or crates for later acts.")
				: TEXT("Sprint for a stronger headbutt."))
				: bOrganic ? TEXT("Scatter the toast with a prop or a headbutt.") : TEXT("Sprint and headbutt to scatter the royal toast.");
		}
		break;
	case 2:
		if (bTeachDuelControls)
		{
			Key = TEXT("Q  /  LMB");
			Hint = TEXT("Bleat to distract a guard, or headbutt to interrupt.");
		}
		else if ((bOrganic || bDepth) && DayTime < 12.0)
		{
			Key = TEXT("LMB");
			Hint = TEXT("Shove cover into the guard's strike path.");
		}
		break;
	case 3:
		if (bDepth && Festival.IsFireDoused())
		{
			Key = TEXT("PREPARE FOR CHAOS");
			Hint = TEXT("Line up the spare barrel or stage a crate.");
		}
		else if (DayTime < 5.0 && !Festival.IsFireDoused())
		{
			Key = TEXT("LMB");
			Hint = bDepth ? TEXT("Send water into the fire, or shove the king clear.")
				: bOrganic ? TEXT("Shove the king clear or send either barrel into the fire.")
				: TEXT("Headbutt the blue water barrel into the brazier.");
		}
		break;
	case 4:
		if (bDepth && DayTime < 5.0)
		{
			Key = TEXT("ROYAL CHAOS");
			Hint = TEXT("Use the spare barrel or send crates into a guard.");
		}
		break;
	}
	if (Now < AirSlamHintEndsAt)
	{
		Key = TEXT("LMB");
		Hint = TEXT("Click while falling to Air Slam");
	}
	FString Reprieve;
	if (bDepth && Day >= 2 && Day <= 4 && !bTeachDuelControls
		&& !Festival.IsFireDoused() && Festival.GetFestivalReprieveRemaining() > 0.1)
	{
		Key = TEXT("BREATHING ROOM");
		Reprieve = FString::Printf(TEXT("%.1fs before the next warning. Stage a prop."),
			Festival.GetFestivalReprieveRemaining());
		Hint = *Reprieve;
	}
	if (Festival.ShouldShowWeakPropHint())
	{
		Key = TEXT("L SHIFT");
		Hint = TEXT("Build up speed for a stronger hit!");
	}
	if (!Hint)
	{
		return;
	}

	UFont* Font = GEngine->GetMediumFont();
	const float HintScale = 1.30f * S;
	const float KeyScale = 1.17f * S;
	float TextWidth = 0.f, KeyWidth = 0.f, Height = 0.f;
	GetTextSize(Hint, TextWidth, Height, Font, HintScale);
	GetTextSize(Key, KeyWidth, Height, Font, KeyScale);
	const float Width = TextWidth + KeyWidth + 58.f * S;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = Canvas->ClipY - 66.f * S;
	DrawRect(Ink, Left, Top, Width, 42.f * S);
	DrawRect(Rule, Left, Top, Width, S);
	DrawRect(Burgundy, Left + 8.f * S, Top + 8.f * S, KeyWidth + 18.f * S, 26.f * S);
	DrawText(Key, Gold, Left + 17.f * S, Top + 11.f * S, Font, KeyScale);
	DrawText(Hint, Ivory, Left + KeyWidth + 38.f * S, Top + 10.f * S, Font, HintScale);
}

void AScapegoatHUD::DrawRoyalFartStatus(const AScapegoatFullGame& Festival, float S)
{
	using namespace ScapegoatPalette;
	UFont* Font = GEngine->GetMediumFont();
	const double Cooldown = Festival.GetRoyalFartCooldownRemaining();
	const FString Status = Cooldown > 0.0
		? FString::Printf(TEXT("Ready in %ds"), FMath::CeilToInt(Cooldown)) : TEXT("Ready");
	const float Left = 24.f * S;
	const float Top = Canvas->ClipY - 90.f * S;
	DrawRect(Ink, Left, Top, 194.f * S, 66.f * S);
	DrawRect(Rule, Left, Top, 194.f * S, S);
	DrawRect(Burgundy, Left + 9.f * S, Top + 9.f * S, 26.f * S, 24.f * S);
	DrawText(TEXT("F"), Gold, Left + 17.f * S, Top + 10.f * S, Font, 1.16f * S);
	DrawText(TEXT("Royal Fart"), Ivory, Left + 44.f * S, Top + 9.f * S, Font, 1.25f * S);
	DrawText(Status, Gold, Left + 44.f * S, Top + 36.f * S, Font, 1.26f * S);
}

void AScapegoatHUD::DrawHUD()
{
	Super::DrawHUD();
	if (GetWorld()->GetAuthGameMode<AScapegoatMenuMode>())
	{
		if (ActiveScreen == EScapegoatScreen::None)
		{
			ShowScreen(EScapegoatScreen::Main);
		}
		return;
	}

	const AScapegoatGameMode* Prototype = GetWorld()->GetAuthGameMode<AScapegoatGameMode>();
	const AKingdomJamCharacter* Goat = Cast<AKingdomJamCharacter>(GetOwningPawn());
	if (!Canvas || !Prototype || !Goat)
	{
		return;
	}

	const AScapegoatFullGame* Full = Cast<AScapegoatFullGame>(Prototype);
	const bool bCandidate = Full && Full->UsesPlayerExperience();
	const FLinearColor Panel = bCandidate ? FestivalPanel : FLinearColor(0.016f, 0.023f, 0.034f, 0.91f);
	const FLinearColor Cream = bCandidate ? ScapegoatPalette::Ivory : FLinearColor(1.f, 0.95f, 0.85f);
	const FLinearColor Muted = bCandidate ? ScapegoatPalette::Quiet : FLinearColor(0.67f, 0.75f, 0.83f);
	const FLinearColor Gold = bCandidate ? ScapegoatPalette::Gold : FLinearColor(1.f, 0.74f, 0.24f);
	const FLinearColor Alert(1.f, 0.28f, 0.17f);
	const FLinearColor Mint(0.38f, 0.97f, 0.77f);
	const FLinearColor Violet(0.88f, 0.63f, 1.f);
	const bool bCourtyard = Prototype->UsesSpatialDemonstrations();
	const AScapegoatCourtyard* Courtyard = Cast<AScapegoatCourtyard>(Prototype);
	const AScapegoatPlayground* Playground = Cast<AScapegoatPlayground>(Prototype);
	const bool bDynamic = Courtyard && Courtyard->UsesDynamicInteractions();
	const bool bSabotage = Full && Full->IsFestivalSabotageEnabled();
	const EScapegoatFinaleStage Finale = Full ? Full->GetFinaleStage() : EScapegoatFinaleStage::Dormant;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float S = bCandidate ? FMath::Min3(W / 1280.f, H / 720.f, 1.5f)
		: FMath::Clamp(W / 1280.f, 0.64f, 1.5f);
	if (Full && (Prototype->GetRoundState() == EScapegoatRound::Opening || Full->IsShowingEndingPresentation()))
	{
		DrawStoryFrame(*Full, *Goat, S);
		return;
	}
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

	if (bCandidate)
	{
		if (Prototype->GetRoundState() == EScapegoatRound::Playing)
		{
			DrawFestivalStatus(*Full, S);
		}
	}
	else
	{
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
			CenterText(FString::Printf(TEXT("%s  /  %s"), Full->GetFestivalActLabel(), *Full->GetFestivalEventTitle().ToString()),
				CenterX, BannerY + 6.f * S, bDayOpening ? Gold : Cream, bDayOpening ? 1.18f : 1.0f);
		}

		const double BleatCooldown = Courtyard ? Courtyard->GetTacticalBleatCooldownRemaining() : 0.0;
		const FString BleatControl = BleatCooldown > 0.0
			? FString::Printf(TEXT("Q  Bleat (distract %ds)"), FMath::CeilToInt(BleatCooldown)) : TEXT("Q  Bleat");
		const FString Controls = bCourtyard
			? FString::Printf(TEXT("WASD  Move    LShift  Sprint    Space  Jump    LMB  Headbutt    %s    R  Restart"), *BleatControl)
			: TEXT("WASD  Move    Space  Jump    LMB  Headbutt    Q  Bleat    R  Restart");
		const float ControlsWidth = bCourtyard ? (BleatCooldown > 0.0 ? 650.f : 570.f) : 480.f;
		DrawRect(Panel, CenterX - ControlsWidth * S / 2.f, H - 55.f * S, ControlsWidth * S, 32.f * S);
		CenterText(Controls, CenterX, H - 49.f * S, Cream, 0.9f);
	}

	const AScapegoatKing* King = Prototype->GetKing();
	float BondProgress = 0.f;
	FLinearColor BondColor;
	DrawFeedbackBursts(*Prototype, S);
	if (Full)
	{
		DrawCatapultEffects(*Full, S);
	}
	const bool bShowingBond = IsValid(King) && Prototype->GetBondVisual(BondProgress, BondColor);
	if (bShowingBond)
	{
		DrawBondTransfer(*King, *Goat, BondProgress, Prototype->GetLastBondDamage(), BondColor, S, Prototype->HasWorldBondEffect());
	}

	if (Prototype->GetRoundState() != EScapegoatRound::Playing)
	{
		const bool bWin = Prototype->GetRoundState() == EScapegoatRound::Victory;
		const bool bRestarting = Prototype->GetRoundState() == EScapegoatRound::Restarting;
		if (bCandidate)
		{
			if (!bRestarting && !bShowingBond && !Full->IsEndingPresentationPending())
			{
				ShowScreen(bWin ? EScapegoatScreen::Victory : EScapegoatScreen::Defeat);
			}
			return;
		}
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
		const TCHAR* Result = bWin ? (Playground ? TEXT("TIME'S UP") : TEXT("VICTORY")) : TEXT("DEFEAT");
		CenterText(bRestarting ? TEXT("RESTARTING") : Result,
			CenterX, CenterY - 44.f * S, bWin ? Mint : Alert, 2.15f);
		if (!bRestarting)
		{
			const TCHAR* Summary = bWin ? (Playground ? Playground->GetImpactPresetName() : TEXT("You survived the king's demonstrations."))
				: TEXT("The damage bond drained your health.");
			CenterText(Summary,
				CenterX, CenterY + 1.f * S, Cream, 1.f);
			CenterText(TEXT("Press R to play again"), CenterX, CenterY + 25.f * S, Muted, 0.9f);
		}
		return;
	}

	const AActor* Focus = bDynamic ? Prototype->GetHeadbuttFocus() : nullptr;
	const FLinearColor FocusTint = bCandidate ? Gold : Mint;
	const FLinearColor Reticle = Prototype->CanHeadbutt() ? (Focus ? FocusTint : Cream) : Muted.CopyWithNewOpacity(0.45f);
	FBox2D FocusBrackets(ForceInit);
	DrawRect(Reticle, CenterX - 1.f * S, CenterY - 5.f * S, 2.f * S, 10.f * S);
	DrawRect(Reticle, CenterX - 5.f * S, CenterY - 1.f * S, 10.f * S, 2.f * S);
	if (Focus)
	{
		const ACharacter* Fighter = Cast<ACharacter>(Focus);
		const bool bBraced = bCandidate && Fighter && Courtyard->IsCharacterBraced(*Fighter);
		const FLinearColor FocusColor = bBraced ? Muted : FocusTint;
		FVector FocusPosition = Focus->GetActorLocation();
		if (bCandidate && !Fighter)
		{
			FVector Extent;
			Focus->GetActorBounds(true, FocusPosition, Extent);
			FocusPosition.Z += Extent.Z * .75;
		}
		const FVector Point = Project(FocusPosition, false);
		const float Edge = 29.f * S;
		if (Point.Z > 0.f && Point.X > Edge && Point.X < W - Edge && Point.Y > Edge && Point.Y < H - Edge)
		{
			FocusBrackets = FBox2D(FVector2D(Point.X - Edge, Point.Y - 15.f * S),
				FVector2D(Point.X + Edge, Point.Y + 15.f * S));
			for (const float Side : { -1.f, 1.f })
			{
				const float X = Point.X + Side * Edge;
				DrawLine(X, Point.Y - 15.f * S, X, Point.Y + 15.f * S, FocusColor, 2.f * S);
				DrawLine(X, Point.Y - 15.f * S, X - Side * 8.f * S, Point.Y - 15.f * S, FocusColor, 2.f * S);
				DrawLine(X, Point.Y + 15.f * S, X - Side * 8.f * S, Point.Y + 15.f * S, FocusColor, 2.f * S);
			}
		}
		if (bCandidate && !bShowingBond)
		{
			const TCHAR* TargetName = Focus == Full->GetGoatcatcher() ? TEXT("Goatcatcher") : Focus == King ? TEXT("King")
				: Fighter ? TEXT("Guard")
				: Focus == Full->GetAimControl(0) ? TEXT("Aim left")
				: Focus == Full->GetAimControl(1) ? TEXT("Aim right")
				: Focus == Full->GetCeremonyTable() ? TEXT("Royal toast")
				: Focus == Full->GetWaterBarrel() || Focus == Full->GetReserveWaterBarrel() ? TEXT("Water barrel")
				: Focus->ActorHasTag(TEXT("ScapegoatTable")) ? TEXT("Table") : TEXT("Prop");
			const TCHAR* State = bBraced ? (Courtyard->IsCharacterDown(*Fighter) ? TEXT(" • Down") : TEXT(" • Braced")) : TEXT("");
			const FString Label = FString::Printf(TEXT("%s%s"), TargetName, State);
			float Width = 0.f;
			float Height = 0.f;
			GetTextSize(Label, Width, Height, Font, 0.9f * S);
			DrawRect(Panel, CenterX - Width * 0.5f - 8.f * S, CenterY + 21.f * S, Width + 16.f * S, 21.f * S);
			CenterText(Label, CenterX, CenterY + 23.f * S, Cream, 0.9f);
		}
	}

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

	const bool bWarning = IsValid(King) && King->GetDemonstrationState() == EScapegoatKingState::Telegraph;
	const bool bRoyalDanger = bWarning || (Full && (Full->IsFireWindingUp() || Full->IsFinaleGuardPressuring()));
	const ACharacter* Catcher = Full ? Full->GetGoatcatcher() : nullptr;
	const bool bCatchWarning = IsValid(Catcher) && Full->GetCatchWindupRemaining() > 0.0;
	const bool bCaught = Full && Full->UsesGoatcatcher() && Goat->IsGoatcatcherStunned();
	const bool bShowCatchStatus = !bRoyalDanger && !bShowingBond;
	const bool bShowFestivalHints = bShowCatchStatus && !bCatchWarning && !bCaught;
	if (bCandidate && bShowFestivalHints)
	{
		if (Finale == EScapegoatFinaleStage::Dormant)
		{
			DrawFestivalHint(*Full, *Goat, S);
		}
		if (Full->UsesRoyalFart())
		{
			DrawRoyalFartStatus(*Full, S);
		}
	}
	if (!bCandidate)
	{
		const float HintHalfWidth = bSabotage ? 265.f : 224.f;
		DrawRect(Panel, CenterX - HintHalfWidth * S, H - 91.f * S, HintHalfWidth * 2.f * S, 30.f * S);
		const TCHAR* Hint = bCourtyard ? TEXT("Keep the king out of danger. Any damage he takes is yours.")
			: TEXT("The king's damage is yours. Headbutt the marked target.");
		if (Playground)
		{
			Hint = bDynamic ? TEXT("Brackets mark your target. Use the table to cut off pursuit.")
				: TEXT("Guards left   |   King center   |   Crate chain right");
		}
		if (bSabotage && Finale == EScapegoatFinaleStage::Dormant)
		{
			switch (Full->GetFestivalDay())
			{
			case 1: Hint = Full->WasCeremonySpoiled() ? TEXT("Stage props for the duel. The king's damage is yours.")
				: TEXT("Ruin the royal toast. Try a running headbutt."); break;
			case 2: Hint = TEXT("Stop the guard with a headbutt, a bleat, or physical cover."); break;
			case 3: Hint = Full->IsFireDoused() ? TEXT("Brazier out. Stage the spare barrel or props for Royal Chaos.")
				: TEXT("Knock the blue water barrel into the brazier."); break;
			case 4: Hint = TEXT("Guards and fire can strike together. Watch both warnings."); break;
			}
		}
		if (Finale == EScapegoatFinaleStage::Aiming)
		{
			Hint = bSabotage ? TEXT("Headbutt a lever to move the aim one step. Hay saves the goat.")
				: TEXT("Headbutt a lever to aim the king at the hay.");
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
	}
	const FString& Feedback = Prototype->GetFeedback();
	const bool bCatchToast = bCaught && Feedback.StartsWith(TEXT("CAUGHT!"));
	if (bCandidate && !Feedback.IsEmpty() && !bShowingBond && !bCatchToast && !Feedback.StartsWith(TEXT("BOND DAMAGE")))
	{
		constexpr double ToastDuration = 1.0;
		const double Age = Prototype->GetFeedbackAge();
		if (Age < ToastDuration)
		{
			const float Opacity = 1.f - FMath::SmoothStep(.72, ToastDuration, Age);
			float Width = 0.f, Height = 0.f;
			GetTextSize(Feedback, Width, Height, Font, .87f * S);
			const float Top = H - 91.f * S;
			DrawRect(Panel.CopyWithNewOpacity(.9f * Opacity), CenterX - Width * .5f - 10.f * S,
				Top, Width + 20.f * S, 23.f * S);
			CenterText(Feedback, CenterX, Top + 3.f * S, Cream.CopyWithNewOpacity(Opacity), .87f);
		}
	}
	else if (!bCandidate && !Feedback.IsEmpty() && !bCatchToast
		&& !(bShowingBond && Feedback.StartsWith(TEXT("BOND DAMAGE"))))
	{
		DrawRect(Panel, CenterX - 182.f * S, H - 135.f * S, 364.f * S, 34.f * S);
		CenterText(Feedback, CenterX, H - 130.f * S, Prototype->GetFeedbackColor(), 1.1f);
	}

	if (!IsValid(King))
	{
		return;
	}
	const float Transition = bCandidate && Full->GetFestivalDay() > 1 ? Full->GetFestivalTransitionRemaining() : 0.f;
	const bool bActTitle = Transition > 0.f && King->GetDemonstrationState() != EScapegoatKingState::Telegraph
		&& (Finale == EScapegoatFinaleStage::Dormant || Finale == EScapegoatFinaleStage::Approach || Finale == EScapegoatFinaleStage::Boarding);
	if (bActTitle)
	{
		const float Opacity = FMath::Clamp(Transition / .34f, 0.f, 1.f);
		DrawRect(Panel.CopyWithNewOpacity(.95f * Opacity), CenterX - 153.f * S, Margin, 306.f * S, 51.f * S);
		DrawRect(Gold.CopyWithNewOpacity(Opacity), CenterX - 153.f * S, Margin, 306.f * S, 2.f * S);
		CenterText(Full->GetFestivalActLabel(), CenterX, Margin + 7.f * S, Gold.CopyWithNewOpacity(Opacity), .9f);
		CenterText(Full->GetFestivalEventTitle().ToString(), CenterX, Margin + 24.f * S, Cream.CopyWithNewOpacity(Opacity), 1.24f);
	}

	TArray<FBox2D, TInlineAllocator<5>> LabelSlots;
	const float ReticleHalfWidth = (Focus ? 82.f : 12.f) * S;
	LabelSlots.Emplace(FVector2D(CenterX - ReticleHalfWidth, CenterY - 12.f * S),
		FVector2D(CenterX + ReticleHalfWidth, CenterY + (Focus ? 43.f : 12.f) * S));
	if (FocusBrackets.bIsValid)
	{
		LabelSlots.Add(FocusBrackets);
	}
	const auto DrawWorldLabel = [&](const AActor& Anchor, float WorldHeight, const TCHAR* Label,
		const FLinearColor& Color, bool bDanger = false)
	{
		if (bShowingBond)
		{
			return;
		}
		const FVector Position = Anchor.GetActorLocation() + FVector(0.f, 0.f, WorldHeight);
		const FVector Screen = Project(Position, false);
		if (Screen.Z <= 0.f)
		{
			return;
		}
		float Width = 0.f, Height = 0.f;
		GetTextSize(Label, Width, Height, Font, .88f * S);
		const float HalfWidth = Width * .5f + 9.f * S;
		const float Left = Screen.X - HalfWidth;
		const float Top = Screen.Y - 21.f * S;
		const float TopClearance = Full && Full->UsesLongCatapult() && Finale == EScapegoatFinaleStage::Aiming ? 140.f : 108.f;
		const FBox2D Bounds(FVector2D(Left, Top), FVector2D(Screen.X + HalfWidth, Screen.Y));
		if (Left < Margin || Bounds.Max.X > W - Margin || Top < TopClearance * S || Screen.Y > H - 96.f * S
			|| LabelSlots.ContainsByPredicate([&](const FBox2D& Slot) { return Slot.ExpandBy(5.f * S).Intersect(Bounds); }))
		{
			return;
		}
		if (!bDanger)
		{
			FCollisionQueryParams Trace(SCENE_QUERY_STAT(ScapegoatHUDObjective), false, Goat);
			Trace.AddIgnoredActor(&Anchor);
			FVector CameraPosition;
			FRotator CameraRotation;
			GetOwningPlayerController()->GetPlayerViewPoint(CameraPosition, CameraRotation);
			if (GetWorld()->LineTraceTestByChannel(CameraPosition, Position, ECC_Visibility, Trace))
			{
				return;
			}
		}
		LabelSlots.Add(Bounds);
		DrawRect(bDanger ? FestivalDangerPanel : Panel, Left, Top, 2.f * HalfWidth, 21.f * S);
		CenterText(Label, Screen.X, Top + 3.f * S, Color, .88f);
	};

	if (Full && Finale != EScapegoatFinaleStage::Dormant)
	{
		const bool bAim = Finale == EScapegoatFinaleStage::Aiming;
		const FLinearColor AimColor = Full->IsSafeLanding() ? (bCandidate ? Gold : Mint) : (bCandidate ? FestivalDanger : Alert);
		if (!bActTitle)
		{
			DrawRect(Panel, CenterX - 228.f * S, Margin, 456.f * S, 56.f * S);
			CenterText(Full->GetFinaleStatus(), CenterX, Margin + 7.f * S,
				Finale == EScapegoatFinaleStage::Ending ? Gold : AimColor, 1.06f);
		}
		const bool bLastHit = Finale == EScapegoatFinaleStage::Ending && !Full->HasFinalHeadbutt();
		if (bCandidate && (bAim || bLastHit))
		{
			const TCHAR* AimHelp = !Full->UsesFestivalDepth() ? TEXT("Headbutt a lever to aim for the hay")
				: Full->IsSafeLanding() ? TEXT("Hay selected. Hold the aim.")
				: Full->GetSelectedLanding() == 0 ? TEXT("Headbutt RIGHT once for hay") : TEXT("Headbutt LEFT once for hay");
			CenterText(bAim ? AimHelp : TEXT("Give the king one last headbutt"), CenterX, Margin + 29.f * S, Cream, .9f);
			if (bAim && Full->IsFinaleGuardPressuring())
			{
				const float WarningY = Full->UsesLongCatapult() ? 94.f : 61.f;
				CenterText(TEXT("Guard closing in  /  Q to distract"), CenterX, Margin + WarningY * S, Cream, .94f);
			}
		}
		else if (!bCandidate)
		{
			CenterText(Full->GetArenaPhaseName(), CenterX, Margin + 31.f * S, Muted, 0.77f);
		}
		if (bAim)
		{
			DrawRect(AimColor, CenterX - 228.f * S, Margin + 53.f * S, 456.f * S * Full->GetAimFraction(), 3.f * S);
			if (Full->UsesLongCatapult())
			{
				const TCHAR* Targets[] = { TEXT("LEFT  Stone"), TEXT("CENTER  Hay"), TEXT("RIGHT  Stone") };
				for (int32 Index = 0; Index < 3; ++Index)
				{
					const float Left = CenterX + (Index * 153.f - 228.f) * S;
					const float Top = Margin + 59.f * S;
					const bool bSelected = Index == Full->GetSelectedLanding();
					DrawRect(Panel, Left, Top, 150.f * S, 28.f * S);
					if (bSelected)
					{
						DrawRect(AimColor, Left, Top, 150.f * S, 2.f * S);
					}
					CenterText(Targets[Index], Left + 75.f * S, Top + 6.f * S, bSelected ? AimColor : Cream, 1.04f);
				}
			}
		}

		const auto Tag = [&](const AActor& Anchor, float WorldHeight, const TCHAR* Label, const FLinearColor& Color, float HalfWidth)
		{
			if (bCandidate)
			{
				DrawWorldLabel(Anchor, WorldHeight, Label, Color);
				return;
			}
			const FVector Screen = Project(Anchor.GetActorLocation() + FVector(0.f, 0.f, WorldHeight), false);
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
					const bool bAtLimit = bSabotage && Full->GetSelectedLanding() == (Index == 0 ? 0 : 2);
					if (bCandidate && (bAtLimit || Focus == Control))
					{
						continue;
					}
					const TCHAR* Label = bSabotage ? (Index == 0 ? TEXT("< AIM LEFT") : TEXT("AIM RIGHT >"))
						: (Index == 0 ? TEXT("LEFT LEVER") : TEXT("RIGHT LEVER"));
					Tag(*Control, 51.f, Label, bAtLimit ? Muted : Gold, 54.f);
				}
			}
		}
		if (bAim || Finale == EScapegoatFinaleStage::Flight)
		{
			const TCHAR* Names[] = { TEXT("LEFT / UNSAFE"), TEXT("CENTER / HAY"), TEXT("RIGHT / UNSAFE") };
			for (int32 Index = 0; Index < 3; ++Index)
			{
				if (bCandidate && Index != 1)
				{
					continue;
				}
				if (const AActor* Marker = Full->GetLandingMarker(Index))
				{
					Tag(*Marker, 94.f, bCandidate ? TEXT("HAY") : Names[Index],
						Index == Full->GetSelectedLanding() ? AimColor : bCandidate ? Gold : Muted, 67.f);
				}
			}
		}
		const FVector Marker = King->GetActorLocation() + FVector(0.f, 0.f, 122.f);
		if (Finale == EScapegoatFinaleStage::Flight && !Full->GetFinaleView())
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
		if (!bShowingBond && (!bCandidate || (Finale == EScapegoatFinaleStage::Flight || (bLastHit && Focus != King))))
		{
			Tag(*King, 122.f, TEXT("KING"), Gold, 37.f);
		}
		return;
	}

	if (bShowCatchStatus && Full && Full->UsesGoatcatcher())
	{
		if (IsValid(Catcher) && (bCatchWarning || Focus != Catcher)
			&& FVector::DistSquared2D(Catcher->GetActorLocation(), Goat->GetActorLocation()) < FMath::Square(850.f))
		{
			DrawWorldLabel(*Catcher, 125.f, bCatchWarning ? TEXT("! CATCH") : TEXT("GOATCATCHER"),
				bCatchWarning ? Gold : Cream, bCatchWarning);
		}
		if (bCatchWarning || bCaught || Goat->IsGoatcatcherImmune())
		{
			DrawRect(bCatchWarning ? FestivalDangerPanel : Panel, CenterX - 123.f * S, H * .64f, 246.f * S, 28.f * S);
			CenterText(bCaught ? TEXT("CAUGHT  /  STUNNED") : bCatchWarning ? TEXT("GOATCATCHER  /  DODGE")
				: TEXT("CATCH IMMUNITY"), CenterX, H * .64f + 3.f * S, bCaught || bCatchWarning ? Gold : Mint, .91f);
		}
	}

	const bool bGuardDemo = Prototype->IsGuardDemonstration();
	const EScapegoatKingState Phase = King->GetDemonstrationState();
	const float WarningFraction = King->GetWarningFraction();
	if (bCandidate)
	{
		const bool bFire = Full->IsFireWindingUp();
		const bool bOrganic = Full->UsesOrganicFestival();
		const int32 Day = Full->GetFestivalDay();
		if (bWarning)
		{
			int32 GuardCount = 0;
			bool bCanInterruptNearby = false;
			for (const ACharacter* Guard : { Full->GetGuard(), Full->GetSecondGuard() })
			{
				if (IsValid(Guard) && Full->IsGuardWindingUp(*Guard))
				{
					++GuardCount;
					bCanInterruptNearby |= FVector::DistSquared2D(Guard->GetActorLocation(), Goat->GetActorLocation())
						< FMath::Square(600.f) && !Full->IsGuardStrikeBlocked(*Guard);
					const bool bCovered = Full->UsesFestivalDepth() && Full->IsGuardStrikeBlocked(*Guard);
					DrawWorldLabel(*Guard, 129.f, bCovered ? TEXT("COVER SET") : TEXT("!  STRIKE"),
						bCovered ? Mint : FestivalDanger, true);
				}
			}
			if (const AActor* Brazier = Full->GetBrazier(); bFire && IsValid(Brazier))
			{
				DrawWorldLabel(*Brazier, 64.f, TEXT("!  FIRE"), FestivalDanger, true);
			}

			FString Threat = bFire ? TEXT("Fire burst") : TEXT("");
			if (GuardCount > 0)
			{
				Threat += bFire ? TEXT(" + ") : TEXT("");
				Threat += GuardCount > 1 ? TEXT("two guard strikes") : TEXT("guard strike");
			}
			const FString Warning = FString::Printf(TEXT("! DANGER   /   %s   /   %.1fs"),
				Threat.IsEmpty() ? Full->GetHazardName() : *Threat, King->GetStateTimeRemaining());
			constexpr float WarningScale = 1.22f;
			float WarningWidth = 0.f, WarningHeight = 0.f;
			GetTextSize(Warning, WarningWidth, WarningHeight, Font, WarningScale * S);
			const float CardWidth = FMath::Max(350.f * S, WarningWidth + 32.f * S);
			const float Left = CenterX - CardWidth * .5f;
			const FString PartialSave = bShowingBond ? FString() : Full->GetPartialSaveFeedback();
			const bool bShowFireHelp = (bOrganic || Full->UsesFestivalDepth()) && bFire && !bCanInterruptNearby;
			const float CardHeight = (!PartialSave.IsEmpty() || bCanInterruptNearby || bShowFireHelp ? 52.f : 35.f) * S;
			DrawRect(FestivalDangerPanel, Left, Margin, CardWidth, CardHeight);
			CenterText(Warning, CenterX, Margin + 6.f * S, Cream, WarningScale);
			if (!PartialSave.IsEmpty())
			{
				CenterText(PartialSave, CenterX, Margin + 27.f * S, Cream, .95f);
			}
			else if (bCanInterruptNearby)
			{
				const double BleatCooldown = Full->GetTacticalBleatCooldownRemaining();
				CenterText(BleatCooldown > 0.0
					? FString::Printf(TEXT("Headbutt   /   Bleat ready in %ds"), FMath::CeilToInt(BleatCooldown))
					: TEXT("Headbutt   /   Q to bleat"), CenterX, Margin + 27.f * S, Cream, .95f);
			}
			else if (bShowFireHelp)
			{
				CenterText(TEXT("Shove the king clear   /   Quench the brazier"), CenterX, Margin + 27.f * S, Cream, .95f);
			}
			DrawRect(FestivalDanger, Left, Margin + CardHeight - 3.f * S, CardWidth * WarningFraction, 3.f * S);
		}
		else if (bOrganic && !bActTitle && !bShowingBond
			&& (Phase == EScapegoatKingState::Approach || King->IsApproachDelayed() || King->IsDetouring()))
		{
			const TCHAR* Intent = Day == 1 ? (Full->WasCeremonySpoiled() ? TEXT("Toast scattered. Set up for the duel.") : TEXT("The king is heading for the toast."))
				: Day == 2 ? TEXT("The guard is closing in on the king.")
				: Day == 3 ? (Full->IsFireDoused() ? TEXT("Fire out. Set up for the next stunt.") : TEXT("The brazier is lit. Keep the king clear."))
				: Full->IsFireDoused() ? TEXT("The guards are closing in.") : TEXT("Guards closing in. The brazier is lit.");
			if (King->IsApproachDelayed())
			{
				Intent = TEXT("King sidetracked. Use the opening.");
			}
			float Width = 0.f, Height = 0.f;
			GetTextSize(Intent, Width, Height, Font, 1.02f * S);
			DrawRect(Panel, CenterX - Width * .5f - 12.f * S, Margin, Width + 24.f * S, 28.f * S);
			CenterText(Intent, CenterX, Margin + 5.f * S, Gold, 1.02f);
		}

		if (bSabotage && !bShowingBond)
		{
			const bool bToast = Day == 1 && !Full->WasCeremonySpoiled();
			const bool bNeedWater = (Day == 3 || Day == 4) && !Full->IsFireDoused();
			const AActor* Primary = bToast ? Full->GetCeremonyTable() : bNeedWater ? Full->GetWaterBarrel() : nullptr;
			const AActor* Alternate = bOrganic && bNeedWater ? Full->GetReserveWaterBarrel() : nullptr;
			for (const AActor* Objective : { Primary, Alternate })
			{
				if (IsValid(Objective) && Focus != Objective && FVector::DistSquared(Objective->GetActorLocation(),
					Goat->GetActorLocation()) < FMath::Square(1050.f))
				{
					DrawWorldLabel(*Objective, bToast ? 83.f : 57.f, bToast ? TEXT("ROYAL TOAST") : TEXT("WATER BARREL"), Gold);
				}
			}
		}
		if (bShowFestivalHints && !Full->HasStrongPropLaunch() && !Full->ShouldShowWeakPropHint())
		{
			const AActor* Crate = Full->GetFirstPracticeCrate();
			if (IsValid(Crate) && !Crate->IsHidden()
				&& FVector::DistSquared2D(Crate->GetActorLocation(), Goat->GetActorLocation()) < FMath::Square(600.f))
			{
				DrawWorldLabel(*Crate, 74.f, TEXT("Sprint + Headbutt to launch objects!"), Gold);
			}
		}
		return;
	}

	FString Status;
	FLinearColor StatusColor = Gold;
	switch (Phase)
	{
	case EScapegoatKingState::Approach:
		Status = Prototype->CanApproachStation() ? FString::Printf(TEXT("APPROACHING  /  %s"), Prototype->GetHazardName())
			: TEXT("SAFE PRACTICE  /  Try the props");
		if (Playground)
		{
			Status = FString::Printf(TEXT("%s / %s"), bDynamic ? TEXT("DYNAMIC PLAYGROUND") : TEXT("PHYSICAL PLAYGROUND"),
				Playground->GetImpactPresetName());
		}
		if (bSabotage && Full->GetFestivalDay() == 1)
		{
			Status = Full->WasCeremonySpoiled() ? TEXT("THE ROYAL TOAST IS TOAST") : TEXT("THE ROYAL TOAST");
		}
		else if (bSabotage && Full->GetFestivalDay() == 3 && Full->IsFireDoused())
		{
			Status = TEXT("BRAZIER OUT");
		}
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
		DrawRect(Gold, CenterX - 209.f * S, Margin + 30.f * S,
			418.f * S * WarningFraction, 3.f * S);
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

	const bool bFrustrated = !bWarning && Courtyard && Courtyard->IsKingFrustrated();
	const bool bKingDown = bDynamic && Courtyard->IsCharacterDown(*King);
	const bool bKingBraced = bDynamic && Courtyard->IsCharacterBraced(*King);
	const TCHAR* KingLabel = bWarning ? (bCourtyard || bGuardDemo ? TEXT("! KING IN DANGER") : TEXT("! HIT KING"))
		: bKingDown ? TEXT("KING DOWN") : bKingBraced ? TEXT("KING BRACED") : bFrustrated ? TEXT("ROYALLY ANNOYED")
		: King->IsStaggerResistant() ? TEXT("KING BRACED") : TEXT("KING");
	if (!bShowingBond || bWarning)
	{
		DrawMarker(King->GetActorLocation() + FVector(0.f, 0.f, 121.f), KingLabel,
			bWarning || bFrustrated ? Gold : StatusColor, bWarning || bFrustrated ? 146.f : 106.f, bWarning);
	}
	if (Playground)
	{
		if (const AActor* Crate = Playground->GetCrateLead())
		{
			DrawMarker(Crate->GetActorLocation() + FVector(0.f, 0.f, 48.f), TEXT("CRATE CHAIN"), Mint, 112.f, false);
		}
		if (const AActor* Cover = Playground->GetPursuitCover())
		{
			DrawMarker(Cover->GetActorLocation() + FVector(0.f, 0.f, 54.f), TEXT("COVER TABLE"), Mint, 112.f, false);
		}
	}
	if (bSabotage)
	{
		if (Full->GetFestivalDay() == 1 && !Full->WasCeremonySpoiled())
		{
			if (const AActor* Table = Full->GetCeremonyTable())
			{
				DrawMarker(Table->GetActorLocation() + FVector(0.f, 0.f, 83.f), TEXT("ROYAL TOAST"), Gold, 115.f, false);
			}
		}
		if (Full->GetFestivalDay() >= 3)
		{
			const bool bDoused = Full->IsFireDoused();
			if (const AActor* Brazier = Full->GetBrazier())
			{
				DrawMarker(Brazier->GetActorLocation() + FVector(0.f, 0.f, 45.f),
					bDoused ? TEXT("BRAZIER OUT") : Full->IsFireWindingUp() ? TEXT("! FIRE") : TEXT("BRAZIER"),
					bDoused ? Mint : Gold, 115.f, Full->IsFireWindingUp());
			}
			if (const AActor* Barrel = Full->GetWaterBarrel(); Barrel && !bDoused)
			{
				DrawMarker(Barrel->GetActorLocation() + FVector(0.f, 0.f, 52.f), TEXT("WATER BARREL"), Mint, 116.f, false);
			}
			if (const AActor* Reserve = Full->GetReserveWaterBarrel(); Reserve && bDoused)
			{
				DrawMarker(Reserve->GetActorLocation() + FVector(0.f, 0.f, 52.f), TEXT("SPARE FOR CHAOS"), Mint, 145.f, false);
			}
		}
	}
	for (const ACharacter* Guard : { Prototype->GetGuard(), Prototype->GetSecondGuard() })
	{
		if (IsValid(Guard) && (bCourtyard || bGuardDemo))
		{
			const bool bWindup = Prototype->IsGuardWindingUp(*Guard);
			const bool bDistracted = Courtyard && Courtyard->IsGuardDistracted(*Guard);
			const bool bCover = (bSabotage || bDynamic) && bWindup && Courtyard->IsGuardStrikeBlocked(*Guard);
			const bool bDown = bDynamic && Courtyard->IsCharacterDown(*Guard);
			const bool bBraced = bDynamic && Courtyard->IsCharacterBraced(*Guard);
			const TCHAR* Label = bDown ? TEXT("GUARD DOWN") : bDistracted ? TEXT("DISTRACTED")
				: bCover ? TEXT("COVER IN PLACE") : bWindup ? (bCourtyard ? TEXT("! STRIKE") : TEXT("! HIT GUARD")) : TEXT("GUARD");
			const float Height = bCourtyard && bWindup ? (Guard == Prototype->GetSecondGuard() ? 214.f : 176.f) : 137.f;
			DrawMarker(Guard->GetActorLocation() + FVector(0.f, 0.f, Height),
				bBraced && !bDown && !bWindup ? TEXT("GUARD BRACED") : Label,
				bDistracted || bCover || bDown ? Mint : Violet, bDistracted || bCover || bBraced ? 123.f : bWindup && !bCourtyard ? 130.f : 78.f, bWindup);
		}
	}
}
