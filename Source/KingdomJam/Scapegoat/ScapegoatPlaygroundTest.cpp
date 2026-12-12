#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/CapsuleComponent.h"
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
#include "ScapegoatKing.h"
#include "ScapegoatPlayground.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatPlaygroundTest, "Scapegoat.Playground",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FPlayImpactTrial final : public IAutomationLatentCommand
	{
	public:
		explicit FPlayImpactTrial(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Playground timed out in step %d"), static_cast<int32>(Step)));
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
		enum class EStep { Restart, Standing, StandingResult, KingRun, KingImpact, GuardRun, GuardImpact, CrateRun, CrateImpact, Wall, Timer, VerifyRestart };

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

		static void PlaceGoat(AKingdomJamCharacter& Goat, APlayerController& Controller, const FVector& Position, float Yaw)
		{
			Goat.SetActorLocation(FVector(Position.X, Position.Y, 92.f), false, nullptr, ETeleportType::TeleportPhysics);
			Goat.GetCharacterMovement()->StopMovementImmediately();
			Controller.SetControlRotation(FRotator(0.f, Yaw, 0.f));
		}

		static void StartRun(AKingdomJamCharacter& Goat, APlayerController& Controller, const FVector& Target)
		{
			PlaceGoat(Goat, Controller, Target - FVector(0.f, 447.f, 0.f), 90.f);
			Input(Controller, EKeys::LeftShift, IE_Pressed);
			Input(Controller, EKeys::W, IE_Pressed);
		}

		bool StrikeInRange(AKingdomJamCharacter& Goat, APlayerController& Controller, const AActor& Target)
		{
			if (FVector::Dist2D(Goat.GetActorLocation(), Target.GetActorLocation()) > 158.f)
			{
				return false;
			}
			Test.TestTrue(TEXT("The test strike uses actual forward sprint speed"), Goat.GetVelocity().Y > 715.f);
			Tap(Controller, EKeys::LeftMouseButton);
			Input(Controller, EKeys::W, IE_Released);
			Input(Controller, EKeys::LeftShift, IE_Released);
			return true;
		}

		static AStaticMeshActor* FindProp(UWorld& World, FName Tag)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->ActorHasTag(Tag))
				{
					return *Actor;
				}
			}
			return nullptr;
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatPlayground* Mode = World.GetAuthGameMode<AScapegoatPlayground>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard() || !Mode->GetSecondGuard())
			{
				return false;
			}
			if (PreviousMode.Get() == Mode || Mode->GetRoundState() == EScapegoatRound::Restarting)
			{
				return false;
			}

			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			const ACharacter& Guard = *Mode->GetGuard();
			const ACharacter& SecondGuard = *Mode->GetSecondGuard();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Now = World.GetTimeSeconds();
			const double Elapsed = 30.0 - Mode->GetTimeRemaining();
			const double Age = Now - StepAt;
			const bool bArcade = Preset == TEXT("Arcade");
			const bool bPowered = bArcade || Preset == TEXT("Heavy");

			switch (Step)
			{
			case EStep::Restart:
				Preset = UGameplayStatics::ParseOption(Mode->OptionsString, TEXT("Impact"));
				if (Preset.IsEmpty())
				{
					Preset = TEXT("Classic");
				}
				Test.TestEqual(TEXT("The requested preset was selected"), FString(Mode->GetImpactPresetName()), Preset);
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::Standing;
				break;
			case EStep::Standing:
				if (Elapsed >= 0.35)
				{
					InitialKing = King.GetActorLocation();
					PlaceGoat(*Goat, *Controller, InitialKing - FVector(0.f, 135.f, 0.f), 90.f);
					Tap(*Controller, EKeys::LeftMouseButton);
					StepAt = Now;
					Step = EStep::StandingResult;
				}
				break;
			case EStep::StandingResult:
				StandingRise = FMath::Max(StandingRise, King.GetActorLocation().Z - InitialKing.Z);
				if (Age > 0.64)
				{
					StandingTravel = FVector::Dist2D(King.GetActorLocation(), InitialKing);
					Test.TestTrue(TEXT("A standing headbutt stays useful and low"), StandingTravel > 35.0 && StandingRise < 20.0);
					PreviousMode = Mode;
					Tap(*Controller, EKeys::R);
					Step = EStep::KingRun;
					bRunStarted = false;
				}
				break;
			case EStep::KingRun:
				if (!bRunStarted && Elapsed >= 0.40)
				{
					InitialKing = King.GetActorLocation();
					RestPose = King.GetPresentationRoot()->GetRelativeTransform();
					StartRun(*Goat, *Controller, InitialKing);
					bRunStarted = true;
				}
				if (bRunStarted && StrikeInRange(*Goat, *Controller, King))
				{
					StepAt = Now;
					Step = EStep::KingImpact;
				}
				break;
			case EStep::KingImpact:
				KingRise = FMath::Max(KingRise, King.GetActorLocation().Z - InitialKing.Z);
				KingTilt = FMath::Max(KingTilt, FMath::RadiansToDegrees(
					King.GetPresentationRoot()->GetRelativeRotation().Quaternion().AngularDistance(RestPose.GetRotation())));
				bUpright &= FMath::IsNearlyZero(King.GetActorRotation().Pitch) && FMath::IsNearlyZero(King.GetActorRotation().Roll);
				bKingContained &= FMath::Abs(King.GetActorLocation().Y) + King.GetCapsuleComponent()->GetScaledCapsuleRadius() <= 1200.1;
				if (Age > 1.52)
				{
					const double Travel = FVector::Dist2D(King.GetActorLocation(), InitialKing);
					Test.AddInfo(FString::Printf(TEXT("SG19 %s king: standing %.0f cm, sprint %.0f cm, apex +%.0f cm, visual tilt %.0f degrees"),
						*Preset, StandingTravel, Travel, KingRise, KingTilt));
					Test.TestTrue(TEXT("Sprint produces a stronger clean hit"), Travel > StandingTravel * 1.2 && Mode->WasLastImpactStrong());
					Test.TestTrue(TEXT("The selected preset produces its intended air motion"),
						bPowered ? KingRise > (bArcade ? 125.0 : 65.0) && Travel > (bArcade ? 800.0 : 520.0) && KingTilt > 85.0
						: KingRise < 25.0 && KingTilt < 35.0);
					Test.TestTrue(TEXT("The gameplay capsule stays upright and the mesh recovers"), bUpright
						&& King.GetPresentationRoot()->GetRelativeTransform().Equals(RestPose, 0.01)
						&& King.GetCharacterMovement()->IsMovingOnGround());
					Test.TestTrue(TEXT("The launched king stays inside the courtyard"), bKingContained);
					InitialSecond = SecondGuard.GetActorLocation();
					CrashesBeforeGuard = Audio.GetEffectCount(EScapegoatCue::PropCrash);
					StartRun(*Goat, *Controller, Guard.GetActorLocation());
					Step = EStep::GuardRun;
				}
				break;
			case EStep::GuardRun:
				if (StrikeInRange(*Goat, *Controller, Guard))
				{
					StepAt = Now;
					Step = EStep::GuardImpact;
				}
				break;
			case EStep::GuardImpact:
				bSawGuardRelay |= Mode->GetFeedback().Contains(TEXT("GUARD CHAIN"));
				if (Age > 1.40)
				{
					const double RelayTravel = FVector::Dist2D(InitialSecond, SecondGuard.GetActorLocation());
					Test.TestEqual(TEXT("Only launch presets relay a guard impact"), bSawGuardRelay, bPowered);
					Test.TestEqual(TEXT("A guard relay has one endpoint cue and cannot bounce back"),
						Audio.GetEffectCount(EScapegoatCue::PropCrash) - CrashesBeforeGuard, bPowered ? 1 : 0);
					Test.TestTrue(TEXT("A relayed guard moves to a measurable distance"), bPowered ? RelayTravel > 150.0 : RelayTravel < 10.0);
					Test.AddInfo(FString::Printf(TEXT("SG19 %s second guard traveled %.0f cm"), *Preset, RelayTravel));
					Lead = FindProp(World, TEXT("PlaygroundLead"));
					End = FindProp(World, TEXT("PlaygroundEnd"));
					if (!Test.TestNotNull(TEXT("Lead crate"), Lead.Get()) || !Test.TestNotNull(TEXT("End crate"), End.Get()))
					{
						return true;
					}
					EndStart = End->GetActorLocation();
					StartRun(*Goat, *Controller, Lead->GetActorLocation());
					Step = EStep::CrateRun;
				}
				break;
			case EStep::CrateRun:
				if (StrikeInRange(*Goat, *Controller, *Lead))
				{
					StepAt = Now;
					Step = EStep::CrateImpact;
				}
				break;
			case EStep::CrateImpact:
				PeakCrateSpeed = FMath::Max(PeakCrateSpeed, Lead->GetStaticMeshComponent()->GetPhysicsLinearVelocity().Size2D());
				bSawPropRelay |= Mode->GetFeedback().Contains(TEXT("PROP CHAIN"));
				if (Age > 1.25)
				{
					const double EndTravel = FVector::Dist2D(End->GetActorLocation(), EndStart);
					Test.TestTrue(TEXT("The sprint attack moves the last crate by contact"), EndTravel > 50.0);
					Test.TestEqual(TEXT("Power presets give the physical prop relay its own feedback"), bSawPropRelay, bPowered);
					Test.TestTrue(TEXT("All player-caused impacts preserve health and bond audio"),
						Goat->GetScapegoatHealth() == 100.f && Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0);
					Test.AddInfo(FString::Printf(TEXT("SG19 %s crate: lead peak %.0f cm/s, last crate traveled %.0f cm"),
						*Preset, PeakCrateSpeed, EndTravel));
					King.SetActorLocation(FVector(1300.f, -430.f, InitialKing.Z), false, nullptr, ETeleportType::TeleportPhysics);
					King.GetCharacterMovement()->StopMovementImmediately();
					PlaceGoat(*Goat, *Controller, FVector(1146.f, -430.f, 0.f), 0.f);
					PreviousImpactCues = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Tap(*Controller, EKeys::LeftMouseButton);
					StepAt = Now;
					Step = EStep::Wall;
				}
				break;
			case EStep::Wall:
				if (Age > 0.13)
				{
					Test.TestTrue(TEXT("The courtyard wall stops both the lunge and the strike"),
						Goat->GetActorLocation().X + Goat->GetCapsuleComponent()->GetScaledCapsuleRadius() <= 1200.1
						&& Audio.GetEffectCount(EScapegoatCue::Headbutt) == PreviousImpactCues);
					UGameplayStatics::ApplyDamage(&King, 13.f, Controller, Goat, nullptr);
					Test.TestEqual(TEXT("Goat-instigated damage is ignored by the bond"), Goat->GetScapegoatHealth(), 100.f);
					UGameplayStatics::ApplyDamage(&King, 13.f, nullptr, nullptr, nullptr);
					Test.TestTrue(TEXT("One valid external event transfers exactly once"), Goat->GetScapegoatHealth() == 87.f
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 1);
					Step = EStep::Timer;
				}
				break;
			case EStep::Timer:
				if (Mode->GetRoundState() == EScapegoatRound::Victory)
				{
					Test.TestTrue(TEXT("Playground ends at thirty seconds with no scheduled attacks"),
						Mode->GetTimeRemaining() == 0.f && Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 1);
					PreviousMode = Mode;
					Tap(*Controller, EKeys::R);
					Step = EStep::VerifyRestart;
				}
				break;
			case EStep::VerifyRestart:
			{
				const AStaticMeshActor* ResetCrate = FindProp(World, TEXT("PlaygroundEnd"));
				Test.TestTrue(TEXT("R restores preset, health, placements and clears impact events"),
					Preset == Mode->GetImpactPresetName() && Mode->GetTimeRemaining() > 29.f && Goat->GetScapegoatHealth() == 100.f
					&& FVector::Dist2D(King.GetActorLocation(), InitialKing) < 1.f
					&& FVector::Dist2D(SecondGuard.GetActorLocation(), InitialSecond) < 1.f
					&& IsValid(ResetCrate) && FVector::Dist2D(ResetCrate->GetActorLocation(), EndStart) < 1.f
					&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0 && !King.IsStaggerResistant());
				return true;
			}
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 65.0;
		EStep Step = EStep::Restart;
		TWeakObjectPtr<AScapegoatPlayground> PreviousMode;
		TWeakObjectPtr<AStaticMeshActor> Lead;
		TWeakObjectPtr<AStaticMeshActor> End;
		FString Preset;
		FVector InitialKing = FVector::ZeroVector;
		FVector InitialSecond = FVector::ZeroVector;
		FVector EndStart = FVector::ZeroVector;
		FTransform RestPose;
		double StepAt = 0.0;
		double StandingTravel = 0.0;
		double StandingRise = 0.0;
		double KingRise = 0.0;
		double KingTilt = 0.0;
		double PeakCrateSpeed = 0.0;
		int32 PreviousImpactCues = 0;
		int32 CrashesBeforeGuard = 0;
		bool bUpright = true;
		bool bKingContained = true;
		bool bRunStarted = false;
		bool bSawGuardRelay = false;
		bool bSawPropRelay = false;
	};
}

bool FScapegoatPlaygroundTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlayImpactTrial>(*this));
	return true;
}

#endif
