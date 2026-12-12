#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatHUD.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatFullGameTest, "Scapegoat.FullGame",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FPlayFullGame final : public IAutomationLatentCommand
	{
	public:
		explicit FPlayFullGame(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Full game automation timed out in run %d"), Run + 1));
				return true;
			}
			UWorld* World = nullptr;
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game)
				{
					World = Context.World();
					break;
				}
			}
			AScapegoatFullGame* Mode = World ? World->GetAuthGameMode<AScapegoatFullGame>() : nullptr;
			if (bReturningToMenu)
			{
				const AScapegoatMenuMode* Menu = World ? World->GetAuthGameMode<AScapegoatMenuMode>() : nullptr;
				if (Menu && bCheckMusic)
				{
					const UScapegoatAudio& Audio = *Menu->FindComponentByClass<UScapegoatAudio>();
					const UAudioComponent* Player = Audio.GetMusicPlayer();
					const USoundWave* Wave = Player ? Cast<USoundWave>(Player->Sound) : nullptr;
					Test.TestTrue(TEXT("The main menu starts the looping festival track"),
						Audio.GetMusicCue() == EScapegoatCue::MenuMusic && Player && Player->IsPlaying() && Wave && Wave->bLooping);
				}
				return Menu != nullptr;
			}
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing())
			{
				return false;
			}
			if (!bReady)
			{
				Restart(*Mode, *Controller);
				bReady = true;
				return false;
			}
			if (bWaitingForRestart)
			{
				if (PreviousMode.Get() == Mode)
				{
					return false;
				}
				bWaitingForRestart = false;
				Test.TestTrue(TEXT("Restart reopens the full round with fresh health, timing and catapult state"),
					Mode->GetTimeRemaining() > 179.f && Goat->GetScapegoatHealth() == 100.f
					&& Mode->GetFinaleStage() == EScapegoatFinaleStage::Dormant && Mode->GetSelectedLanding() == 0);
				if ((bCapture && !bFestivalAudioSmoke && Run == 1) || (bFestivalAudioSmoke && Run == (bCheckMusic ? 3 : 2)))
				{
					if (bCheckAudioDevice)
					{
						const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
						const UAudioComponent* Player = Audio.GetAmbiencePlayer();
						Test.TestTrue(TEXT("Restart creates one playable festival bed"),
							Player && Player->IsPlaying() && Audio.GetEffectCount(EScapegoatCue::FestivalAmbience) == 1);
						const UAudioComponent* Music = Audio.GetMusicPlayer();
						if (bCheckMusic)
						{
							Test.TestTrue(TEXT("Restart creates a fresh ceremony track"),
								Music && Music->IsPlaying() && Audio.GetMusicCue() == EScapegoatCue::CeremonyMusic
								&& !Audio.GetOutgoingMusicPlayer() && Music != FestivalMusic.Get());
						}
						Mode->LeaveForMainMenu();
						Test.TestTrue(TEXT("Returning to the main menu stops the round mix"), Audio.IsStopped() && (!Player || !Player->IsPlaying()));
						Test.TestTrue(TEXT("Round music stops on menu travel"), !bCheckMusic || !Music || !Music->IsPlaying());
						bReturningToMenu = true;
						return false;
					}
					return true;
				}
				if (Run == 4)
				{
					bCheckingAbortedFlight = true;
				}
				ResetChecks();
			}

			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const EScapegoatFinaleStage Stage = Mode->GetFinaleStage();
			if (bCheckingAbortedFlight)
			{
				if (World->GetTimeSeconds() > 4.0)
				{
					Test.TestTrue(TEXT("Restarting mid-flight leaves no delayed landing or damage"),
						Stage == EScapegoatFinaleStage::Dormant && Goat->GetScapegoatHealth() == 100.f
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0 && King.GetActorEnableCollision()
						&& Audio.GetEffectCount(EScapegoatCue::CatapultLaunch) == 0
						&& Audio.GetEffectCount(EScapegoatCue::HayLanding) == 0 && Audio.GetEffectCount(EScapegoatCue::KingFall) == 0);
					Test.AddInfo(TEXT("Restarted mid-flight and waited four game seconds in the fresh round"));
					return true;
				}
				return false;
			}
			const double Elapsed = 180.0 - Mode->GetTimeRemaining();
			if (bCheckAudioDevice && Run == 0 && !bCheckedPause && Elapsed >= 4.0)
			{
				const UAudioComponent* Player = Audio.GetAmbiencePlayer();
				if (PauseAt < 0.)
				{
					Test.TestTrue(TEXT("Festival ambience is playing on the game audio bus"),
						Player && Player->IsPlaying() && !Player->bIsUISound);
					Test.TestTrue(TEXT("The festival enters game pause"), UGameplayStatics::SetGamePaused(Mode, true));
					PauseAt = Elapsed;
					return false;
				}
				Test.TestTrue(TEXT("Pause holds festival time and keeps the same ambience instance"),
					FMath::Abs(PauseAt - Elapsed) < .04 && Player && Audio.GetEffectCount(EScapegoatCue::FestivalAmbience) == 1);
				if (bCheckMusic)
				{
					Test.TestTrue(TEXT("Pause retains the same game-bus music instance"),
						FestivalMusic.IsValid() && Audio.GetMusicPlayer() == FestivalMusic.Get() && !FestivalMusic->bIsUISound);
				}
				Test.TestTrue(TEXT("Unpausing resumes the festival"), UGameplayStatics::SetGamePaused(Mode, false));
				bCheckedPause = true;
			}
			const bool bFatalRun = Run == 2;
			CheckFestivalDay(*Mode, *Goat, Audio, Elapsed);
			if (Stage == EScapegoatFinaleStage::Dormant && Mode->GetRoundState() == EScapegoatRound::Playing)
			{
				ExerciseDemonstrations(*Mode, *Goat, King, *Controller, Elapsed);
			}
			else
			{
				if (Stage != PreviousStage)
				{
					CheckStageChange(*Mode, *Goat, King, Audio, Elapsed);
				}
				if (Stage == EScapegoatFinaleStage::Approach && bFatalRun && !bDelayedBoarding)
				{
					// Force one stalled approach. Even with movement unavailable the timed recovery must board.
					King.GetCharacterMovement()->DisableMovement();
					bDelayedBoarding = true;
				}
				if (Stage == EScapegoatFinaleStage::Aiming)
				{
					OperateLevers(*Mode, *Goat, *Controller, Audio, Elapsed);
				}
				else if (Stage == EScapegoatFinaleStage::Flight)
				{
					SetWalking(*Controller, false);
					HighestPoint = FMath::Max(HighestPoint, King.GetActorLocation().Z);
					if (Mode->GetFlightProgress() > 0.25f && Mode->GetFlightProgress() < 0.55f)
					{
						const FRotator CollisionRotation = King.GetRootComponent()->GetComponentRotation();
						const double TumbleDegrees = FMath::RadiansToDegrees(
							King.GetPresentationRoot()->GetRelativeRotation().Quaternion().AngularDistance(FQuat::Identity));
						bSawTumble |= TumbleDegrees > 40.0 && FMath::Abs(CollisionRotation.Pitch) < 0.1
							&& FMath::Abs(CollisionRotation.Roll) < 0.1;
					}
					if (bCapture)
					{
						WatchFlight(*Controller, Goat->GetActorLocation(), King.GetActorLocation());
					}
					if (Run == 3 && Elapsed - LaunchAt > 0.9)
					{
						++Run;
						Restart(*Mode, *Controller);
						return false;
					}
					if (!bFlightCaptured && Elapsed - LaunchAt > 0.85)
					{
						bFlightCaptured = true;
						CheckKingAction(King, EScapegoatKingAction::CatapultLaunch, TEXT("The royal flight clip plays during the scripted arc"));
						Capture(TEXT("SG08-Flight.png"));
					}
				}
				else if ((Stage == EScapegoatFinaleStage::Landed || Stage == EScapegoatFinaleStage::Ending)
					&& Mode->GetRoundState() == EScapegoatRound::Playing)
				{
					if (!Mode->HasFinalHeadbutt()
						&& WalkNear(*Controller, Goat->GetActorLocation(), King.GetActorLocation(), 160.f)
						&& Stage == EScapegoatFinaleStage::Ending && Mode->CanHeadbutt())
					{
						Tap(*Controller, EKeys::LeftMouseButton);
					}
					if (Mode->HasFinalHeadbutt() && !bBonkCaptured)
					{
						bBonkCaptured = true;
						Capture(TEXT("SG08-LastHeadbutt.png"));
					}
				}
			}

			if (Mode->GetRoundState() == EScapegoatRound::Victory || Mode->GetRoundState() == EScapegoatRound::Defeat)
			{
				if (!FinishedAt.IsSet())
				{
					FinishedAt = World->GetTimeSeconds();
					CheckResult(*Mode, *Goat, King, Audio, Elapsed);
					Capture(TEXT("SG08-Result.png"));
				}
				else if (World->GetTimeSeconds() - *FinishedAt > 0.4)
				{
					++Run;
					Restart(*Mode, *Controller);
				}
			}
			return false;
		}

	private:
		void CheckFestivalDay(const AScapegoatFullGame& Mode, const AKingdomJamCharacter& Goat,
			const UScapegoatAudio& Audio, double Elapsed)
		{
			const int32 Day = Mode.GetFestivalDay();
			if (Day == LastDay || Day < 1 || Day > 5)
			{
				return;
			}
			const double Starts[] = { 0.0, 20.0, 55.0, 90.0, 135.0 };
			const TCHAR* Titles[] = { TEXT("Opening Ceremony"), TEXT("Royal Duel"), TEXT("Trial by Fire"),
				TEXT("Royal Chaos"), TEXT("The Grand Finale") };
			Test.TestTrue(FString::Printf(TEXT("Festival day %d starts on time with its event title"), Day),
				Day == LastDay + 1 && FMath::Abs(Elapsed - Starts[Day - 1]) < 0.16
				&& Mode.GetFestivalEventTitle().ToString() == Titles[Day - 1] && Mode.GetFestivalTransitionRemaining() > 0.9f);
			const FName DayTag(*FString::Printf(TEXT("Day%02d"), Day));
			int32 ActivePieces = 0;
			for (TActorIterator<AActor> It(Mode.GetWorld()); It; ++It)
			{
				if (It->ActorHasTag(TEXT("ScapegoatFestivalPlaceholder")))
				{
					const bool bActive = Mode.IsFestivalActorActive(*It);
					Test.TestTrue(TEXT("Only the selected day's placeholder participates"),
						bActive == It->ActorHasTag(DayTag) && bActive == It->GetActorEnableCollision() && bActive != It->IsHidden());
					ActivePieces += bActive ? 1 : 0;
				}
			}
			Test.TestEqual(TEXT("One placeholder set is active on each full-game day"), ActivePieces, 1);
			LastDay = Day;
			Test.TestEqual(TEXT("Each day starts exactly one new bell"), Audio.GetEffectCount(EScapegoatCue::FestivalBell), Day);
			Test.TestEqual(TEXT("A festival round starts only one continuous ambience loop"),
				Audio.GetEffectCount(EScapegoatCue::FestivalAmbience), 1);
			if (bCheckAudioDevice)
			{
				const UAudioComponent* Player = Audio.GetAmbiencePlayer();
				Test.TestTrue(TEXT("The ambience survives festival day changes"), Player && Player->IsPlaying());
			}
			if (bCheckMusic)
			{
				const UAudioComponent* Player = Audio.GetMusicPlayer();
				if (Day == 1)
				{
					Test.TestTrue(TEXT("Opening ceremony starts under the king's intro"), Player && Player->IsPlaying()
						&& Audio.GetMusicCue() == EScapegoatCue::CeremonyMusic && Audio.GetMusicDuck() < 1.f);
				}
				else if (Day == 2)
				{
					Test.TestTrue(TEXT("Day two starts Chaos while the ceremony track fades"),
						Player && Player->IsPlaying() && Audio.GetMusicCue() == EScapegoatCue::ChaosMusic
						&& Player != FestivalMusic.Get() && Audio.GetOutgoingMusicPlayer() == FestivalMusic.Get()
						&& FestivalMusic.IsValid() && FestivalMusic->GetPlayState() == EAudioComponentPlayState::FadingOut);
				}
				else
				{
					Test.TestTrue(TEXT("Chaos plays continuously across the later day boundaries"),
						Player && Player->IsPlaying() && Player == FestivalMusic.Get());
				}
				FestivalMusic = Player;
			}
			Test.TestEqual(TEXT("Only the opening schedules a fanfare, after the bell"),
				Audio.GetEffectCount(EScapegoatCue::RoyalFanfare), Day == 1 ? 0 : 1);
			Test.AddInfo(FString::Printf(TEXT("Day %d begins at %.2fs with %.0f HP and bell %d"),
				Day, Elapsed, Goat.GetScapegoatHealth(), Audio.GetEffectCount(EScapegoatCue::FestivalBell)));
		}

		void ExerciseDemonstrations(AScapegoatFullGame& Mode, AKingdomJamCharacter& Goat,
			const AScapegoatKing& King, APlayerController& Controller, double Elapsed)
		{
			if (!VisitedPhases.Contains(Mode.GetPhase()))
			{
				static const double PhaseStarts[] = { 0.0, 20.0, 55.0, 90.0, 105.0 };
				const double Expected = PhaseStarts[static_cast<uint8>(Mode.GetPhase())];
				Test.TestTrue(TEXT("The next encounter starts at its scheduled time"), FMath::Abs(Expected - Elapsed) < 0.16);
				VisitedPhases.Add(Mode.GetPhase());
			}
			if (King.GetDemonstrationState() != EScapegoatKingState::Telegraph)
			{
				bAttackedWarning = false;
				return;
			}
			WarningPhases.Add(Mode.GetPhase());
			// Give the fatal run low health through ordinary guard and fire damage.
			if (bAttackedWarning || !Mode.CanHeadbutt() || (Run == 2 && Goat.GetScapegoatHealth() > 38.f))
			{
				return;
			}
			const FVector KingLocation = King.GetActorLocation();
			FVector Direction = Mode.IsGuardDemonstration() ? FVector(1.f, -1.f, 0.f).GetSafeNormal2D()
				: (KingLocation - Mode.GetHazardLocation()).GetSafeNormal2D();
			if (Direction.IsNearlyZero())
			{
				Direction = FVector::ForwardVector;
			}
			// Line up repeatable encounters. The finale levers and final headbutt are reached with normal movement.
			Goat.SetActorLocation(KingLocation - Direction * 149.f, false, nullptr, ETeleportType::TeleportPhysics);
			Turn(Controller, Direction);
			if (Mode.UsesDynamicInteractions())
			{
				// The dynamic festival requires a closing sprint to displace the king from a warning.
				Goat.GetCharacterMovement()->Velocity = Direction * 760.f;
				Mode.TryHeadbutt();
			}
			else
			{
				Tap(Controller, EKeys::LeftMouseButton);
			}
			bAttackedWarning = true;
		}

		void CheckStageChange(const AScapegoatFullGame& Mode, const AKingdomJamCharacter& Goat,
			const AScapegoatKing& King, const UScapegoatAudio& Audio, double Elapsed)
		{
			PreviousStage = Mode.GetFinaleStage();
			switch (PreviousStage)
			{
			case EScapegoatFinaleStage::Approach:
				Test.TestTrue(TEXT("All main phases are reachable before the 135-second catapult handoff"),
					VisitedPhases.Num() == 5 && WarningPhases.Num() == 4 && FMath::Abs(Elapsed - 135.0) < 0.16);
				Test.TestTrue(TEXT("The catapult line plays during the approach"), Audio.GetActiveVoice() == EScapegoatCue::Catapult);
				break;
			case EScapegoatFinaleStage::Boarding:
				if (Run == 2)
				{
					Test.TestTrue(TEXT("Stalled king boards at the recovery deadline"), bDelayedBoarding && Elapsed >= 142.9 && Elapsed < 143.2);
				}
				break;
			case EScapegoatFinaleStage::Aiming:
				AimStartedAt = Elapsed;
				Test.TestTrue(TEXT("A boarded king starts with an unsafe left aim"), Mode.GetSelectedLanding() == 0);
				Capture(TEXT("SG08-UnsafeAim.png"));
				break;
			case EScapegoatFinaleStage::Flight:
			{
				Test.TestTrue(TEXT("Launch gives at least twelve seconds of lever interaction"), Elapsed - AimStartedAt >= 11.9);
				Test.TestTrue(TEXT("The launch line plays when the king is released"), Audio.GetActiveVoice() == EScapegoatCue::Launch);
				Test.TestEqual(TEXT("The chosen marker stays selected at launch"), Mode.GetSelectedLanding(), Run == 0 ? 1 : Run == 1 ? 2 : 0);
				LaunchAt = Elapsed;
				LaunchHeight = HighestPoint = King.GetActorLocation().Z;
				HealthBeforeLanding = Goat.GetScapegoatHealth();
				BondsBeforeLanding = Audio.GetEffectCount(EScapegoatCue::BondTransfer);
				HeavyImpactsBeforeLanding = Audio.GetEffectCount(EScapegoatCue::KingFall);
				CheersBeforeLanding = Audio.GetEffectCount(EScapegoatCue::CrowdCheer);
				GaspsBeforeLanding = Audio.GetEffectCount(EScapegoatCue::CrowdGasp);
				Test.TestEqual(TEXT("The actual release plays one launch effect"), Audio.GetEffectCount(EScapegoatCue::CatapultLaunch), 1);
				Test.TestEqual(TEXT("Only successful lever changes played cranks"), Audio.GetEffectCount(EScapegoatCue::CatapultCrank),
					Run == 0 ? 3 : Run == 1 ? 2 : 0);
				FVector BurstLocation;
				float BurstProgress = 0.f;
				FLinearColor BurstColor;
				Test.TestTrue(TEXT("The launch starts a short burst at the catapult and a flight trail"),
					Mode.GetCatapultBurst(BurstLocation, BurstProgress, BurstColor) && BurstProgress < 0.15f
					&& Mode.GetFlightTrailFraction() > 0.f);
				break;
			}
			case EScapegoatFinaleStage::Landed:
			{
				bLanded = true;
				CheckKingAction(King, EScapegoatKingAction::CatapultLand, TEXT("The royal landing clip plays on the outcome frame"));
				Test.TestTrue(TEXT("The king visibly tumbles during flight with the collision root remaining upright"), bSawTumble);
				FVector BurstLocation;
				float BurstProgress = 0.f;
				FLinearColor BurstColor;
				Test.TestTrue(TEXT("Landing starts one burst at the actual target with the outcome color"),
					Mode.GetCatapultBurst(BurstLocation, BurstProgress, BurstColor)
					&& FVector::Dist2D(BurstLocation, Mode.GetLandingMarker(Mode.GetSelectedLanding())->GetActorLocation()) < 4.f
					&& (Mode.IsSafeLanding() ? BurstColor.G > BurstColor.R : BurstColor.R > BurstColor.G));
				Test.TestTrue(TEXT("The king follows a visible arc and contacts the selected landing point"),
					HighestPoint - LaunchHeight > 350.f && FVector::Dist2D(King.GetActorLocation(),
						Mode.GetLandingMarker(Mode.GetSelectedLanding())->GetActorLocation()) < 4.f);
				Test.TestTrue(TEXT("King remains alive and physically interactive after landing"), IsValid(&King) && King.GetActorEnableCollision());
				Test.TestEqual(TEXT("Safe hay transfers zero damage and unsafe ground transfers once"),
					Goat.GetScapegoatHealth(), Run == 0 ? HealthBeforeLanding : FMath::Max(0.f, HealthBeforeLanding - 38.f));
				Test.TestEqual(TEXT("Landing submits only the expected bond event"),
					Audio.GetEffectCount(EScapegoatCue::BondTransfer), BondsBeforeLanding + (Run == 0 ? 0 : 1));
				Test.TestEqual(TEXT("Only safe landings play the hay cue"), Audio.GetEffectCount(EScapegoatCue::HayLanding), Run == 0 ? 1 : 0);
				Test.TestEqual(TEXT("Unsafe landings play one heavy impact"),
					Audio.GetEffectCount(EScapegoatCue::KingFall), HeavyImpactsBeforeLanding + (Run == 0 ? 0 : 1));
				Test.TestEqual(TEXT("Safe landings cheer and unsafe landings gasp"),
					Audio.GetEffectCount(Run == 0 ? EScapegoatCue::CrowdCheer : EScapegoatCue::CrowdGasp),
					(Run == 0 ? CheersBeforeLanding : GaspsBeforeLanding) + 1);
				Test.AddInfo(FString::Printf(TEXT("Run %d landed at %.2fs with %.0f HP, change %.0f HP"), Run + 1,
					Elapsed, Goat.GetScapegoatHealth(), Goat.GetScapegoatHealth() - HealthBeforeLanding));
				Capture(TEXT("SG08-Landing.png"));
				break;
			}
			case EScapegoatFinaleStage::Ending:
				bReachedEnding = true;
				Test.TestTrue(TEXT("The last comedy beat begins at 170 seconds"), FMath::Abs(Elapsed - 170.0) < 0.16);
				Test.TestTrue(TEXT("The king's final line plays"), Audio.GetActiveVoice() == EScapegoatCue::FinalBeat);
				Test.TestEqual(TEXT("The ending has one cheer after the landing reaction"),
					Audio.GetEffectCount(EScapegoatCue::CrowdCheer), CheersBeforeLanding + (Run == 0 ? 2 : 1));
				break;
			default:
				break;
			}
		}

		void OperateLevers(const AScapegoatFullGame& Mode, const AKingdomJamCharacter& Goat,
			APlayerController& Controller, const UScapegoatAudio& Audio, double Elapsed)
		{
			if (Run >= 2)
			{
				return;
			}
			static const int32 SafeLevers[] = { 0, 1, 1, 0 };
			static const int32 SafeResults[] = { 0, 1, 2, 1 };
			const int32 Steps = Run == 0 ? 4 : 2;
			if (LeverStep >= Steps)
			{
				if (const AActor* Control = Mode.GetAimControl(0); bCapture && !bAtFlightView && Control)
				{
					const FVector View = Control->GetActorLocation() + FVector(265.f, -107.f, 0.f);
					if (WalkNear(Controller, Goat.GetActorLocation(), View, 48.f))
					{
						bAtFlightView = true;
						WatchFlight(Controller, Goat.GetActorLocation(), Mode.GetKing()->GetActorLocation());
						Capture(TEXT("SG08-Catapult.png"));
					}
				}
				return;
			}
			const int32 Lever = Run == 0 ? SafeLevers[LeverStep] : 1;
			if (LeverHitAt.IsSet())
			{
				if (Elapsed - *LeverHitAt > 0.18)
				{
					const int32 Expected = Run == 0 ? SafeResults[LeverStep] : LeverStep + 1;
					Test.TestEqual(TEXT("Lever hit moves exactly one position and clamps at the edge"), Mode.GetSelectedLanding(), Expected);
					Test.TestEqual(TEXT("The crank plays once per confirmed aim change, with no crank at the clamp"),
						Audio.GetEffectCount(EScapegoatCue::CatapultCrank), Run == 0 ? LeverStep : LeverStep + 1);
					LeverHitAt.Reset();
					++LeverStep;
					if (LeverStep == Steps && Run == 0)
					{
						Capture(TEXT("SG08-SafeAim.png"));
					}
				}
				return;
			}
			const AActor* Control = Mode.GetAimControl(Lever);
			if (!Test.TestNotNull(TEXT("Headbuttable lever"), Control))
			{
				return;
			}
			const bool bFocused = Mode.UsesDynamicInteractions();
			const bool bInReach = WalkNear(Controller, Goat.GetActorLocation(), Control->GetActorLocation(), bFocused ? 125.f : 151.f);
			if (!bInReach || !Mode.CanHeadbutt())
			{
				return;
			}
			// Use the same target preview as a player. Props on an approach can catch
			// the horn before the lever even when the lever is within the old radius.
			const bool bSameLever = LeverStep > 0 && (Run == 1 || SafeLevers[LeverStep - 1] == Lever);
			if (bFocused && !bSameLever && Mode.GetHeadbuttFocus() != Control)
			{
				SetWalking(Controller, true);
				return;
			}
			Tap(Controller, EKeys::LeftMouseButton);
			LeverHitAt = Elapsed;
		}

		void CheckResult(const AScapegoatFullGame& Mode, const AKingdomJamCharacter& Goat, const AScapegoatKing& King,
			const UScapegoatAudio& Audio, double Elapsed)
		{
			if (bCheckMusic)
			{
				const UAudioComponent* Player = FestivalMusic.Get();
				Test.TestTrue(TEXT("The round outcome fades the active soundtrack"),
					Audio.GetMusicCue() == EScapegoatCue::None
					&& (!Player || !Player->IsPlaying() || Player->GetPlayState() == EAudioComponentPlayState::FadingOut));
			}
			Test.TestTrue(TEXT("Outcome follows a resolved landing"), bLanded);
			Test.TestEqual(TEXT("No second landing damage or stale bond event"), Audio.GetEffectCount(EScapegoatCue::BondTransfer),
				BondsBeforeLanding + (Run == 0 ? 0 : 1));
			if (Run == 2)
			{
				Test.TestTrue(TEXT("Unsafe landing at low health ends in defeat immediately"),
					Mode.GetRoundState() == EScapegoatRound::Defeat && Goat.GetScapegoatHealth() == 0.f && !bReachedEnding);
				Test.TestTrue(TEXT("The king survives a lethal bond landing"), IsValid(&King) && King.GetActorEnableCollision());
			}
			else
			{
				Test.TestTrue(TEXT("Surviving either landing can complete the ending and win at 180 seconds"),
					Mode.GetRoundState() == EScapegoatRound::Victory && bReachedEnding && Elapsed == 180.0);
				Test.TestTrue(TEXT("The goat can land the final comedic headbutt"), Mode.HasFinalHeadbutt());
				Test.TestTrue(TEXT("Victory selects the victory dialogue"), Audio.GetActiveVoice() == EScapegoatCue::Victory);
			}
		}

		void ResetChecks()
		{
			LastDay = 0;
			VisitedPhases.Reset();
			WarningPhases.Reset();
			PreviousStage = EScapegoatFinaleStage::Dormant;
			LeverStep = 0;
			LeverHitAt.Reset();
			FinishedAt.Reset();
			bAttackedWarning = false;
			bLanded = false;
			bSawTumble = false;
			bReachedEnding = false;
			bDelayedBoarding = false;
			bFlightCaptured = false;
			bBonkCaptured = false;
			bAtFlightView = false;
		}

		void Restart(AScapegoatFullGame& Mode, APlayerController& Controller)
		{
			SetWalking(Controller, false);
			PreviousMode = &Mode;
			bWaitingForRestart = true;
			Tap(Controller, EKeys::R);
		}

		static void Input(APlayerController& Controller, const FKey& Key, EInputEvent Event)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, Event,
				Event == IE_Released ? 0.f : 1.f, false, FPlatformTime::Cycles64()));
		}

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Input(Controller, Key, IE_Pressed);
			Input(Controller, Key, IE_Released);
		}

		static void Turn(APlayerController& Controller, const FVector& Direction)
		{
			Controller.SetControlRotation(FRotator(-7.f, Direction.Rotation().Yaw, 0.f));
		}

		static void WatchFlight(APlayerController& Controller, const FVector& From, const FVector& To)
		{
			FRotator View = (To - From).Rotation();
			View.Yaw += 17.f;
			View.Pitch = FMath::Clamp(View.Pitch, -8.f, 18.f);
			Controller.SetControlRotation(View);
		}

		void SetWalking(APlayerController& Controller, bool bWalk)
		{
			if (bWalk != bWalking)
			{
				bWalking = bWalk;
				Input(Controller, EKeys::W, bWalk ? IE_Pressed : IE_Released);
			}
		}

		bool WalkNear(APlayerController& Controller, const FVector& Position, const FVector& Target, float Radius)
		{
			const FVector Delta = Target - Position;
			const bool bNear = Delta.SizeSquared2D() <= FMath::Square(Radius);
			Turn(Controller, Delta);
			SetWalking(Controller, !bNear);
			return bNear;
		}

		void Capture(const TCHAR* Filename) const
		{
			if (bCapture)
			{
				const FString Path = bPolishCapture ? FString(Filename).Replace(TEXT("SG08-"), TEXT("SG11-")) : FString(Filename);
				FScreenshotRequest::RequestScreenshot(Path, true, false);
			}
		}

		void CheckKingAction(const AScapegoatKing& King, EScapegoatKingAction Action, const TCHAR* Message)
		{
			if (const UScapegoatKingAnimation* Anim = Cast<UScapegoatKingAnimation>(King.GetMesh()->GetAnimInstance()))
			{
				Test.TestTrue(Message, Anim->IsPlayingSlotAnimation(Anim->Actions.FindRef(Action), Anim->ActionSlot));
			}
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 230.0;
		const bool bPolishCapture = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCapturePolish"));
		const bool bCapture = bPolishCapture || FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCaptureFull"));
		const bool bFestivalAudioSmoke = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatFestivalAudioSmoke"));
		const bool bCheckAudioDevice = FParse::Param(FCommandLine::Get(), TEXT("SG25BAudio"));
		const bool bCheckMusic = bCheckAudioDevice && FParse::Param(FCommandLine::Get(), TEXT("SG25CMusic"));
		TWeakObjectPtr<const UAudioComponent> FestivalMusic;
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		TSet<ECourtyardPhase> VisitedPhases;
		TSet<ECourtyardPhase> WarningPhases;
		TOptional<double> FinishedAt;
		TOptional<double> LeverHitAt;
		EScapegoatFinaleStage PreviousStage = EScapegoatFinaleStage::Dormant;
		int32 Run = 0;
		int32 LastDay = 0;
		int32 LeverStep = 0;
		int32 BondsBeforeLanding = 0;
		int32 HeavyImpactsBeforeLanding = 0;
		int32 CheersBeforeLanding = 0;
		int32 GaspsBeforeLanding = 0;
		float HealthBeforeLanding = 0.f;
		double AimStartedAt = 0.0;
		double LaunchAt = 0.0;
		double LaunchHeight = 0.0;
		double HighestPoint = 0.0;
		double PauseAt = -1.0;
		bool bReady = false;
		bool bWaitingForRestart = false;
		bool bCheckingAbortedFlight = false;
		bool bWalking = false;
		bool bAttackedWarning = false;
		bool bLanded = false;
		bool bSawTumble = false;
		bool bReachedEnding = false;
		bool bDelayedBoarding = false;
		bool bFlightCaptured = false;
		bool bBonkCaptured = false;
		bool bAtFlightView = false;
		bool bCheckedPause = false;
		bool bReturningToMenu = false;
	};
}

bool FScapegoatFullGameTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlayFullGame>(*this));
	return true;
}

#endif
