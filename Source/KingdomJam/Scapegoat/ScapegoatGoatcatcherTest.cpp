#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatGoatcatcherTest, "Scapegoat.Goatcatcher",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseGoatcatcher final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseGoatcatcher(FAutomationTestBase& InTest) : Test(InTest)
		{
			FParse::Value(FCommandLine::Get(), TEXT("SG38Counter="), Scenario);
		}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("SG38 %s timed out in step %d"), *Scenario, static_cast<int32>(Step)));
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
		enum class EStep { Begin, Place, Windup, Outcome, Stun, Immunity, Restart };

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

		static void Place(ACharacter& Character, FVector XY)
		{
			XY.Z = Character.GetActorLocation().Z;
			Character.SetActorLocation(XY, false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
		}

		static AStaticMeshActor* FindCrate(UWorld& World)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->ActorHasTag(TEXT("PracticeCrate")) && Actor->GetStaticMeshComponent()->IsSimulatingPhysics())
				{
					return *Actor;
				}
			}
			return nullptr;
		}

		static UStaticMeshComponent* FindTabletopMug(UWorld& World)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				const UStaticMeshComponent* Visual = FindObjectFast<UStaticMeshComponent>(*Actor, TEXT("ScapegoatPropArt"));
				if (Visual && Visual->GetStaticMesh() && Visual->GetStaticMesh()->GetFName() == TEXT("SM_WoodenMug"))
				{
					return Actor->GetStaticMeshComponent();
				}
			}
			return nullptr;
		}

		static void StageCrate(AStaticMeshActor& Crate, FVector XY, bool bMove)
		{
			XY.Z = 35.0;
			Crate.SetActorLocation(XY, false, nullptr, ETeleportType::TeleportPhysics);
			UStaticMeshComponent* Body = Crate.GetStaticMeshComponent();
			Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			if (bMove)
			{
				Body->SetPhysicsLinearVelocity(FVector(0, -690, 0));
			}
			else
			{
				Body->SetSimulatePhysics(false);
			}
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || Mode->GetFestivalDay() < 1)
			{
				return false;
			}
			const double Now = World.GetTimeSeconds();
			const int32 Day = Mode->GetFestivalDay();
			if (Step == EStep::Begin)
			{
				Test.TestTrue(TEXT("SG38 must be opted in"), Mode->UsesGoatcatcher());
				bAirSlam = Mode->UsesAirSlam();
				bRoyalFart = Mode->UsesRoyalFart();
				PreviousMode = Mode;
				Mode->RestartRound();
				Step = EStep::Place;
				return false;
			}
			if (Step == EStep::Restart)
			{
				if (PreviousMode.Get() == Mode)
				{
					return false;
				}
				Test.TestTrue(TEXT("Restart restores Act I and keeps SG38"), Day == 1 && Mode->UsesGoatcatcher());
				Test.TestEqual(TEXT("Restart preserves the independent Air Slam option"), Mode->UsesAirSlam(), bAirSlam);
				Test.TestEqual(TEXT("Restart preserves the independent Royal Fart option"), Mode->UsesRoyalFart(), bRoyalFart);
				Test.TestNull(TEXT("Catcher is absent in Act I"), Mode->GetGoatcatcher());
				Test.TestTrue(TEXT("Old catcher is destroyed"), !PreviousCatcher.IsValid());
				Test.TestTrue(TEXT("New goat has full health and free controls"),
					Goat->GetScapegoatHealth() == 100.f && !Goat->IsGoatcatcherStunned() && !Goat->IsGoatcatcherImmune());
				return true;
			}
			if (PreviousMode.Get() == Mode && Step == EStep::Place)
			{
				return false;
			}
			if (Step == EStep::Place && Day == 1)
			{
				if (!bCheckedOpening)
				{
					bCheckedOpening = true;
					Test.TestNull(TEXT("Catcher absent before Act II"), Mode->GetGoatcatcher());
					// Stage out of pursuit range until the first royal warning passes.
					Place(*Goat, FVector(-450, 450, 0));
				}
				return false;
			}
			ACharacter* Catcher = Mode->GetGoatcatcher();
			if (!Catcher)
			{
				return false;
			}

			const FVector Start(-365, -545, 0);
			if (Step == EStep::Place)
			{
				if (Scenario == TEXT("chaos"))
				{
					// Douse the active brazier by staging its ordinary physical water barrels.
					if ((Day == 3 || Day == 4) && !Mode->IsFireDoused())
					{
						const AActor* Water = Mode->GetWaterBarrel();
						const AActor* Brazier = Mode->GetBrazier();
						if (Water && Brazier)
						{
							AActor* Barrel = const_cast<AActor*>(Water);
							FVector At = Brazier->GetActorLocation();
							At.Z = Barrel->GetActorLocation().Z;
							Barrel->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
						}
					}
					if (Day == 4 && Mode->GetSecondGuard())
					{
						Place(*Goat, FVector(-320, 315, 0));
						if (Catcher->GetCharacterMovement()->MaxWalkSpeed >= 385.f)
						{
							Test.TestTrue(TEXT("Catcher is separate from both existing guards"),
								Catcher != Mode->GetGuard() && Catcher != Mode->GetSecondGuard());
							Test.AddInfo(TEXT("SG38 Royal Chaos pursuit uses 385 cm/s"));
							return true;
						}
					}
					return false;
				}
				if (Day != 2)
				{
					Test.AddError(TEXT("Catcher did not start in Act II"));
					return true;
				}
				const EScapegoatKingState RoyalState = Mode->GetKing()->GetDemonstrationState();
				if (180.0 - Mode->GetTimeRemaining() < 25.0 || RoyalState == EScapegoatKingState::Telegraph
					|| RoyalState == EScapegoatKingState::Demonstrate)
				{
					return false;
				}
				const AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(Catcher);
				Test.TestTrue(TEXT("Catcher reuses animated guard art and owns no active spear"),
					Skeletal && Skeletal->HasGuardPresentation() && !Skeletal->IsSpearLoose());
				Test.TestTrue(TEXT("Catcher is separate from the royal guard"), Catcher != Mode->GetGuard());
				Place(*Catcher, Start);
				const double Distance = Scenario == TEXT("navigate") ? 235.0 : 132.0;
				Place(*Goat, Start - FVector(0, Distance, 0));
				Controller->SetControlRotation(FRotator(0, 90, 0));
				Crate = FindCrate(World);
				if (Scenario == TEXT("navigate") && Crate.IsValid())
				{
					StageCrate(*Crate, Start - FVector(0, 118, 0), false);
				}
				Step = EStep::Windup;
				return false;
			}

			if (Step == EStep::Windup)
			{
				if (Scenario == TEXT("navigate") && FMath::Abs(Catcher->GetActorLocation().X - Start.X) > 75.)
				{
					Test.TestTrue(TEXT("The obstacle stayed in place"), Crate.IsValid()
						&& FVector::Dist2D(Crate->GetActorLocation(), Start - FVector(0, 118, 0)) < 5.);
					Test.AddInfo(TEXT("SG38 catcher steered around a blocking crate"));
					return true;
				}
				const double Windup = Mode->GetCatchWindupRemaining();
				if (Windup <= 0.0)
				{
					return false;
				}
				if (Scenario == TEXT("navigate"))
				{
					Test.AddError(TEXT("Catcher started through the blocking crate before steering around it"));
					return true;
				}
				HealthBefore = Goat->GetScapegoatHealth();
				ResolveAt = Now + Windup;
				if (Scenario == TEXT("sprint"))
				{
					Controller->SetControlRotation(FRotator(0, -90, 0));
					Input(*Controller, EKeys::LeftShift, IE_Pressed);
					Input(*Controller, EKeys::W, IE_Pressed);
				}
				else if (Scenario == TEXT("dodge"))
				{
					// A sidestep input across the committed facing, starting near the edge of its arc.
					Place(*Goat, Catcher->GetActorLocation() + FVector(50, -88, 0));
					Input(*Controller, EKeys::A, IE_Pressed);
				}
				else if (Scenario == TEXT("headbutt")) { Tap(*Controller, EKeys::LeftMouseButton); }
				else if (Scenario == TEXT("bleat")) { Tap(*Controller, EKeys::Q); }
				else if (Scenario == TEXT("fart")) { Tap(*Controller, EKeys::F); }
				else if (Scenario == TEXT("tabletop"))
				{
					UStaticMeshComponent* Mug = FindTabletopMug(World);
					if (!Test.TestNotNull(TEXT("The final tabletop mug is available"), Mug))
					{
						return true;
					}
					StunPosition = Goat->GetActorLocation();
					Mug->SetWorldLocationAndRotation(Catcher->GetActorLocation() + FVector(0, 144, -52),
						FRotator::ZeroRotator, false, nullptr, ETeleportType::ResetPhysics);
					Mug->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
					Mug->SetPhysicsLinearVelocity(FVector(0, -980, 70));
				}
				else if (Scenario == TEXT("prop") || Scenario == TEXT("cover"))
				{
					if (!Test.TestTrue(TEXT("Counter uses an existing practice crate"), Crate.IsValid()))
					{
						return true;
					}
					const FVector Position = Catcher->GetActorLocation();
					StageCrate(*Crate, Scenario == TEXT("prop") ? Position + FVector(0, 190, 0)
						: (Position + Goat->GetActorLocation()) * 0.5, Scenario == TEXT("prop"));
				}
				Step = EStep::Outcome;
				return false;
			}

			if (Step == EStep::Outcome)
			{
				if (!bCaptured && Now >= ResolveAt - .45 && FParse::Param(FCommandLine::Get(), TEXT("SG38Capture")))
				{
					bCaptured = true;
					FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
						FPaths::ProjectSavedDir() / TEXT("SG38/CatchWindup.png")), false, false);
				}
				if (Scenario == TEXT("dodge") && !bStoppedDodge
					&& Goat->GetActorLocation().X - Catcher->GetActorLocation().X > 87.0)
				{
					bStoppedDodge = true;
					Input(*Controller, EKeys::A, IE_Released);
					Goat->GetCharacterMovement()->StopMovementImmediately();
				}
				const bool bWantsCatch = Scenario == TEXT("stun") || Scenario == TEXT("restart");
				if (bWantsCatch && Goat->IsGoatcatcherStunned())
				{
					Test.TestEqual(TEXT("Catch leaves HP unchanged"), Goat->GetScapegoatHealth(), HealthBefore);
					Test.TestTrue(TEXT("Stun blocks movement, jump and headbutt"), Goat->IsMoveInputIgnored()
						&& !Goat->CanJump() && !Mode->CanHeadbutt());
					Test.TestFalse(TEXT("Stun cannot be refreshed"), Goat->TryApplyGoatcatcherStun());
					if (Scenario == TEXT("restart"))
					{
						PreviousMode = Mode;
						PreviousCatcher = Catcher;
						Tap(*Controller, EKeys::R);
						Step = EStep::Restart;
						return false;
					}
					CaughtAt = Now;
					StunPosition = Goat->GetActorLocation();
					Input(*Controller, EKeys::D, IE_Pressed);
					Step = EStep::Stun;
					return false;
				}
				const bool bInterrupt = Scenario == TEXT("headbutt") || Scenario == TEXT("bleat") || Scenario == TEXT("fart")
					|| Scenario == TEXT("prop") || Scenario == TEXT("tabletop");
				if (bInterrupt && Mode->GetCatchWindupRemaining() <= 0.0 && Now < ResolveAt - .04)
				{
					Test.TestFalse(TEXT("Interrupt prevents the catch"), Goat->IsGoatcatcherStunned());
					if (Scenario == TEXT("tabletop"))
					{
						Test.TestTrue(TEXT("The mug counter does not displace or launch the goat"),
							FVector::Dist(Goat->GetActorLocation(), StunPosition) < 4. && Goat->GetVelocity().Z < 5.);
					}
					Test.AddInfo(FString::Printf(TEXT("SG38 %s cancelled the active catch windup"), *Scenario));
					return true;
				}
				if (Now > ResolveAt + .12)
				{
					if (Scenario == TEXT("sprint"))
					{
						Test.TestTrue(TEXT("Sprint opens a clear escape gap"),
							Goat->GetVelocity().Size2D() > 500.f && FVector::Dist2D(Catcher->GetActorLocation(), Goat->GetActorLocation()) > 260.f);
					}
					if (Scenario == TEXT("dodge"))
					{
						Test.TestTrue(TEXT("Sidestep evades the facing while still within reach"),
							bStoppedDodge && FVector::Dist2D(Catcher->GetActorLocation(), Goat->GetActorLocation()) <= 144.f);
					}
					Input(*Controller, EKeys::W, IE_Released);
					Input(*Controller, EKeys::A, IE_Released);
					Input(*Controller, EKeys::LeftShift, IE_Released);
					Test.TestTrue(FString::Printf(TEXT("SG38 %s escaped or blocked the live catch"), *Scenario),
						!bWantsCatch && !bInterrupt && !Goat->IsGoatcatcherImmune());
					return true;
				}
				return false;
			}

			if (Step == EStep::Stun && !Goat->IsGoatcatcherStunned())
			{
				Test.TestTrue(TEXT("Stun lasts one second"), FMath::IsNearlyEqual(Now - CaughtAt, 1.0, .04));
				Test.TestTrue(TEXT("Movement and headbutt recover immediately"), !Goat->IsMoveInputIgnored() && Mode->CanHeadbutt());
				Test.TestTrue(TEXT("Post-stun immunity remains active"), Goat->IsGoatcatcherImmune());
				Test.TestFalse(TEXT("A catch during post-stun immunity is rejected"), Goat->TryApplyGoatcatcherStun());
				RecoveredAt = Now;
				Step = EStep::Immunity;
				return false;
			}
			if (Step == EStep::Immunity && !Goat->IsGoatcatcherImmune())
			{
				Input(*Controller, EKeys::D, IE_Released);
				Test.TestTrue(TEXT("Immunity lasts three seconds after movement returns"), FMath::IsNearlyEqual(Now - RecoveredAt, 3.0, .05));
				Test.TestTrue(TEXT("Catcher stays on cooldown beyond immunity expiry"), Mode->GetCatchWindupRemaining() <= 0.0);
				Test.TestTrue(TEXT("Held movement input actually resumes after the stun"),
					FVector::Dist2D(Goat->GetActorLocation(), StunPosition) > 50.);
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		FString Scenario = TEXT("stun");
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		TWeakObjectPtr<ACharacter> PreviousCatcher;
		TWeakObjectPtr<AStaticMeshActor> Crate;
		EStep Step = EStep::Begin;
		double ResolveAt = 0.0;
		double CaughtAt = 0.0;
		double RecoveredAt = 0.0;
		double Deadline = FPlatformTime::Seconds() + 120.0;
		float HealthBefore = 0.f;
		FVector StunPosition = FVector::ZeroVector;
		bool bCheckedOpening = false;
		bool bStoppedDodge = false;
		bool bCaptured = false;
		bool bAirSlam = false;
		bool bRoyalFart = false;
	};
}

bool FScapegoatGoatcatcherTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FExerciseGoatcatcher(*this));
	return true;
}

#endif
