#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "HAL/FileManager.h"
#include "Input/Events.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/Children.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatHUD.h"
#include "ScapegoatKing.h"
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

	void PressInGame(APlayerController& Controller, const FKey& Key)
	{
		Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
		Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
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
				Test.AddError(FString::Printf(TEXT("Menu fixture timed out at page %d route %d release step %d"), Page, Route, static_cast<int32>(ReleaseStep)));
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
				const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG27C/Evidence"));
				IFileManager::Get().MakeDirectory(*Directory, true);
				FScreenshotRequest::RequestScreenshot(Directory / Filename, true, false);
			}
		}

		enum class EReleaseStep
		{
			CauseDefeat,
			LeaveResult,
			PauseToResume,
			ResumeFromPause,
			PauseToRestart,
			RestartFromPause,
			RestartFromKey,
			PauseToLeave,
			LeavePause,
			Finish
		};

		bool ExerciseRelease(UWorld& World, AScapegoatFullGame& Festival)
		{
			APlayerController* Controller = World.GetFirstPlayerController();
			if (!Controller || !Controller->GetPawn() || !Festival.GetKing() || AwaitingTravelFrom.Get() == &World)
			{
				return false;
			}
			if (LastCheckedWorld.Get() != &World)
			{
				LastCheckedWorld = &World;
				bTravelling = false;
				Test.TestEqual(TEXT("Play and the restart routes use the authored courtyard"),
					World.GetOutermost()->GetName(), FString(TEXT("/Game/Scapegoat/Maps/L_Courtyard")));
				Test.TestTrue(TEXT("Intentional props, Comedy, and SG33 are active"),
					Festival.UsesComedyPhysics() && Festival.UsesFestivalDepth() && Festival.GetWaterBarrel());
				Test.TestTrue(TEXT("Air Slam and Royal Fart are active"), Festival.UsesAirSlam() && Festival.UsesRoyalFart());
				Test.TestFalse(TEXT("Organic stays disabled"), Festival.UsesOrganicFestival());
				int32 ActFourProps = 0;
				for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
				{
					if (Actor->ActorHasTag(TEXT("SG44BChaosProp")))
					{
						++ActFourProps;
						Test.TestFalse(TEXT("Act IV bodies remain dormant in Act I"), Festival.IsFestivalActorActive(*Actor));
					}
				}
				Test.TestEqual(TEXT("Play and restarts include the five Act IV bodies"), ActFourProps, 5);
				Test.TestEqual(TEXT("Goatcatcher follows its independent Play setting"), Festival.UsesGoatcatcher(),
					FParse::Param(FCommandLine::Get(), TEXT("SG44AExpectGoatcatcher")));
				const float ExpectedRound = FParse::Param(FCommandLine::Get(), TEXT("SG49BExpectBaseline")) ? 180.f : 172.f;
				Test.TestTrue(TEXT("Play and restarts retain the selected pacing clock"),
					FMath::IsNearlyEqual(Festival.GetTimeRemaining(), ExpectedRound, 1.f));
				Test.TestTrue(TEXT("Release Play uses the production guard"), Festival.GetGuard()->IsA<AScapegoatGuard>());
				Test.TestEqual(TEXT("Play shows the story opening and restart skips it"),
					Festival.GetRoundState() == EScapegoatRound::Opening, bExpectOpening);
			}
			UGameViewportClient* Viewport = World.GetGameViewport();
			const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
			switch (ReleaseStep)
			{
			case EReleaseStep::CauseDefeat:
				if (Festival.GetRoundState() == EScapegoatRound::Opening)
				{
					PressInGame(*Controller, EKeys::Escape);
				}
				else if (Festival.GetRoundState() == EScapegoatRound::Playing)
				{
					UGameplayStatics::ApplyDamage(const_cast<AScapegoatKing*>(Festival.GetKing()), 1000.f, nullptr, nullptr, nullptr);
					Test.TestEqual(TEXT("Lethal bond damage produces the result screen"), Festival.GetRoundState(), EScapegoatRound::Defeat);
					ReleaseStep = EReleaseStep::LeaveResult;
				}
				break;
			case EReleaseStep::PauseToResume:
			case EReleaseStep::PauseToRestart:
			case EReleaseStep::PauseToLeave:
				if (UGameplayStatics::IsGamePaused(&World))
				{
					if (ReleaseStep == EReleaseStep::PauseToResume)
					{
						ReleaseStep = EReleaseStep::ResumeFromPause;
					}
					else
					{
						ReleaseStep = ReleaseStep == EReleaseStep::PauseToRestart
							? EReleaseStep::RestartFromPause : EReleaseStep::LeavePause;
					}
				}
				else
				{
					PressInGame(*Controller, EKeys::Escape);
				}
				break;
			case EReleaseStep::ResumeFromPause:
				if (Window && Activate(Window.ToSharedRef(), TEXT("Resume")))
				{
					Test.TestFalse(TEXT("Resume clears pause"), UGameplayStatics::IsGamePaused(&World));
					ReleaseStep = EReleaseStep::PauseToRestart;
				}
				break;
			case EReleaseStep::RestartFromPause:
				if (Window && Activate(Window.ToSharedRef(), TEXT("Restart")))
				{
					AwaitingTravelFrom = &World;
					ReleaseStep = EReleaseStep::RestartFromKey;
					bExpectOpening = false;
				}
				break;
			case EReleaseStep::RestartFromKey:
				Test.TestTrue(TEXT("Pause restart unpauses with full health"),
					!UGameplayStatics::IsGamePaused(&World) && FMath::IsNearlyEqual(Festival.GetHealthFraction(), 1.f));
				PressInGame(*Controller, EKeys::R);
				AwaitingTravelFrom = &World;
				ReleaseStep = EReleaseStep::PauseToLeave;
				break;
			case EReleaseStep::LeaveResult:
			case EReleaseStep::LeavePause:
				if (Window && Activate(Window.ToSharedRef(), TEXT("Main Menu")))
				{
					AwaitingTravelFrom = &World;
					ReleaseStep = ReleaseStep == EReleaseStep::LeaveResult ? EReleaseStep::PauseToResume : EReleaseStep::Finish;
					bExpectOpening = true;
				}
				break;
			case EReleaseStep::Finish:
				return true;
			}
			return false;
		}

		bool Exercise(UWorld& World)
		{
			if (AScapegoatFullGame* Festival = World.GetAuthGameMode<AScapegoatFullGame>())
			{
				if (!Festival->GetGuard())
				{
					return false;
				}
				if (Route >= 2)
				{
					return ExerciseRelease(World, *Festival);
				}
				if (!bTravelling)
				{
					return false;
				}
				Test.TestEqual(TEXT("The developer comparison preserves its dynamic interaction option"),
					Festival->UsesDynamicInteractions(), Route == 0);
				Test.TestFalse(TEXT("Developer comparison keeps the comparison guard"), Festival->GetGuard()->IsA<AScapegoatGuard>());
				Test.TestEqual(TEXT("Developer comparison remains on the greybox"),
					FName(*World.GetOutermost()->GetName()), AScapegoatMenuMode::GetMenuMap());
				++Route;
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
				Test.TestTrue(TEXT("The normal menu has Quit and no comparison entry"),
					!FindTag(Window.ToSharedRef(), TEXT("Comparison modes")) && FindTag(Window.ToSharedRef(), TEXT("Quit")));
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
				break;
			default:
				if (Route < 2)
				{
					UGameplayStatics::OpenLevel(Menu, AScapegoatMenuMode::GetMenuMap(), true,
						Route == 0 ? TEXT("game=ScapegoatFull?SG21C") : TEXT("game=ScapegoatFull?SG21B"));
					bTravelling = true;
				}
				else
				{
					bTravelling = Activate(Window.ToSharedRef(), TEXT("Play"));
				}
				return false;
			}
			++Page;
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 90.;
		TWeakObjectPtr<UWorld> LastCheckedWorld;
		TWeakObjectPtr<UWorld> AwaitingTravelFrom;
		EReleaseStep ReleaseStep = EReleaseStep::CauseDefeat;
		bool bExpectOpening = true;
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
