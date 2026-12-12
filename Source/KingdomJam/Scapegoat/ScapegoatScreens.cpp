#include "ScapegoatHUD.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/FontFace.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Input/Reply.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Rendering/DrawElements.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatPalette.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Images/SImage.h"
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
	const FLinearColor& MenuInk = ScapegoatPalette::Ink;
	const FLinearColor& MenuBurgundy = ScapegoatPalette::Burgundy;
	const FLinearColor& MenuGold = ScapegoatPalette::Gold;
	const FLinearColor& MenuIvory = ScapegoatPalette::Ivory;
	const FLinearColor& MenuQuiet = ScapegoatPalette::Quiet;
	const FLinearColor& MenuRule = ScapegoatPalette::Rule;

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

	TSharedRef<STextBlock> MenuText(const TCHAR* Text, const FSlateFontInfo& Font, FLinearColor Color,
		const FVector2D& Shadow = FVector2D::ZeroVector)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).ColorAndOpacity(Color)
			.ShadowOffset(Shadow).ShadowColorAndOpacity(MenuInk);
	}

	TSharedRef<SWidget> MenuLine(FLinearColor Color)
	{
		return SNew(SBox).HeightOverride(1.f)
			[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(Color).Padding(0)];
	}

	const FButtonStyle& MenuButtonStyle(bool bPrimary, bool bQuiet)
	{
		const auto MakeStyle = [](FLinearColor Normal, FLinearColor Hover, FLinearColor Press)
		{
			return FButtonStyle().SetNormal(FSlateColorBrush(Normal)).SetHovered(FSlateColorBrush(Hover))
				.SetPressed(FSlateColorBrush(Press)).SetNormalPadding(FMargin(18, 8)).SetPressedPadding(FMargin(18, 9, 18, 7));
		};
		static const FButtonStyle Primary = MakeStyle(MenuGold, FLinearColor(FColor::FromHex(TEXT("FFDA90"))),
			FLinearColor(FColor::FromHex(TEXT("D2A258"))));
		static const FButtonStyle Secondary = MakeStyle(MenuBurgundy, FLinearColor(FColor::FromHex(TEXT("61303F"))),
			FLinearColor(FColor::FromHex(TEXT("793B49"))));
		static const FButtonStyle Quiet = MakeStyle(FLinearColor::Transparent, MenuBurgundy,
			FLinearColor(FColor::FromHex(TEXT("61303F"))));
		return bPrimary ? Primary : bQuiet ? Quiet : Secondary;
	}

	class SMenuArt : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMenuArt) {}
			SLATE_ARGUMENT(const UTexture2D*, Backdrop)
			SLATE_ARGUMENT(const UTexture2D*, Characters)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			const auto SetImage = [](FSlateBrush& Brush, const UTexture2D* Texture)
			{
				Brush.SetResourceObject(const_cast<UTexture2D*>(Texture));
				Brush.ImageSize = FVector2D(1140, 1080);
				Brush.DrawAs = Texture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
			};
			SetImage(BackdropBrush, Args._Backdrop);
			SetImage(CharactersBrush, Args._Characters);
			SetClipping(EWidgetClipping::ClipToBoundsAlways);
			ChildSlot
			[
				SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(FLinearColor(FColor::FromHex(TEXT("A77859"))))
				.HAlign(HAlign_Fill).VAlign(VAlign_Fill).Padding(0)
				[
					SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
					[
						SNew(SBox).WidthOverride(1140.f).HeightOverride(1080.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[SNew(SImage).Image(&BackdropBrush)]
							+ SOverlay::Slot()[SNew(SImage).Image(&CharactersBrush)]
						]
					]
				]
			];
		}

	private:
		FSlateBrush BackdropBrush;
		FSlateBrush CharactersBrush;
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
	static ConstructorHelpers::FObjectFinder<UTexture2D> Backdrop(TEXT("/Game/Scapegoat/UI/Menu/T_MenuCourtyard.T_MenuCourtyard"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Characters(TEXT("/Game/Scapegoat/UI/Menu/T_MenuCharacters.T_MenuCharacters"));
	static ConstructorHelpers::FObjectFinder<UFontFace> Face(TEXT("/Game/Scapegoat/UI/Fonts/DMSerifDisplay.DMSerifDisplay"));
	MenuBackdrop = Backdrop.Object;
	MenuCharacters = Characters.Object;
	MenuDisplayFace = Face.Object;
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
	TSharedPtr<SButton> FirstButton;
	const bool bFrontEnd = Screen == EScapegoatScreen::Main || Screen == EScapegoatScreen::Controls
		|| Screen == EScapegoatScreen::Comparisons;
	ScreenWidget = bFrontEnd ? BuildMenuScreen(Screen, FirstButton) : BuildRoundScreen(Screen, FirstButton);
	Viewport->AddViewportWidgetContent(ScreenWidget.ToSharedRef(), 20);
	FInputModeUIOnly Input;
	Input.SetWidgetToFocus(FirstButton);
	Input.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->FlushPressedKeys();
	Player->SetInputMode(Input);
	Player->bShowMouseCursor = true;
}

TSharedRef<SWidget> AScapegoatHUD::BuildMenuScreen(EScapegoatScreen Screen, TSharedPtr<SButton>& FirstButton)
{
	const AScapegoatMenuMode* FrontEnd = GetWorld()->GetAuthGameMode<AScapegoatMenuMode>();
	TSharedPtr<FCompositeFont> DisplayFamily;
	if (FrontEnd && FrontEnd->GetMenuDisplayFace())
	{
		DisplayFamily = MakeShared<FCompositeFont>();
		FTypefaceEntry& Face = DisplayFamily->DefaultTypeface.Fonts.AddDefaulted_GetRef();
		Face.Name = TEXT("Regular");
		Face.Font = FFontData(FrontEnd->GetMenuDisplayFace());
	}

	TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	const bool bMain = Screen == EScapegoatScreen::Main;
	const bool bControls = Screen == EScapegoatScreen::Controls;
	FSimpleDelegate Back;
	if (bMain)
	{
		Content->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, 17)
		[
			SNew(SBox).WidthOverride(52).HeightOverride(52)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SGoatSeal).Tint(MenuGold)]]
		];
	}
	else
	{
		Back = FSimpleDelegate::CreateWeakLambda(this, [this] { ShowScreen(EScapegoatScreen::Main); });
	}

	const int32 TitleSize = bMain ? 82 : 54;
	FSlateFontInfo Display = DisplayFamily ? FSlateFontInfo(DisplayFamily, TitleSize)
		: FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), TitleSize);
	Display.LetterSpacing = bMain ? 45 : 0;
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, bMain ? 2 : 21)
	[
		SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
		[
			MenuText(bMain ? TEXT("SCAPEGOAT") : bControls ? TEXT("Controls") : TEXT("Comparison modes"),
				Display, MenuGold, FVector2D(0, 2))
		]
	];
	if (bMain)
	{
		Content->AddSlot().AutoHeight().Padding(0, 2, 0, 28)
		[
			MenuText(TEXT("He's immortal. You're not."), FCoreStyle::GetDefaultFontStyle(TEXT("Italic"), 25), MenuIvory)
		];
	}
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, bMain ? 18 : 8)[MenuLine(MenuRule)];

	const auto AddButton = [&](const TCHAR* Label, FSimpleDelegate Click, bool bPrimary, bool bQuiet = false)
	{
		const FLinearColor TextColor = bPrimary ? MenuInk : bQuiet ? MenuQuiet : MenuIvory;
		const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle(bQuiet ? TEXT("Regular") : TEXT("Bold"), bPrimary ? 21 : 18);
		TSharedRef<SButton> Button = SNew(SButton)
			.ButtonStyle(&MenuButtonStyle(bPrimary, bQuiet)).HAlign(HAlign_Fill).VAlign(VAlign_Center)
			.OnClicked_Lambda([Click]
			{
				Click.ExecuteIfBound();
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[MenuText(Label, LabelFont, TextColor)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[MenuText(bPrimary || bQuiet ? TEXT("→") : TEXT(""), LabelFont, TextColor)]
			];
		Button->SetTag(FName(Label));
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, bQuiet ? 0.f : 8.f)
		[
			SNew(SBox).HeightOverride(bPrimary ? 55.f : bQuiet ? 43.f : 46.f)[Button]
		];
		if (!FirstButton)
		{
			FirstButton = Button;
		}
	};
	const auto PlayFestival = [this](const TCHAR* Options)
	{
		return FSimpleDelegate::CreateWeakLambda(this, [this, Options]
		{
			UGameplayStatics::OpenLevel(this, AScapegoatMenuMode::GetMenuMap(), true, Options);
		});
	};

	if (bMain)
	{
		AddButton(TEXT("Play"), PlayFestival(TEXT("game=ScapegoatFull?SG21C?SG22")), true);
		AddButton(TEXT("Controls"), FSimpleDelegate::CreateWeakLambda(this, [this] { ShowScreen(EScapegoatScreen::Controls); }), false);
		AddButton(TEXT("Quit"), FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			UKismetSystemLibrary::QuitGame(this, GetOwningPlayerController(), EQuitPreference::Quit, false);
		}), false);
#if !UE_BUILD_SHIPPING
		Content->AddSlot().AutoHeight().Padding(0, 17, 0, 4)[MenuLine(MenuRule)];
		AddButton(TEXT("Comparison modes"), FSimpleDelegate::CreateWeakLambda(this, [this]
		{
			ShowScreen(EScapegoatScreen::Comparisons);
		}), false, true);
#endif
	}
	else if (bControls)
	{
		const TCHAR* Keys[] = { TEXT("W  A  S  D"), TEXT("Mouse"), TEXT("Left Shift"), TEXT("Space"),
			TEXT("Left Mouse"), TEXT("Q"), TEXT("Esc"), TEXT("R") };
		const TCHAR* Actions[] = { TEXT("Move"), TEXT("Look"), TEXT("Sprint"), TEXT("Jump"),
			TEXT("Headbutt"), TEXT("Bleat"), TEXT("Pause"), TEXT("Restart") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
		{
			Content->AddSlot().AutoHeight()
			[
				SNew(SBox).HeightOverride(42)
				[
					SNew(SOverlay)
					+ SOverlay::Slot().VAlign(VAlign_Bottom)[MenuLine(MenuRule)]
					+ SOverlay::Slot()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[MenuText(Actions[Index], FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 19), MenuIvory)]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(MenuIvory).Padding(FMargin(11, 4))
							[MenuText(Keys[Index], FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15), MenuInk)]
						]
					]
				]
			];
		}
		Content->AddSlot().AutoHeight().Padding(0, 15, 0, 0)[SNew(SBox)];
		AddButton(TEXT("Back"), Back, true);
	}
#if !UE_BUILD_SHIPPING
	else
	{
		AddButton(TEXT("SG-21C · Dynamic Festival"), PlayFestival(TEXT("game=ScapegoatFull?SG21C")), false);
		AddButton(TEXT("SG-21B · Festival"), PlayFestival(TEXT("game=ScapegoatFull?SG21B")), false);
		Content->AddSlot().AutoHeight().Padding(0, 13, 0, 6)[MenuLine(MenuRule)];
		AddButton(TEXT("Back"), Back, true);
	}
#endif

	return SNew(SFestivalScreen).OnBack(Back)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(.438)
		[
			SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(MenuInk).Padding(FMargin(44, 24))
			.HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[SNew(SBox).WidthOverride(440)[Content]]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(2)
			[SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(MenuGold).Padding(0)]
		]
		+ SHorizontalBox::Slot().FillWidth(.562)
		[
			SNew(SMenuArt).Backdrop(FrontEnd ? FrontEnd->GetMenuBackdrop() : nullptr)
				.Characters(FrontEnd ? FrontEnd->GetMenuCharacters() : nullptr)
		]
	];
}

TSharedRef<SWidget> AScapegoatHUD::BuildRoundScreen(EScapegoatScreen Screen, TSharedPtr<SButton>& FirstButton)
{
	const FLinearColor Accent = Screen == EScapegoatScreen::Victory ? Laurel
		: Screen == EScapegoatScreen::Defeat ? Carmine : Brass;
	const TCHAR* Title = TEXT("SCAPEGOAT");
	const TCHAR* Subtitle = TEXT("He's immortal. You're not.");
	switch (Screen)
	{
	case EScapegoatScreen::Paused: Title = TEXT("PAUSED"); Subtitle = nullptr; break;
	case EScapegoatScreen::Victory: Title = TEXT("VICTORY"); Subtitle = TEXT("The king lives. So does the goat."); break;
	case EScapegoatScreen::Defeat: Title = TEXT("DEFEAT"); Subtitle = TEXT("The king's wounds were too much to bear."); break;
	default: break;
	}

	TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 11)
	[
		SNew(SGoatSeal).Tint(Accent)
	];
	Content->AddSlot().AutoHeight().HAlign(HAlign_Center)
	[
		Lettering(Title, 46, TEXT("Bold"), Accent, 145)
	];
	if (Subtitle)
	{
		Content->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 9, 0, 0)
		[
			Lettering(Subtitle, 22, TEXT("Italic"), Parchment)
		];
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
	if (Screen == EScapegoatScreen::Paused)
	{
		Back = FSimpleDelegate::CreateUObject(this, &AScapegoatHUD::ResumeFestival);
		AddButton(TEXT("Resume"), Back);
	}
	const FSimpleDelegate Restart = FSimpleDelegate::CreateWeakLambda(this, [this]
	{
		GetWorld()->GetAuthGameMode<AScapegoatFullGame>()->RestartRound();
	});
	AddButton(TEXT("Restart"), Restart);
	AddButton(TEXT("Main Menu"), FSimpleDelegate::CreateWeakLambda(this, [this]
	{
		GetWorld()->GetAuthGameMode<AScapegoatFullGame>()->LeaveForMainMenu();
	}));

	return SNew(SFestivalScreen).OnBack(Back).OnRestart(Restart)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(WhiteBrush()).Padding(0)
			.BorderBackgroundColor(Ink.CopyWithNewOpacity(0.78f))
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
