#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Input/Events.h"
#include "Layout/Children.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatHUD.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatMenuTest, "Scapegoat.MenuIdentity",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ScapegoatMenuFixture
{
	TSharedPtr<SWidget> FindTag(const TSharedRef<SWidget>& Widget, FName Tag)
	{
		if (Widget->GetTag() == Tag)
		{
			return Widget;
		}
		FChildren* Children = Widget->GetChildren();
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (TSharedPtr<SWidget> Match = FindTag(Children->GetChildAt(Index), Tag))
			{
				return Match;
			}
		}
		return nullptr;
	}

	void Press(FKey Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	bool Activate(const TSharedRef<SWidget>& Window, const TCHAR* Label)
	{
		TSharedPtr<SWidget> Widget = FindTag(Window, FName(Label));
		FSlateApplication& Slate = FSlateApplication::Get();
		if (!Widget || (Slate.GetUserFocusedWidget(0) != Widget && !Slate.SetKeyboardFocus(Widget)))
		{
			return false;
		}
		Press(EKeys::Enter);
		return true;
	}

	void Hover(const TSharedRef<SWidget>& Widget)
	{
		// The offscreen viewport has no native cursor. Send the standard
		// pointer-enter notification to the button at its laid-out position.
		const FGeometry& Geometry = Widget->GetCachedGeometry();
		const FVector2D Position = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5);
		Widget->OnMouseEnter(Geometry, FPointerEvent(0, Position, Position - FVector2D(1, 0),
			TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState()));
	}

	class FExerciseMenu final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseMenu(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Menu fixture timed out at page %d route %d"), Page, Route));
				return true;
			}
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World())
				{
					return Exercise(*Context.World());
				}
			}
			return false;
		}

	private:
		void Capture(const TCHAR* Filename) const
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("SG27Capture")))
			{
				const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG27A/Evidence"));
				IFileManager::Get().MakeDirectory(*Directory, true);
				FScreenshotRequest::RequestScreenshot(Directory / Filename, true, false);
			}
		}

		bool Exercise(UWorld& World)
		{
			if (AScapegoatFullGame* Festival = World.GetAuthGameMode<AScapegoatFullGame>())
			{
				if (!bTravelling || !Festival->GetGuard())
				{
					return false;
				}
				Test.TestEqual(TEXT("The chosen menu route preserves its dynamic interaction option"),
					Festival->UsesDynamicInteractions(), Route != 1);
				Test.TestEqual(TEXT("Only Play loads the production guard"), Festival->GetGuard()->IsA<AScapegoatGuard>(), Route == 2);
				if (++Route == 3)
				{
					return true;
				}
				bTravelling = false;
				Festival->LeaveForMainMenu();
				return false;
			}
			AScapegoatMenuMode* Menu = World.GetAuthGameMode<AScapegoatMenuMode>();
			UGameViewportClient* Viewport = World.GetGameViewport();
			const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
			if (!Menu || !Window || bTravelling)
			{
				return false;
			}

			const UScapegoatAudio& Audio = *Menu->FindComponentByClass<UScapegoatAudio>();
			const TSharedPtr<SWidget> Play = FindTag(Window.ToSharedRef(), TEXT("Play"));
			switch (Page)
			{
			case 0:
				if (!Play || Play->GetCachedGeometry().GetLocalSize().X <= 1.)
				{
					return false;
				}
				Music = Audio.GetMusicPlayer();
				Test.TestTrue(TEXT("The looping menu music plays"), Music.IsValid() && Music->IsPlaying());
				Test.TestTrue(TEXT("Comparison builds are separate from Play"),
					!FindTag(Window.ToSharedRef(), TEXT("SG-21C · Dynamic Festival")) && FindTag(Window.ToSharedRef(), TEXT("Quit")));
				Capture(TEXT("01-main-menu.png"));
				break;
			case 1:
				Hover(Play.ToSharedRef());
				Test.TestTrue(TEXT("Play reacts to pointer hover"), Play->IsHovered());
				Capture(TEXT("02-play-hover.png"));
				break;
			case 2:
				Test.TestTrue(TEXT("Controls opens from the main menu"), Activate(Window.ToSharedRef(), TEXT("Controls")));
				break;
			case 3:
				if (!FindTag(Window.ToSharedRef(), TEXT("Back")))
				{
					return false;
				}
				Test.TestTrue(TEXT("The same music continues through Controls"), Music.Get() == Audio.GetMusicPlayer());
				Capture(TEXT("03-controls.png"));
				break;
			case 4:
				Press(EKeys::Escape);
				break;
			case 5:
				Test.TestTrue(TEXT("Escape returns from Controls"), Play.IsValid());
				Test.TestTrue(TEXT("Comparison modes opens"), Activate(Window.ToSharedRef(), TEXT("Comparison modes")));
				break;
			case 6:
				if (!FindTag(Window.ToSharedRef(), TEXT("SG-21C · Dynamic Festival")))
				{
					return false;
				}
				Test.TestTrue(TEXT("The two comparison builds are still available"),
					FindTag(Window.ToSharedRef(), TEXT("SG-21B · Festival")).IsValid());
				Capture(TEXT("04-comparison-modes.png"));
				break;
			case 7:
				Test.TestTrue(TEXT("Back returns from comparison modes"), Activate(Window.ToSharedRef(), TEXT("Back")));
				break;
			default:
				if (Route < 2 && Play)
				{
					Activate(Window.ToSharedRef(), TEXT("Comparison modes"));
					return false;
				}
				const TCHAR* Label = Route == 0 ? TEXT("SG-21C · Dynamic Festival") : Route == 1 ? TEXT("SG-21B · Festival") : TEXT("Play");
				bTravelling = Activate(Window.ToSharedRef(), Label);
				return false;
			}
			++Page;
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 40.;
		TWeakObjectPtr<const UAudioComponent> Music;
		int32 Page = 0;
		int32 Route = 0;
		bool bTravelling = false;
	};
}

bool FScapegoatMenuTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<ScapegoatMenuFixture::FExerciseMenu>(*this));
	return true;
}

#endif
