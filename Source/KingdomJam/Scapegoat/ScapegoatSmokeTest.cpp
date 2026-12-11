#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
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
					Capture(TEXT("SG04-Approach.png"));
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
				if (Controller->PlayerCameraManager)
				{
					bSawImpactShake |= FMath::Abs(Controller->PlayerCameraManager->GetCameraRotation().Roll) > 0.1
						&& FMath::IsNearlyZero(Controller->GetControlRotation().Roll);
				}
				if (Now - StepStarted > 0.25)
				{
					const double Moved = Prop.IsValid() ? FVector::Dist2D(PropStart, Prop->GetActorLocation()) : 0.0;
					Test.TestTrue(TEXT("A03: LMB moves the simulated prop"), Moved > 30.0);
					Test.TestTrue(TEXT("Impact shakes the camera while preserving control rotation"), bSawImpactShake);
					Test.AddInfo(FString::Printf(TEXT("Practice prop moved %.0f cm"), Moved));
					Advance(EStep::Warning, Now);
				}
				break;
			case EStep::Warning:
				if (KingState == EScapegoatKingState::Telegraph)
				{
					const float Warning = King->GetStateTimeRemaining();
					Test.TestTrue(TEXT("King warning opens with about two seconds"), Warning >= 1.95f && Warning <= 2.3f);
					Test.TestFalse(TEXT("First warning targets the king"), Mode->IsGuardDemonstration());
					Test.AddInfo(FString::Printf(TEXT("King warning opens at %.2f seconds"), Warning));
					Capture(TEXT("SG04-KingWarning.png"));
					Advance(EStep::Strike, Now);
				}
				break;
			case EStep::Strike:
				if (Now - StepStarted > 0.3 && Mode->CanHeadbutt())
				{
					Test.TestTrue(TEXT("Warning stays actionable before execution"), King->GetWarningFraction() > 0.5f);
					HealthBeforeAttack = Goat->GetScapegoatHealth();
					KingStart = King->GetActorLocation();
					BuildCorner(*World, KingStart);
					HeadbuttCharacter(*Controller, *Goat, *King, IntoCorner);
					LastKingLocation = KingStart;
					FirstHitAt = Now;
					Advance(EStep::Knockback, Now);
				}
				break;
			case EStep::Knockback:
				ObserveRecovery(*King, *Mode, Now);
				if (Now - StepStarted > 0.25)
				{
					const double Moved = FVector::Dist2D(KingStart, King->GetActorLocation());
					Test.TestTrue(TEXT("A04: Headbutt interrupts the warning"), KingState == EScapegoatKingState::Interrupted);
					Test.TestTrue(TEXT("A04: Headbutt displaces the king"), Moved > 30.0);
					Test.TestEqual(TEXT("A06: Headbutt never transfers damage"), Goat->GetScapegoatHealth(), HealthBeforeAttack);
					Test.TestTrue(TEXT("Stagger resistance starts after the interruption"), King->IsStaggerResistant());
					Test.AddInfo(FString::Printf(TEXT("King knocked back %.0f cm"), Moved));
					Advance(EStep::Recovery, Now);
				}
				break;
			case EStep::Recovery:
				ObserveRecovery(*King, *Mode, Now);
				if (KingState == EScapegoatKingState::Approach || Now - StepStarted > 4.0)
				{
					Test.TestTrue(TEXT("A07: King resumes approaching a hazard"), KingState == EScapegoatKingState::Approach);
					Test.TestEqual(TEXT("A06: Cancelled warning dealt no delayed damage"), Goat->GetScapegoatHealth(), HealthBeforeAttack);
					Test.TestTrue(TEXT("The king was pushed against both corner walls"), bReachedCorner);
					Test.TestTrue(TEXT("Resistance expires after approximately 1.5 seconds"),
						ResistanceObserved > 1.4 && ResistanceObserved < 1.65 && !King->IsStaggerResistant());
					Test.TestTrue(TEXT("Rapid headbutts did not extend interruption or recovery"), Now - FirstHitAt < 1.95);
					Advance(EStep::Pursuit, Now);
				}
				else
				{
					SpamHeadbutt(*Controller, *Goat, *King, *Mode, Now);
				}
				break;
			case EStep::Pursuit:
				ObserveRecovery(*King, *Mode, Now);
				bObservedDetour |= KingState == EScapegoatKingState::Recover;
				if (KingState == EScapegoatKingState::Telegraph || Now - StepStarted > 12.0)
				{
					Test.TestTrue(TEXT("King detects a blocked approach and takes a recovery detour"), bObservedDetour);
					Test.TestTrue(TEXT("King escapes with continuous movement"), LargestKingStep < 65.0);
					Test.TestTrue(TEXT("Repeated legal headbutts included two confirmed braced impacts"), BracedHits >= 2);
					Test.TestTrue(TEXT("The second hit is sent as soon as the cooldown expires"), SecondHitDelay >= 0.63 && SecondHitDelay <= 0.72);
					Test.TestTrue(TEXT("King resumes the scheduled guard demonstration"), Mode->IsGuardDemonstration()
						&& KingState == EScapegoatKingState::Telegraph);
					if (KingState != EScapegoatKingState::Telegraph)
					{
						return true;
					}
					Test.TestTrue(TEXT("Guard warning opens with about two seconds"),
						King->GetStateTimeRemaining() >= 1.95f && King->GetStateTimeRemaining() <= 2.3f);
					Test.TestEqual(TEXT("No damage during recovery"), Goat->GetScapegoatHealth(), HealthBeforeAttack);
					Test.AddInfo(FString::Printf(TEXT("King reached the guard warning under %d legal follow-up headbutts; %d braced hits, maximum step %.1f cm"),
						SpamCount, BracedHits, LargestKingStep));
					if (bCaptureWarnings)
					{
						Goat->SetActorLocation(FVector(1080.f, 460.f, 98.f), false, nullptr, ETeleportType::TeleportPhysics);
						Controller->SetControlRotation(FRotator(-7.f, 90.f, 0.f));
						Capture(TEXT("SG04-GuardWarning.png"));
					}
					Advance(EStep::Bond, Now);
				}
				else
				{
					SpamHeadbutt(*Controller, *Goat, *King, *Mode, Now);
				}
				break;
			case EStep::Bond:
				if (Goat->GetScapegoatHealth() < HealthBeforeAttack || Now - StepStarted > 8.0)
				{
					Test.TestEqual(TEXT("A05: One hazard hit costs exactly 25 HP"), Goat->GetScapegoatHealth(), HealthBeforeAttack - 25.f);
					Test.TestTrue(TEXT("Guard warning completes before execution"),
						KingState == EScapegoatKingState::Demonstrate && Now - StepStarted >= 2.0);
					Capture(TEXT("SG04-Execution.png"));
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
				if (Now - StepStarted > 2.85)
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
					Test.TestTrue(TEXT("Guard was intercepted and its scheduled damage was cancelled"), bGuardVerified);
					return true;
				}
				if (bCheckGuardHit && KingState == EScapegoatKingState::Interrupted && Now - GuardHitAt > 0.25 && !bSawGuardKnockback)
				{
					bSawGuardKnockback = true;
					const double Moved = FVector::Dist2D(GuardBeforeHit, Mode->GetGuard()->GetActorLocation());
					Test.TestTrue(TEXT("Guard interception produces immediate knockback"), Moved > 30.0);
					Test.AddInfo(FString::Printf(TEXT("Guard knocked back %.0f cm during interception"), Moved));
				}
				if (bCheckGuardHit && KingState == EScapegoatKingState::Approach)
				{
					bCheckGuardHit = false;
					bGuardVerified = true;
					Test.TestTrue(TEXT("Guard attack enters the interrupted phase"), bSawGuardKnockback);
					Test.TestEqual(TEXT("Guard interruption cancels damage through recovery"), Goat->GetScapegoatHealth(), HealthBeforeGuardHit);
				}
				if (KingState == EScapegoatKingState::Telegraph && Mode->CanHeadbutt())
				{
					if (Mode->IsGuardDemonstration() && IsValid(Mode->GetGuard()))
					{
						if (!bTriedWrongTarget)
						{
							bTriedWrongTarget = true;
							HeadbuttCharacter(*Controller, *Goat, *King, -FVector::ForwardVector);
							break;
						}
						if (!bGuardVerified)
						{
							Test.TestTrue(TEXT("Hitting the king did not cancel the guard's warning"),
								Mode->GetFeedback().Contains(TEXT("HEADBUTT THE GUARD")));
							HealthBeforeGuardHit = Goat->GetScapegoatHealth();
							GuardBeforeHit = Mode->GetGuard()->GetActorLocation();
							GuardHitAt = Now;
							bCheckGuardHit = true;
						}
						HeadbuttCharacter(*Controller, *Goat, *Mode->GetGuard(), FVector::ForwardVector);
					}
					else
					{
						HeadbuttCharacter(*Controller, *Goat, *King);
					}
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep
		{
			ResetForTest, Start, Move, Jump, Land, Prop, Warning, Strike, Knockback, Recovery, Pursuit, Bond, BondSettled,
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

		static void HeadbuttCharacter(APlayerController& Controller, AKingdomJamCharacter& Goat, const ACharacter& Target,
			const FVector& Direction = FVector::ForwardVector)
		{
			// Position the test pawn beside the target, then use the real input binding.
			Goat.SetActorLocation(Target.GetActorLocation() - Direction * 148.f, false, nullptr, ETeleportType::TeleportPhysics);
			Controller.SetControlRotation(Direction.Rotation());
			Tap(Controller, EKeys::LeftMouseButton);
		}

		static void BuildCorner(UWorld& World, const FVector& Origin)
		{
			// Two runtime walls catch the knockback and block the direct route to the next pad.
			const auto AddWall = [&](const FVector& Offset, const FVector& HalfExtents)
			{
				AActor* Wall = World.SpawnActor<AActor>();
				UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
				Wall->SetRootComponent(Box);
				Wall->AddInstanceComponent(Box);
				Box->SetBoxExtent(HalfExtents);
				Box->SetCollisionProfileName(TEXT("BlockAll"));
				Box->SetWorldLocation(Origin + Offset);
				Box->RegisterComponent();
			};
			AddWall(FVector(175.f, 105.f, 30.f), FVector(10.f, 185.f, 160.f));
			AddWall(FVector(44.f, 175.f, 30.f), FVector(158.f, 10.f, 160.f));
		}

		void ObserveRecovery(const AScapegoatKing& King, const AScapegoatGameMode& Mode, double Now)
		{
			const FVector Here = King.GetActorLocation();
			LargestKingStep = FMath::Max(LargestKingStep, FVector::Dist2D(Here, LastKingLocation));
			LastKingLocation = Here;
			bReachedCorner |= Here.X - KingStart.X >= 108.f && Here.Y - KingStart.Y >= 108.f;
			if (King.IsStaggerResistant())
			{
				ResistanceObserved = Now - FirstHitAt;
			}
			if (bPendingSpam)
			{
				BracedHits += Mode.GetImpactFlash() > 0.f && Mode.GetFeedback().Contains(TEXT("BRACED")) ? 1 : 0;
				bPendingSpam = false;
			}
		}

		void SpamHeadbutt(APlayerController& Controller, AKingdomJamCharacter& Goat, const AScapegoatKing& King,
			const AScapegoatGameMode& Mode, double Now)
		{
			if (Mode.CanHeadbutt())
			{
				if (++SpamCount == 1)
				{
					SecondHitDelay = Now - FirstHitAt;
				}
				HeadbuttCharacter(Controller, Goat, King, IntoCorner);
				bPendingSpam = true;
			}
		}

		void Capture(const TCHAR* Filename) const
		{
			if (bCaptureWarnings)
			{
				FScreenshotRequest::RequestScreenshot(Filename, true, false);
			}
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
		float HealthBeforeGuardHit = 100.f;
		FVector PlayerStart;
		FVector KingStart;
		FVector PropStart;
		FVector LastKingLocation;
		FVector GuardBeforeHit;
		const FVector IntoCorner = FVector(1.f, 1.f, 0.f).GetSafeNormal();
		const bool bCaptureWarnings = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCaptureWarnings"));
		double FirstHitAt = 0.0;
		double GuardHitAt = 0.0;
		double ResistanceObserved = 0.0;
		double LargestKingStep = 0.0;
		double SecondHitDelay = 0.0;
		int32 SpamCount = 0;
		int32 BracedHits = 0;
		bool bReachedCorner = false;
		bool bObservedDetour = false;
		bool bPendingSpam = false;
		bool bSawImpactShake = false;
		bool bSawGuardKnockback = false;
		bool bGuardVerified = false;
		bool bTriedWrongTarget = false;
		bool bCheckGuardHit = false;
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
