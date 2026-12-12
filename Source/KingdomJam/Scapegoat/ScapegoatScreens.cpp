#include "ScapegoatHUD.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Input/Reply.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Rendering/DrawElements.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr TCHAR Courtyard[] = TEXT("/Game/Scapegoat/Lvl_ScapegoatCourtyard");
	const FLinearColor Ink(0.021f, 0.016f, 0.027f);
	const FLinearColor Card(0.048f, 0.032f, 0.045f);
	const FLinearColor Parchment(0.95f, 0.87f, 0.73f);
	const FLinearColor Soft(0.71f, 0.63f, 0.58f);
	const FLinearColor Brass(0.87f, 0.57f, 0.25f);
	const FLinearColor Laurel(0.58f, 0.84f, 0.49f);
	const FLinearColor Carmine(0.97f, 0.36f, 0.29f);

	const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	}

	TSharedRef<STextBlock> Lettering(const TCHAR* Text, int32 Size, FName Weight, FLinearColor Color, int32 Tracking = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Weight, Size);
		Font.LetterSpacing = Tracking;
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).ColorAndOpacity(Color)
			.Justification(ETextJustify::Center);
	}

	class SGoatSeal : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGoatSeal) {}
			SLATE_ARGUMENT(FLinearColor, Tint)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args) { Tint = Args._Tint; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(96.f, 96.f); }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const auto Stroke = [&](std::initializer_list<FVector2D> Points, float Opacity, float Thickness)
			{
				TArray<FVector2D> Path(Points);
				FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Path,
					ESlateDrawEffect::None, Tint.CopyWithNewOpacity(Opacity), true, Thickness);
			};
			Stroke({{13, 16}, {48, 7}, {83, 16}, {81, 57}, {72, 72}, {48, 89}, {24, 72}, {15, 57}, {13, 16}}, 0.62f, 1.5f);
			Stroke({{30, 43}, {25, 30}, {26, 19}, {35, 29}, {39, 39}, {48, 37}, {57, 39},
				{61, 29}, {70, 19}, {71, 30}, {66, 43}, {61, 48}, {57, 63}, {48, 72}, {39, 63},
				{35, 48}, {30, 43}}, 1.f, 2.2f);
			Stroke({{41, 48}, {44, 49}}, 1.f, 2.2f);
			Stroke({{52, 49}, {55, 48}}, 1.f, 2.2f);
			Stroke({{44, 61}, {48, 63}, {52, 61}}, 0.86f, 1.6f);
			return Layer;
		}

	private:
		FLinearColor Tint;
	};

	class SFestivalScreen : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFestivalScreen) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
			SLATE_EVENT(FSimpleDelegate, OnBack)
			SLATE_EVENT(FSimpleDelegate, OnRestart)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			OnBack = Args._OnBack;
			OnRestart = Args._OnRestart;
			ChildSlot[Args._Content.Widget];
		}

		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
		{
			if (!Event.IsRepeat() && ((Event.GetKey() == EKeys::Escape && OnBack.ExecuteIfBound())
				|| (Event.GetKey() == EKeys::R && OnRestart.ExecuteIfBound())))
			{
				return FReply::Handled();
			}
			return FReply::Unhandled();
		}

	private:
		FSimpleDelegate OnBack;
		FSimpleDelegate OnRestart;
	};
}

AScapegoatMenuMode::AScapegoatMenuMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AScapegoatHUD::StaticClass();
	MenuAudio = CreateDefaultSubobject<UScapegoatAudio>(TEXT("MenuAudio"));
}

void AScapegoatMenuMode::StartPlay()
{
	Super::StartPlay();
	MenuAudio->PlayMenuMusic();
}

FName AScapegoatMenuMode::GetMenuMap()
{
	return FName(Courtyard);
}

void AScapegoatHUD::ShowScreen(EScapegoatScreen Screen)
{
	APlayerController* Player = GetOwningPlayerController();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Player || !Player->IsLocalController() || !Viewport || ActiveScreen == Screen)
	{
		return;
	}
	RemoveScreen();
	ActiveScreen = Screen;
	const bool bFrontEnd = Screen == EScapegoatScreen::Main || Screen == EScapegoatScreen::Controls;
	const FLinearColor Accent = Screen == EScapegoatScreen::Victory ? Laurel
		: Screen == EScapegoatScreen::Defeat ? Carmine : Brass;
	const TCHAR* Title = TEXT("SCAPEGOAT");
	const TCHAR* Subtitle = TEXT("He's immortal. You're not.");
	switch (Screen)
	{
	case EScapegoatScreen::Controls: Title = TEXT("CONTROLS"); Subtitle = nullptr; break;
	case EScapegoatScreen::Paused: Title = TEXT("PAUSED"); Subtitle = nullptr; break;
	case EScapegoatScreen::Victory: Title = TEXT("VICTORY"); Subtitle = TEXT("The king lives. So does the goat."); break;
	case EScapegoatScreen::Defeat: Title = TEXT("DEFEAT"); Subtitle = TEXT("The king's wounds were too much to bear."); break;
	default: break;
	}

	TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	if (Screen != EScapegoatScreen::Controls)
	{
		Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 11)
		[
			SNew(SGoatSeal).Tint(Accent)
		];
	}
	Content->AddSlot().AutoHeight().HAlign(HAlign_Center)
	[
		Lettering(Title, Screen == EScapegoatScreen::Main ? 60 : 46, TEXT("Bold"), Accent, 145)
	];
	if (Subtitle)
	{
		Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 9, 0, 0)
		[
			Lettering(Subtitle, 22, TEXT("Italic"), Parchment)
		];
	}

	if (Screen == EScapegoatScreen::Controls)
	{
		const TCHAR* Keys[] = { TEXT("W A S D"), TEXT("Mouse"), TEXT("Left Shift"), TEXT("Space"),
			TEXT("Left Mouse"), TEXT("Q"), TEXT("Esc"), TEXT("R") };
		const TCHAR* Actions[] = { TEXT("Move"), TEXT("Look"), TEXT("Sprint"), TEXT("Jump"),
			TEXT("Headbutt"), TEXT("Bleat"), TEXT("Pause"), TEXT("Restart") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
		{
			Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, Index == 0 ? 20.f : 2.f, 0, 2.f)
			[
				SNew(SBox).WidthOverride(348.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Left)
					[Lettering(Keys[Index], 16, TEXT("Bold"), Accent)]
					+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)
					[Lettering(Actions[Index], 17, TEXT("Regular"), Parchment)]
				]
			];
		}
	}

	if (Screen == EScapegoatScreen::Victory || Screen == EScapegoatScreen::Defeat)
	{
		if (const AScapegoatFullGame* Festival = GetWorld()->GetAuthGameMode<AScapegoatFullGame>())
		{
			const FString Result = FString::Printf(TEXT("Day %d of 5   •   %d%% health left"),
				Festival->GetFestivalDay(), FMath::RoundToInt(Festival->GetHealthFraction() * 100.f));
			Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 0)
			[Lettering(*Result, 16, TEXT("Regular"), Soft)];
		}
	}

	Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 23, 0, 15)
	[
		SNew(SBox).WidthOverride(348.f).HeightOverride(1.f)
		[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Accent.CopyWithNewOpacity(0.5f)).Padding(0)]
	];

	TSharedPtr<SButton> FirstButton;
	const auto AddButton = [&](const TCHAR* Label, FSimpleDelegate Click)
	{
		const bool bPrimary = !FirstButton;
		TSharedRef<SButton> Button = SNew(SButton)
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.ButtonColorAndOpacity(bPrimary ? Accent : FLinearColor(0.22f, 0.17f, 0.21f))
			.OnClicked_Lambda([Click]
			{
				Click.ExecuteIfBound();
				return FReply::Handled();
			})
			[Lettering(Label, 17, TEXT("Bold"), Parchment)];
		Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4)
		[
			SNew(SBox).WidthOverride(348.f).HeightOverride(44.f)[Button]
		];
		if (bPrimary)
		{
			FirstButton = Button;
		}
	};

	FSimpleDelegate Back;
	FSimpleDelegate Restart;
	if (Screen == EScapegoatScreen::Main)
	{
		const auto PlayFestival = [this](const TCHAR* Options)
		{
			return FSimpleDelegate::CreateWeakLambda(this, [this, Options]
			{
				UGameplayStatics::OpenLevel(this, AScapegoatMenuMode::GetMenuMap(), true, Options);
			});
		};
		AddButton(TEXT("Play"), PlayFestival(TEXT("game=ScapegoatFull?SG21C?SG22")));
		AddButton(TEXT("Play SG-21C"), PlayFestival(TEXT("game=ScapegoatFull?SG21C")));
		AddButton(TEXT("Play SG-21B"), PlayFestival(TEXT("game=ScapegoatFull?SG21B")));
		AddButton(TEXT("Controls"), FSimpleDelegate::CreateWeakLambda(this, [this] { ShowScreen(EScapegoatScreen::Controls); }));
		AddButton(TEXT("Quit"), FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
		}));
	}
	else if (Screen == EScapegoatScreen::Controls)
	{
		Back = FSimpleDelegate::CreateWeakLambda(this, [this] { ShowScreen(EScapegoatScreen::Main); });
		AddButton(TEXT("Back"), Back);
	}
	else
	{
		if (Screen == EScapegoatScreen::Paused)
		{
			Back = FSimpleDelegate::CreateUObject(this, &AScapegoatHUD::ResumeFestival);
			AddButton(TEXT("Resume"), Back);
		}
		Restart = FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			GetWorld()->GetAuthGameMode<AScapegoatFullGame>()->RestartRound();
		});
		AddButton(TEXT("Restart"), Restart);
		AddButton(TEXT("Main Menu"), FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			GetWorld()->GetAuthGameMode<AScapegoatFullGame>()->LeaveForMainMenu();
		}));
	}

	ScreenWidget = SNew(SFestivalScreen).OnBack(Back).OnRestart(Restart)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(WhiteBrush()).Padding(0)
			.BorderBackgroundColor(Ink.CopyWithNewOpacity(bFrontEnd ? 1.f : 0.78f))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24.f)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[
				SNew(SBox).WidthOverride(604.f)
				[
					SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Accent.CopyWithNewOpacity(0.73f))
					.Padding(FMargin(1.f, 3.f, 1.f, 1.f))
					[
						SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Card).Padding(FMargin(25.f, 26.f))
						[Content]
					]
				]
			]
		]
	];
	Viewport->AddViewportWidgetContent(ScreenWidget.ToSharedRef(), 20);
	FInputModeUIOnly Input;
	Input.SetWidgetToFocus(FirstButton);
	Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->FlushPressedKeys();
	Player->SetInputMode(Input);
	Player->bShowMouseCursor = true;
}

void AScapegoatHUD::RemoveScreen()
{
	if (ScreenWidget)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(ScreenWidget.ToSharedRef());
		}
		ScreenWidget.Reset();
	}
	ActiveScreen = EScapegoatScreen::None;
}

void AScapegoatHUD::PauseFestival()
{
	const AScapegoatFullGame* Festival = GetWorld()->GetAuthGameMode<AScapegoatFullGame>();
	if (!Festival || Festival->GetRoundState() != EScapegoatRound::Playing || ActiveScreen != EScapegoatScreen::None
		|| !UGameplayStatics::SetGamePaused(this, true))
	{
		return;
	}
	ShowScreen(EScapegoatScreen::Paused);
}

void AScapegoatHUD::ResumeFestival()
{
	if (ActiveScreen == EScapegoatScreen::Paused && UGameplayStatics::SetGamePaused(this, false))
	{
		RemoveScreen();
		if (APlayerController* Player = GetOwningPlayerController())
		{
			FInputModeGameOnly Input;
			Input.SetConsumeCaptureMouseDown(false);
			Player->SetInputMode(Input);
			Player->bShowMouseCursor = false;
		}
	}
}

void AScapegoatHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveScreen();
	Super::EndPlay(EndPlayReason);
}
