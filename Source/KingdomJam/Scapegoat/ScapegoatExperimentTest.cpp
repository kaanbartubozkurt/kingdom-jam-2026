#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatKing.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatExperimentTest, "Scapegoat.Experiment",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseExperiments final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseExperiments(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("SG-15 timed out in step %d"), static_cast<int32>(Step)));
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
		enum class EStep { Restart, Practice, PropChain, Windup, Distraction, Cooldown, NextStrike, Reset };

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		}

		static AStaticMeshActor* FindProp(UWorld& World, FName Tag)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->ActorHasTag(Tag) && Actor->GetStaticMeshComponent()->IsSimulatingPhysics())
				{
					return *Actor;
				}
			}
			return nullptr;
		}

		static void PlaceProp(AStaticMeshActor& Prop, const FVector& Position)
		{
			UStaticMeshComponent& Body = *Prop.GetStaticMeshComponent();
			Prop.SetActorLocationAndRotation(Position, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			Body.SetPhysicsLinearVelocity(FVector::ZeroVector);
			Body.SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard())
			{
				return false;
			}
			const AScapegoatKing& King = *Mode->GetKing();
			const ACharacter& Guard = *Mode->GetGuard();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Now = World.GetTimeSeconds();
			const double Elapsed = 180.0 - Mode->GetTimeRemaining();
			const auto Quips = [&Audio]()
			{
				return Audio.GetVoiceCount(EScapegoatCue::Insult) + Audio.GetVoiceCount(EScapegoatCue::Headbutted);
			};

			switch (Step)
			{
			case EStep::Restart:
				bBleat = !UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15NoBleat"));
				bChains = !UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15ClassicProps"));
				bFrustration = !UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15NoFrustration"));
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::Practice;
				break;
			case EStep::Practice:
				if (PreviousMode.Get() != Mode && Elapsed >= 2.0)
				{
					AStaticMeshActor* Lead = FindProp(World, TEXT("ScapegoatDominoLead"));
					AStaticMeshActor* Middle = FindProp(World, TEXT("ScapegoatDominoMiddle"));
					if (!Test.TestNotNull(TEXT("Existing lead crate"), Lead) || !Test.TestNotNull(TEXT("Existing relay crate"), Middle))
					{
						return true;
					}
					KingStart = King.GetActorLocation();
					const FVector Track(KingStart.X, KingStart.Y, 32.5);
					const FVector LeadStart = Track - FVector(0.0, 211.0, 0.0);
					PlaceProp(*Lead, LeadStart);
					PlaceProp(*Middle, Track - FVector(0.0, 81.0, 0.0));
					Goat->SetActorLocation(FVector(LeadStart.X, LeadStart.Y - 122.0, Goat->GetActorLocation().Z));
					Goat->GetCharacterMovement()->StopMovementImmediately();
					Controller->SetControlRotation(FRotator(0.f, 90.f, 0.f));
					Tap(*Controller, EKeys::LeftMouseButton);
					StepAt = Now;
					Step = EStep::PropChain;
				}
				break;
			case EStep::PropChain:
				bSawChain |= Mode->GetFeedback().Contains(TEXT("CHAIN REACTION"));
				if (Now - StepAt > 0.95)
				{
					const double Moved = FVector::Dist2D(KingStart, King.GetActorLocation());
					Test.TestEqual(TEXT("Chain callout follows its independent switch"), bSawChain, bChains);
					if (bChains)
					{
						Test.TestTrue(TEXT("A headbutted crate relays a real shove to the king"), Moved > 25.0);
						Test.TestEqual(TEXT("One player impact and one chain endpoint produce two crash cues"), Audio.GetEffectCount(EScapegoatCue::PropCrash), 2);
					}
					Test.TestEqual(TEXT("The prop chain transfers no damage"), Goat->GetScapegoatHealth(), 100.f);
					Test.TestEqual(TEXT("The prop chain dispatches no bond cue"), Audio.GetEffectCount(EScapegoatCue::BondTransfer), 0);
					Test.AddInfo(FString::Printf(TEXT("Headbutt relay moved the king %.0f cm"), Moved));
					Step = EStep::Windup;
				}
				break;
			case EStep::Windup:
				if (Mode->IsGuardWindingUp(Guard))
				{
					// Set up the range independently of the player's point of approach.
					Goat->SetActorLocation(Guard.GetActorLocation() + FVector(0.f, -295.f, 2.f));
					HealthBeforeBleat = Goat->GetScapegoatHealth();
					Tap(*Controller, EKeys::Q);
					StepAt = Now;
					Step = EStep::Distraction;
				}
				break;
			case EStep::Distraction:
				if (Now - StepAt > 0.13)
				{
					Test.TestEqual(TEXT("Q plays the existing bleat"), Audio.GetEffectCount(EScapegoatCue::GoatBleat), 1);
					Test.TestEqual(TEXT("A nearby guard distraction follows its switch"), Mode->IsGuardDistracted(Guard), bBleat);
					Test.TestEqual(TEXT("The solo attack stops only for a tactical bleat"), !Mode->IsGuardWindingUp(Guard), bBleat);
					if (bBleat)
					{
						Test.TestEqual(TEXT("The contextual frustration follows its own switch"), Mode->IsKingFrustrated(), bFrustration);
					}
					Step = EStep::Cooldown;
				}
				break;
			case EStep::Cooldown:
				if (Now - StepAt > 1.65)
				{
					Test.TestFalse(TEXT("The guard finishes reacting before the next audible bleat"), Mode->IsGuardDistracted(Guard));
					if (bBleat)
					{
						Test.TestEqual(TEXT("The interrupted strike deals zero damage"), Goat->GetScapegoatHealth(), HealthBeforeBleat);
					}
					Tap(*Controller, EKeys::Q);
					Step = EStep::NextStrike;
				}
				break;
			case EStep::NextStrike:
				if (Now - StepAt > 2.35)
				{
					Test.TestFalse(TEXT("A second audible bleat cannot refresh the tactical effect"), Mode->IsGuardDistracted(Guard));
					Test.TestEqual(TEXT("Both Q presses dispatch audio"), Audio.GetEffectCount(EScapegoatCue::GoatBleat) + Audio.GetEffectCount(EScapegoatCue::GoatAngry), 2);
					if (!bBleat || Mode->IsGuardWindingUp(Guard))
					{
						if (bBleat)
						{
							Test.TestEqual(TEXT("One contextual quip uses the existing dialogue channel"), Quips(), bFrustration ? 1 : 0);
						}
						PreviousMode = Mode;
						Tap(*Controller, EKeys::R);
						Step = EStep::Reset;
					}
				}
				break;
			case EStep::Reset:
				if (PreviousMode.Get() != Mode)
				{
					Test.TestTrue(TEXT("Restart clears all experiment feedback and health"), Mode->GetFestivalDay() == 1
						&& !Mode->IsGuardDistracted(Guard) && !Mode->IsKingFrustrated() && Goat->GetScapegoatHealth() == 100.f);
					Test.TestTrue(TEXT("Restart retains independent opt-outs"), bBleat != UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15NoBleat"))
						&& bChains != UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15ClassicProps"))
						&& bFrustration != UGameplayStatics::HasOption(Mode->OptionsString, TEXT("SG15NoFrustration")));
					return true;
				}
				break;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 55.0;
		EStep Step = EStep::Restart;
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		FVector KingStart = FVector::ZeroVector;
		double StepAt = 0.0;
		float HealthBeforeBleat = 0.f;
		bool bSawChain = false;
		bool bChains = false;
		bool bBleat = false;
		bool bFrustration = false;
	};
}

bool FScapegoatExperimentTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FExerciseExperiments>(*this));
	return true;
}

#endif
