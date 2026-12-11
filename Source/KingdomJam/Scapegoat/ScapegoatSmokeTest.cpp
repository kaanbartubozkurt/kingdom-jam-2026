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
#include "ScapegoatGameMode.h"
#include "ScapegoatKing.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatSmokeTest, "Scapegoat.PlayableRound",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FScapegoatPlayRound final : public IAutomationLatentCommand
	{
	public:
		explicit FScapegoatPlayRound(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Prototype smoke test timed out at step %d"), static_cast<int32>(Step)));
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
			AScapegoatGameMode* Mode = World ? World->GetAuthGameMode<AScapegoatGameMode>() : nullptr;
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			const AScapegoatKing* King = Mode ? Mode->GetKing() : nullptr;
			if (!Mode || !Goat || !King)
			{
				return false;
			}

			const double Now = World->GetTimeSeconds();
			const EScapegoatKingState KingState = King->GetDemonstrationState();
			switch (Step)
			{
			case EStep::ResetForTest:
				// Engine startup can consume part of the opening round before automation starts.
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Advance(EStep::Start, Now);
				break;
			case EStep::Start:
				if (PreviousMode.Get() != Mode)
				{
					PreviousMode = Mode;
					PlayerStart = Goat->GetActorLocation();
					Input(*Controller, EKeys::W, IE_Pressed);
					Advance(EStep::Move, Now);
				}
				break;
			case EStep::Move:
				if (Now - StepStarted > 0.18)
				{
					Input(*Controller, EKeys::W, IE_Released);
					Test.TestTrue(TEXT("A02: W moves the template pawn"), Goat->GetActorLocation().Y > PlayerStart.Y + 12.f);
					JumpStartZ = Goat->GetActorLocation().Z;
					Input(*Controller, EKeys::SpaceBar, IE_Pressed);
					Advance(EStep::Jump, Now);
				}
				break;
			case EStep::Jump:
				if (Now - StepStarted > 0.2)
				{
					Input(*Controller, EKeys::SpaceBar, IE_Released);
					Test.TestTrue(TEXT("A02: Space jumps"), Goat->GetActorLocation().Z > JumpStartZ + 20.f);
					Advance(EStep::Land, Now);
				}
				break;
			case EStep::Land:
				if (Goat->GetCharacterMovement()->IsMovingOnGround() || Now - StepStarted > 1.5)
				{
					AStaticMeshActor* Crate = FindPracticeCrate(*World);
					if (!Test.TestNotNull(TEXT("Runtime practice prop"), Crate))
					{
						return true;
					}
					Prop = Crate;
					PropStart = Crate->GetActorLocation();
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::Prop, Now);
				}
				break;
			case EStep::Prop:
				if (Now - StepStarted > 0.25)
				{
					const double Moved = Prop.IsValid() ? FVector::Dist2D(PropStart, Prop->GetActorLocation()) : 0.0;
					Test.TestTrue(TEXT("A03: LMB moves the simulated prop"), Moved > 30.0);
					Test.AddInfo(FString::Printf(TEXT("Practice prop moved %.0f cm"), Moved));
					Advance(EStep::FindGuard, Now);
				}
				break;
			case EStep::FindGuard:
				if (Mode->CanHeadbutt())
				{
					for (TActorIterator<ACharacter> Actor(World); Actor; ++Actor)
					{
						if (Actor->ActorHasTag(TEXT("ScapegoatGuard")))
						{
							Guard = *Actor;
							GuardStart = Actor->GetActorLocation();
							HeadbuttCharacter(*Controller, *Goat, **Actor);
							break;
						}
					}
					Test.TestTrue(TEXT("Runtime guard spawned"), Guard.IsValid());
					Advance(EStep::GuardKnockback, Now);
				}
				break;
			case EStep::GuardKnockback:
				if (Now - StepStarted > 0.25)
				{
					const double Moved = Guard.IsValid() ? FVector::Dist2D(GuardStart, Guard->GetActorLocation()) : 0.0;
					Test.TestTrue(TEXT("LMB knocks back the guard"), Moved > 30.0);
					Test.AddInfo(FString::Printf(TEXT("Guard knocked back %.0f cm"), Moved));
					Advance(EStep::Warning, Now);
				}
				break;
			case EStep::Warning:
				if (KingState == EScapegoatKingState::Telegraph && Mode->CanHeadbutt())
				{
					HealthBeforeAttack = Goat->GetScapegoatHealth();
					KingStart = King->GetActorLocation();
					HeadbuttCharacter(*Controller, *Goat, *King);
					Advance(EStep::Knockback, Now);
				}
				break;
			case EStep::Knockback:
				if (Now - StepStarted > 0.25)
				{
					const double Moved = FVector::Dist2D(KingStart, King->GetActorLocation());
					Test.TestTrue(TEXT("A04: Headbutt interrupts the warning"), KingState == EScapegoatKingState::Interrupted);
					Test.TestTrue(TEXT("A04: Headbutt displaces the king"), Moved > 30.0);
					Test.TestEqual(TEXT("A06: Headbutt never transfers damage"), Goat->GetScapegoatHealth(), HealthBeforeAttack);
					Test.AddInfo(FString::Printf(TEXT("King knocked back %.0f cm"), Moved));
					Advance(EStep::Recovery, Now);
				}
				break;
			case EStep::Recovery:
				if (KingState == EScapegoatKingState::Approach || Now - StepStarted > 5.0)
				{
					Test.TestTrue(TEXT("A07: King resumes approaching a hazard"), KingState == EScapegoatKingState::Approach);
					Test.TestEqual(TEXT("A06: Cancelled warning dealt no delayed damage"), Goat->GetScapegoatHealth(), HealthBeforeAttack);
					Advance(EStep::Bond, Now);
				}
				break;
			case EStep::Bond:
				if (Goat->GetScapegoatHealth() < HealthBeforeAttack || Now - StepStarted > 8.0)
				{
					Test.TestEqual(TEXT("A05: One hazard hit costs exactly 25 HP"), Goat->GetScapegoatHealth(), HealthBeforeAttack - 25.f);
					Advance(EStep::BondSettled, Now);
				}
				break;
			case EStep::BondSettled:
				if (Now - StepStarted > 0.8)
				{
					Test.TestEqual(TEXT("A05: The same demonstration gives no second damage event"),
						Goat->GetScapegoatHealth(), HealthBeforeAttack - 25.f);
					Advance(EStep::RestartDuringWarning, Now);
				}
				break;
			case EStep::RestartDuringWarning:
				if (KingState == EScapegoatKingState::Telegraph)
				{
					Tap(*Controller, EKeys::R);
					Advance(EStep::CheckResetForLoss, Now);
				}
				break;
			case EStep::CheckResetForLoss:
				if (PreviousMode.Get() != Mode)
				{
					CheckReset(*World, *Mode, *Goat);
					Test.TestTrue(TEXT("A10: Old warning is gone"), KingState == EScapegoatKingState::Approach);
					Advance(EStep::NoStaleWarning, Now);
				}
				break;
			case EStep::NoStaleWarning:
				if (Now - StepStarted > 3.15)
				{
					Test.TestEqual(TEXT("A10: Old warning cannot fire into the new round"), Goat->GetScapegoatHealth(), 100.f);
					Advance(EStep::Lose, Now);
				}
				break;
			case EStep::Lose:
				if (Mode->GetRoundState() == EScapegoatRound::Defeat || Now - StepStarted > 40.0)
				{
					Test.TestTrue(TEXT("A08: Idle round ends in defeat"), Mode->GetRoundState() == EScapegoatRound::Defeat);
					Test.TestEqual(TEXT("A08: Defeat health is zero"), Goat->GetScapegoatHealth(), 0.f);
					Tap(*Controller, EKeys::R);
					Advance(EStep::CheckResetForWin, Now);
				}
				break;
			case EStep::CheckResetForWin:
				if (PreviousMode.Get() != Mode)
				{
					CheckReset(*World, *Mode, *Goat);
					Advance(EStep::Survive, Now);
				}
				break;
			case EStep::Survive:
				if (Mode->GetRoundState() != EScapegoatRound::Playing || Now - StepStarted > 46.0)
				{
					Test.TestTrue(TEXT("A09: Surviving 45 seconds wins"), Mode->GetRoundState() == EScapegoatRound::Victory);
					Test.TestEqual(TEXT("A09: Victory countdown is zero"), Mode->GetTimeRemaining(), 0.f);
					Test.TestTrue(TEXT("A09: Goat has health on victory"), Goat->GetScapegoatHealth() > 0.f);
					return true;
				}
				if (KingState == EScapegoatKingState::Telegraph && Mode->CanHeadbutt())
				{
					HeadbuttCharacter(*Controller, *Goat, *King);
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep
		{
			ResetForTest, Start, Move, Jump, Land, Prop, FindGuard, GuardKnockback, Warning, Knockback, Recovery, Bond, BondSettled,
			RestartDuringWarning, CheckResetForLoss, NoStaleWarning, Lose, CheckResetForWin, Survive
		};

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

		static void HeadbuttCharacter(APlayerController& Controller, AKingdomJamCharacter& Goat, const ACharacter& Target)
		{
			// Position the test pawn beside the target, then use the real input binding.
			Goat.SetActorLocation(Target.GetActorLocation() - FVector(148.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			Controller.SetControlRotation(FRotator::ZeroRotator);
			Tap(Controller, EKeys::LeftMouseButton);
		}

		static AStaticMeshActor* FindPracticeCrate(UWorld& World)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->ActorHasTag(TEXT("ScapegoatProp")) && Actor->GetActorLocation().Y < 0.f)
				{
					return *Actor;
				}
			}
			return nullptr;
		}

		void Advance(EStep Next, double Now)
		{
			Step = Next;
			StepStarted = Now;
		}

		void CheckReset(UWorld& World, AScapegoatGameMode& Mode, const AKingdomJamCharacter& Goat)
		{
			PreviousMode = &Mode;
			Test.TestEqual(TEXT("A10: Restart restores health"), Goat.GetScapegoatHealth(), 100.f);
			Test.TestTrue(TEXT("A10: Restart restores the countdown and cooldown"),
				Mode.GetTimeRemaining() > 44.f && Mode.CanHeadbutt());
			AStaticMeshActor* Crate = FindPracticeCrate(World);
			Test.TestTrue(TEXT("A10: Restart spawns a fresh prop at its original position"), Crate && Prop.Get() != Crate
				&& FVector::Dist2D(Crate->GetActorLocation(), PropStart) < 10.f);
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 150.0;
		EStep Step = EStep::ResetForTest;
		double StepStarted = 0.0;
		double JumpStartZ = 0.0;
		float HealthBeforeAttack = 100.f;
		FVector PlayerStart;
		FVector KingStart;
		FVector PropStart;
		FVector GuardStart;
		TWeakObjectPtr<ACharacter> Guard;
		TWeakObjectPtr<AStaticMeshActor> Prop;
		TWeakObjectPtr<AScapegoatGameMode> PreviousMode;
	};
}

bool FScapegoatSmokeTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FScapegoatPlayRound>(*this));
	return true;
}

#endif
