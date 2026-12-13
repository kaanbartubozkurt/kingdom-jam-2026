#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/AudioComponent.h"
#include "Containers/StaticArray.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "Sound/SoundWave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatSignatureAudioTest, "Scapegoat.SignatureAudio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ScapegoatSignatureAudioTest
{
	class FExercise final : public IAutomationLatentCommand
	{
	public:
		explicit FExercise(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() >= Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Signature audio timed out at step %d"), static_cast<int32>(Step)));
				return true;
			}
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (UWorld* World = Context.World(); World && Context.WorldType == EWorldType::Game)
				{
					if (AScapegoatFullGame* Mode = World->GetAuthGameMode<AScapegoatFullGame>())
					{
						return Exercise(*World, *Mode);
					}
				}
			}
			return false;
		}

	private:
		enum class EStep { Open, Opening, Play, Manual, Contextual, SecondPuff, Finish, Restart };

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		}

		const USoundWave* CheckWave(const UAudioComponent* Player, const TCHAR* Name, float Duration)
		{
			const USoundWave* Wave = Player ? Cast<USoundWave>(Player->Sound) : nullptr;
			if (Test.TestNotNull(FString::Printf(TEXT("%s reaches an audio-enabled playback component"), Name), Wave))
			{
				Test.TestEqual(TEXT("Playback uses the expected approved recording"), Wave->GetFName(), FName(Name));
				Test.TestTrue(TEXT("Recording has the expected duration"), FMath::IsNearlyEqual(Wave->GetDuration(), Duration, .001f));
			}
			return Wave;
		}

		void TrackPuff(UScapegoatAudio& Audio, int32 Index)
		{
			UAudioComponent* Player = Audio.GetRecordedPuffPlayer();
			CheckWave(Player, Index == 0 ? TEXT("SFX_RoyalFart_01") : TEXT("SFX_RoyalFart_02"), 1.08f);
			if (Player)
			{
				const double StartedAt = FPlatformTime::Seconds();
				Player->OnAudioFinishedNative.AddLambda([Elapsed = PuffElapsed, StartedAt, Index](UAudioComponent*)
				{
					(*Elapsed)[Index] = FPlatformTime::Seconds() - StartedAt;
				});
			}
		}

		void ExerciseGuardBank(UScapegoatAudio& Audio, const FVector& Position, double Now)
		{
			if (GuardTake >= 3 || Now < NextGuardCheck)
			{
				return;
			}
			if (!Audio.PlayPhysicalEffect(EScapegoatCue::GuardSurprise, Position, .48f))
			{
				return;
			}

			const TCHAR* Names[] = { TEXT("SFX_Guard_Surprise"), TEXT("SFX_Guard_Impact_01"), TEXT("SFX_Guard_Impact_02") };
			CheckWave(Audio.GetPhysicalVoicePlayer(), Names[GuardTake], GuardTake == 0 ? 1.f : .8f);
			++GuardTake;
			Test.TestFalse(TEXT("Guard voice rejects a rapid repeat"),
				Audio.PlayPhysicalEffect(EScapegoatCue::GuardSurprise, Position, .48f));
			NextGuardCheck = Now + 1.50;
			if (GuardTake == 3)
			{
				Audio.RequestVoice(EScapegoatCue::Damage, .16f);
			}
		}

		bool Exercise(UWorld& World, AScapegoatFullGame& Mode)
		{
			UScapegoatAudio& Audio = *Mode.FindComponentByClass<UScapegoatAudio>();
			APlayerController* Controller = World.GetFirstPlayerController();
			if (!Controller)
			{
				return false;
			}
			const double Now = World.GetTimeSeconds();
			switch (Step)
			{
			case EStep::Open:
				PreviousMode = &Mode;
				AScapegoatFullGame::OpenReleaseCourtyard(Controller, Mode.UsesGoatcatcher());
				Step = EStep::Opening;
				break;
			case EStep::Opening:
				if (PreviousMode.Get() == &Mode)
				{
					break;
				}
				if (Mode.GetRoundState() == EScapegoatRound::Opening && Audio.GetActiveVoice() == EScapegoatCue::Intro)
				{
					const UAudioComponent* King = Audio.GetVoicePlayer();
					bKingPlayed |= King && King->IsPlaying() && King->Sound && King->Sound->GetFName() == TEXT("VO_King_Intro");
				}
				if (Mode.HasOpeningBondTransferred())
				{
					Test.TestTrue(TEXT("The opening plays the King V2 intro"), bKingPlayed);
					Test.TestTrue(TEXT("Bond and goat reaction trigger together at 3.10 s"),
						FMath::IsNearlyEqual(Mode.GetOpeningElapsed(), 3.10, .05)
						&& Audio.GetEffectCount(EScapegoatCue::KingImpact) == 1
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 1
						&& Audio.GetEffectCount(EScapegoatCue::GoatPain) == 1);
					Test.TestTrue(TEXT("King V2 has finished at the goat reaction"), Audio.GetActiveVoice() != EScapegoatCue::Intro);
					OpeningWave = CheckWave(Audio.GetGoatVoicePlayer(), TEXT("SFX_GoatSignature"), 1.20f);
					Step = EStep::Play;
				}
				break;
			case EStep::Play:
				if (Mode.GetRoundState() == EScapegoatRound::Playing)
				{
					Test.TestTrue(TEXT("Opening reaches the round at 11 seconds"), FMath::IsNearlyEqual(Mode.GetOpeningElapsed(), 11.0, .08));
					Test.TestEqual(TEXT("Opening submits one goat reaction"), Audio.GetEffectCount(EScapegoatCue::GoatPain), 1);
					Tap(*Controller, EKeys::Q);
					Tap(*Controller, EKeys::F);
					QueuedAt = Now;
					Step = EStep::Manual;
				}
				break;
			case EStep::Manual:
				if (Audio.GetEffectCount(EScapegoatCue::RoyalPuff) > 0 && Audio.GetEffectCount(EScapegoatCue::GoatBleat) > 0)
				{
					Test.TestTrue(TEXT("Manual Q uses the opening goat's recording"),
						CheckWave(Audio.GetGoatVoicePlayer(), TEXT("SFX_GoatSignature"), 1.20f) == OpeningWave.Get());
					TrackPuff(Audio, 0);
					Test.TestTrue(TEXT("Accepted F starts the existing ten-second cooldown"),
						FMath::IsNearlyEqual(Now + Mode.GetRoyalFartCooldownRemaining() - QueuedAt, 10.0, .08));
					Tap(*Controller, EKeys::Q);
					Tap(*Controller, EKeys::F);
					Step = EStep::Contextual;
				}
				break;
			case EStep::Contextual:
				if (Now - QueuedAt >= 1.58)
				{
					Test.TestEqual(TEXT("Immediate second Q is gated"), Audio.GetEffectCount(EScapegoatCue::GoatBleat), 1);
					Test.TestEqual(TEXT("Immediate second F is gated"), Audio.GetEffectCount(EScapegoatCue::RoyalPuff), 1);
					Test.TestTrue(TEXT("Contextual bleat opens after the 1.5 s gate"), Audio.TryBleat(.75f, true));
					Test.TestEqual(TEXT("Contextual angry cue is submitted"), Audio.GetEffectCount(EScapegoatCue::GoatAngry), 1);
					Test.TestTrue(TEXT("Contextual angry cue uses the same goat identity"),
						CheckWave(Audio.GetGoatVoicePlayer(), TEXT("SFX_GoatSignature"), 1.20f) == OpeningWave.Get());
					Step = EStep::SecondPuff;
				}
				break;
			case EStep::SecondPuff:
				ExerciseGuardBank(Audio, Controller->GetFocalLocation(), Now);
				if (!bMusicDucked && GuardTake == 3 && Audio.GetActiveVoice() == EScapegoatCue::Damage
					&& Audio.GetMusicCue() == EScapegoatCue::CeremonyMusic && Audio.GetMusicDuck() < .99f)
				{
					bMusicDucked = true;
					USceneComponent& Source = *Controller->GetPawn()->GetRootComponent();
					Audio.PlayCatchAnticipation(Source);
					UAudioComponent* Tell = Audio.GetCatchAnticipationPlayer();
					CheckWave(Tell, TEXT("SFX_Catcher_Windup_01"), .55f);
					Audio.PlayCatchAnticipation(Source);
					Test.TestTrue(TEXT("A second tell cannot overlap the first"), Audio.GetCatchAnticipationPlayer() == Tell);
					Audio.RequestVoice(EScapegoatCue::Guards);
					Test.TestEqual(TEXT("Royal warning takes priority over the damage line"), Audio.GetActiveVoice(), EScapegoatCue::Guards);
					Test.TestNull(TEXT("Royal warning clears the active catcher tell"), Audio.GetCatchAnticipationPlayer());
					Audio.PlayCatchAnticipation(Source);
					Test.TestNull(TEXT("Royal warning keeps the catcher tell from restarting"), Audio.GetCatchAnticipationPlayer());
				}
				if (bMusicDucked && !bSecondTellPlayed && Audio.GetActiveVoice() == EScapegoatCue::None)
				{
					Audio.PlayCatchAnticipation(*Controller->GetPawn()->GetRootComponent());
					if (UAudioComponent* Tell = Audio.GetCatchAnticipationPlayer())
					{
						bSecondTellPlayed = CheckWave(Tell, TEXT("SFX_Catcher_Windup_02"), .62f) != nullptr;
						Audio.StopCatchAnticipation();
					}
				}
				if (Mode.GetRoyalFartCooldownRemaining() <= 0.0)
				{
					Tap(*Controller, EKeys::F);
					Step = EStep::Finish;
				}
				break;
			case EStep::Finish:
				if (Audio.GetEffectCount(EScapegoatCue::RoyalPuff) == 2 && !bTrackedSecondPuff)
				{
					TrackPuff(Audio, 1);
					bTrackedSecondPuff = true;
				}
				if ((*PuffElapsed)[1] > 0)
				{
					Test.TestEqual(TEXT("All three guard surprise takes play in sequence"), GuardTake, 3);
					Test.TestTrue(TEXT("King dialogue ducks ceremony music"), bMusicDucked);
					Test.TestTrue(TEXT("Both catcher takes are available in the active mixer"), bSecondTellPlayed);
					for (const double Elapsed : *PuffElapsed)
					{
						Test.AddInfo(FString::Printf(TEXT("Recorded F reached audio completion after %.3f wall seconds"), Elapsed));
						Test.TestTrue(TEXT("Recorded F reaches natural completion past the legacy cutoff"), Elapsed >= .99 && Elapsed < 1.55);
					}
					Mode.RestartRound();
					Test.TestTrue(TEXT("Restart stops the outgoing round's audio"), Audio.IsStopped());
					PreviousMode = &Mode;
					Step = EStep::Restart;
				}
				break;
			case EStep::Restart:
				if (PreviousMode.Get() != &Mode)
				{
					Test.TestEqual(TEXT("Fresh round has no retained F playback"), Audio.GetEffectCount(EScapegoatCue::RoyalPuff), 0);
					Test.TestNull(TEXT("Fresh round has no retained catcher playback"), Audio.GetCatchAnticipationPlayer());
					return true;
				}
				break;
			}
			return false;
		}

		FAutomationTestBase& Test;
		TWeakObjectPtr<const USoundWave> OpeningWave;
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		EStep Step = EStep::Open;
		double Deadline = FPlatformTime::Seconds() + 85.0;
		double QueuedAt = 0.0;
		double NextGuardCheck = 0.0;
		TSharedRef<TStaticArray<double, 2>> PuffElapsed = MakeShared<TStaticArray<double, 2>>(InPlace, 0.0);
		int32 GuardTake = 0;
		bool bKingPlayed = false;
		bool bMusicDucked = false;
		bool bSecondTellPlayed = false;
		bool bTrackedSecondPuff = false;
	};
}

bool FScapegoatSignatureAudioTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<ScapegoatSignatureAudioTest::FExercise>(*this));
	return true;
}

#endif
