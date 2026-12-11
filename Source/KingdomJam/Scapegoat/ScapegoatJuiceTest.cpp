#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatJuiceTest, "Scapegoat.Juice",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseJuice final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseJuice(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("SG09 timed out in step %d"), static_cast<int32>(Step)));
				return true;
			}

			AScapegoatFullGame* Mode = nullptr;
			APlayerController* Controller = nullptr;
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World())
				{
					Mode = Context.World()->GetAuthGameMode<AScapegoatFullGame>();
					Controller = Context.World()->GetFirstPlayerController();
					break;
				}
			}
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing())
			{
				return false;
			}
			const double Now = Mode->GetWorld()->GetTimeSeconds();
			if (Step == EStep::Reset)
			{
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Advance(EStep::Begin, Now);
				return false;
			}
			if (PreviousMode.Get() == Mode)
			{
				return false;
			}

			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			UCharacterMovementComponent& Movement = *Goat->GetCharacterMovement();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const int32 Bleats = Audio.GetEffectCount(EScapegoatCue::GoatBleat);
			const int32 BondEffects = Audio.GetEffectCount(EScapegoatCue::BondTransfer);
			const int32 Quips = Audio.GetVoiceCount(EScapegoatCue::Headbutted) + Audio.GetVoiceCount(EScapegoatCue::Insult);
			const double Age = Now - StepAt;
			switch (Step)
			{
			case EStep::Begin:
				if (Now > 0.3 && Movement.IsMovingOnGround())
				{
					WalkSpeed = Movement.MaxWalkSpeed;
					WalkAcceleration = Movement.MaxAcceleration;
					WalkBraking = Movement.BrakingDecelerationWalking;
					JumpSpeed = Movement.JumpZVelocity;
					Controller->SetControlRotation(FRotator(0.f, 90.f, 0.f));
					Tap(*Controller, EKeys::Q);
					Key(*Controller, EKeys::LeftShift);
					Key(*Controller, EKeys::W);
					Advance(EStep::Accelerate, Now);
				}
				break;
			case EStep::Accelerate:
				if (Age > 0.09 && !bTappedDuringCooldown)
				{
					SpeedAtTenth = Goat->GetVelocity().Y;
					Tap(*Controller, EKeys::Q);
					bTappedDuringCooldown = true;
				}
				if (Age > 0.42)
				{
					Test.TestEqual(TEXT("Q dispatches one existing bleat across two presses in its cooldown"), Bleats, 1);
					Test.TestTrue(TEXT("Sprint accelerates from rest and reaches 760 cm/s"), SpeedAtTenth > 180.0
						&& SpeedAtTenth < 600.0 && FMath::IsNearlyEqual(Goat->GetVelocity().Y, 760.0, 10.0));
					Test.AddInfo(FString::Printf(TEXT("Sprint %.0f cm/s at 0.10s, %.0f cm/s at 0.43s"),
						SpeedAtTenth, Goat->GetVelocity().Y));
					Controller->SetControlRotation(FRotator::ZeroRotator);
					Advance(EStep::Turn, Now);
				}
				break;
			case EStep::Turn:
				if (Age > 0.34)
				{
					Test.TestTrue(TEXT("Sprint follows a 90 degree aim change under held movement"),
						Goat->GetVelocity().X > 650.0 && FMath::Abs(Goat->GetVelocity().Y) < 225.0);
					Test.AddInfo(FString::Printf(TEXT("Sprinting 0.35s after a 90 degree turn, velocity %s"),
						*Goat->GetVelocity().ToCompactString()));
					Key(*Controller, EKeys::W, IE_Released);
					Advance(EStep::Brake, Now);
				}
				break;
			case EStep::Brake:
				if (Age > 0.29)
				{
					Test.TestTrue(TEXT("Releasing movement stops the sprint promptly"), Goat->GetVelocity().Size2D() < 30.0);
					Key(*Controller, EKeys::LeftShift, IE_Released);
					Advance(EStep::WalkRestored, Now);
				}
				break;
			case EStep::WalkRestored:
				Test.TestTrue(TEXT("Shift release restores existing movement and braking values"),
					Movement.MaxWalkSpeed == WalkSpeed && Movement.MaxAcceleration == WalkAcceleration
					&& Movement.BrakingDecelerationWalking == WalkBraking);
				Key(*Controller, EKeys::LeftShift);
				Key(*Controller, EKeys::SpaceBar);
				Advance(EStep::SprintJump, Now);
				break;
			case EStep::SprintJump:
				if (Age > 0.10)
				{
					Test.TestTrue(TEXT("The existing Space jump works while sprint is held"),
						Movement.IsFalling() && Goat->GetVelocity().Z > 200.0 && Movement.JumpZVelocity == JumpSpeed);
					Key(*Controller, EKeys::SpaceBar, IE_Released);
					Advance(EStep::Stand, Now);
				}
				break;
			case EStep::Stand:
				if (Age > 0.6 && Movement.IsMovingOnGround())
				{
					Tap(*Controller, EKeys::Q);
					PlaceHeadbuttFixture(*Goat, King, *Controller, 160.f);
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::MeasureStand, Now);
				}
				break;
			case EStep::MeasureStand:
				if (Age > 0.17)
				{
					StandDistance = King.GetActorLocation().Y - KingStartY;
					Test.TestTrue(TEXT("Standing with Shift held still produces a useful ordinary hit"),
						StandDistance > 50.0 && King.IsStaggerResistant() && !Mode->WasLastImpactStrong());
					Test.TestEqual(TEXT("Bleat is available again after its cooldown"), Bleats, 2);
					Advance(EStep::RunUp, Now);
				}
				break;
			case EStep::RunUp:
				if (!King.IsStaggerResistant() && Movement.IsMovingOnGround())
				{
					PlaceHeadbuttFixture(*Goat, King, *Controller, 405.f);
					Key(*Controller, EKeys::W);
					Advance(EStep::Strike, Now);
				}
				break;
			case EStep::Strike:
				if (FVector::Dist2D(Goat->GetActorLocation(), King.GetActorLocation()) < 170.0)
				{
					RunSpeed = Goat->GetVelocity().Y;
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::MeasureRun, Now);
				}
				break;
			case EStep::MeasureRun:
				if (Age > 0.17)
				{
					const double RunDistance = King.GetActorLocation().Y - KingStartY;
					Test.TestTrue(TEXT("Forward sprint creates a distinctly stronger physical hit"),
						RunSpeed > 700.0 && Mode->WasLastImpactStrong() && RunDistance > 1.25 * StandDistance);
					Test.TestEqual(TEXT("Two successful headbutts have no bond audio or damage"), BondEffects, 0);
					Test.TestEqual(TEXT("Headbutts never cost goat health"), Goat->GetScapegoatHealth(), 100.f);
					const double KingLean = King.GetPresentationRoot()->GetRelativeRotation().GetManhattanDistance(FRotator::ZeroRotator);
					Test.TestTrue(TEXT("A strong hit tilts just the king's visuals"), KingLean > 8.0 && HasUprightCapsule(King));
					Test.TestEqual(TEXT("The king does not speak on the first two practice hits"), Quips, 0);
					Test.AddInfo(FString::Printf(TEXT("King visual tilt %.0f degrees with upright collision"), KingLean));
					Capture(TEXT("SG11-KingHit.png"));
					Test.AddInfo(FString::Printf(TEXT("King displacement after 0.18s, standing %.0f cm and %.0f cm/s run %.0f cm"),
						StandDistance, RunSpeed, RunDistance));
					Key(*Controller, EKeys::W, IE_Released);
					Advance(EStep::BackUp, Now);
				}
				break;
			case EStep::BackUp:
				if (!King.IsStaggerResistant() && Movement.IsMovingOnGround())
				{
					Test.TestTrue(TEXT("The king's visual pose returns to rest"),
						King.GetPresentationRoot()->GetRelativeRotation().IsNearlyZero(0.5));
					PlaceHeadbuttFixture(*Goat, King, *Controller, 99.f);
					Key(*Controller, EKeys::S);
					Advance(EStep::BackwardsStrike, Now);
				}
				break;
			case EStep::BackwardsStrike:
				if (Age > 0.24)
				{
					Test.TestTrue(TEXT("Backward trial reaches high speed"), Goat->GetVelocity().Y < -650.f);
					Tap(*Controller, EKeys::LeftMouseButton);
					Key(*Controller, EKeys::S, IE_Released);
					Key(*Controller, EKeys::LeftShift, IE_Released);
					Advance(EStep::MeasureBackwards, Now);
				}
				break;
			case EStep::MeasureBackwards:
				if (Age > 0.17)
				{
					const double BackwardsDistance = King.GetActorLocation().Y - KingStartY;
					Test.TestTrue(TEXT("Backward speed earns only the standing shove"),
						King.IsStaggerResistant() && !Mode->WasLastImpactStrong()
						&& FMath::IsNearlyEqual(BackwardsDistance, StandDistance, 12.0) && BondEffects == 0);
					Test.AddInfo(FString::Printf(TEXT("King displacement on a backward strike %.0f cm"), BackwardsDistance));
					Test.TestEqual(TEXT("The third practice hit earns one contextual quip"), Quips, 1);
					Advance(EStep::RepeatHits, Now);
				}
				break;
			case EStep::RepeatHits:
				if (Mode->CanHeadbutt())
				{
					if (FollowUps < 3)
					{
						PlaceHeadbuttFixture(*Goat, King, *Controller, 155.f);
						Tap(*Controller, EKeys::LeftMouseButton);
						++FollowUps;
						break;
					}
					Test.TestEqual(TEXT("Rapid follow-ups keep the shared quip cooldown"), Quips, 1);
					LungeStartX = 0.0;
					PlaceCharacter(*Goat, FVector(LungeStartX, -762.f, 92.f));
					Controller->SetControlRotation(FRotator::ZeroRotator);
					InitialHeadbutts = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::FreeLunge, Now);
				}
				break;
			case EStep::FreeLunge:
				if (Age > 0.045)
				{
					const double Moved = Goat->GetActorLocation().X - LungeStartX;
					Test.TestTrue(TEXT("An open-ground LMB press lunges forward with no held movement"),
						FMath::IsNearlyEqual(Moved, 52.0, 2.0) && FMath::Abs(Controller->GetControlRotation().Yaw) < 0.1);
					Test.TestEqual(TEXT("The empty lunge causes no impact cue"), Audio.GetEffectCount(EScapegoatCue::Headbutt), InitialHeadbutts);
					Test.AddInfo(FString::Printf(TEXT("Open-ground lunge traveled %.0f cm"), Moved));
					Advance(EStep::WallSetup, Now);
				}
				break;
			case EStep::WallSetup:
				if (Mode->CanHeadbutt())
				{
					LungeStartX = 1146.0;
					PlaceCharacter(*Goat, FVector(LungeStartX, -450.f, 92.f));
					PlaceCharacter(King, FVector(1300.f, -450.f, 91.f));
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::WallLunge, Now);
				}
				break;
			case EStep::WallLunge:
				if (Age > 0.055)
				{
					const double Moved = Goat->GetActorLocation().X - LungeStartX;
					const double LeadingEdge = Goat->GetActorLocation().X + Goat->GetCapsuleComponent()->GetScaledCapsuleRadius();
					Test.TestTrue(TEXT("The courtyard wall stops the lunging capsule"),
						Moved > 10.0 && Moved < 25.0 && LeadingEdge <= 1200.1);
					Test.TestTrue(TEXT("The king's capsule stays clear of the outside face of the wall"),
						FMath::IsNearlyEqual(King.GetActorLocation().X, 1300.0, 1.0));
					Test.TestTrue(TEXT("The wall also blocks any hit or damage to the king"),
						BondEffects == 0 && Audio.GetEffectCount(EScapegoatCue::Headbutt) == InitialHeadbutts);
					Test.AddInfo(FString::Printf(TEXT("Wall-limited lunge traveled %.0f cm; capsule stayed inside the boundary"), Moved));
					PlaceCharacter(King, FVector(0.f, 500.f, 92.f));
					Advance(EStep::GuardRunUp, Now);
				}
				break;
			case EStep::GuardRunUp:
				if (Mode->CanHeadbutt())
				{
					const FVector GuardHere = Mode->GetGuard()->GetActorLocation();
					PlaceCharacter(*Goat, FVector(GuardHere.X, GuardHere.Y - 405.f, 92.f));
					Controller->SetControlRotation(FRotator(0.f, 90.f, 0.f));
					Key(*Controller, EKeys::LeftShift);
					Key(*Controller, EKeys::W);
					InitialHeadbutts = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Advance(EStep::GuardHit, Now);
				}
				break;
			case EStep::GuardHit:
				if (FVector::Dist2D(Goat->GetActorLocation(), Mode->GetGuard()->GetActorLocation()) < 165.0)
				{
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::GuardLean, Now);
				}
				break;
			case EStep::GuardLean:
				if (Age > 0.11)
				{
					const ACharacter& Guard = *Mode->GetGuard();
					const USceneComponent* Armor = Guard.FindComponentByTag<USceneComponent>(TEXT("ScapegoatImpactVisual"));
					const double Lean = Armor ? Armor->GetRelativeRotation().GetManhattanDistance(FRotator::ZeroRotator) : 0.0;
					Test.TestTrue(TEXT("A strong off-duty guard hit visibly leans the armor with upright collision"),
						Lean > 7.0 && HasUprightCapsule(Guard) && Mode->WasLastImpactStrong());
					Test.TestEqual(TEXT("A successful guard strike plays one headbutt cue"),
						Audio.GetEffectCount(EScapegoatCue::Headbutt), InitialHeadbutts + 1);
					Test.AddInfo(FString::Printf(TEXT("Guard visual tilt %.0f degrees with upright collision"), Lean));
					Key(*Controller, EKeys::W, IE_Released);
					Key(*Controller, EKeys::LeftShift, IE_Released);
					Advance(EStep::GuardRest, Now);
				}
				break;
			case EStep::GuardRest:
				if (Age > 0.28)
				{
					const USceneComponent* Armor = Mode->GetGuard()->FindComponentByTag<USceneComponent>(TEXT("ScapegoatImpactVisual"));
					Test.TestTrue(TEXT("Guard armor smoothly returns to the authored pose"),
						Armor && Armor->GetRelativeRotation().IsNearlyZero(0.5));
					Advance(EStep::SetCorner, Now);
				}
				break;
			case EStep::SetCorner:
				if (Mode->GetPhase() == ECourtyardPhase::Guard)
				{
					const FVector KingPosition = King.GetActorLocation();
					King.SetActorLocation(FVector(-1090.f, -1070.f, KingPosition.Z), false, nullptr, ETeleportType::TeleportPhysics);
					King.GetCharacterMovement()->StopMovementImmediately();
					GuardStart = Mode->GetGuard()->GetActorLocation();
					InitialHeadbutts = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Advance(EStep::CornerPressure, Now);
				}
				break;
			case EStep::CornerPressure:
				if (Mode->IsGuardWindingUp(*Mode->GetGuard()) || Age > 12.0)
				{
					const double StationDistance = FVector::Dist2D(King.GetActorLocation(), Mode->GetHazardLocation());
					const double GuardTravel = FVector::Dist2D(GuardStart, Mode->GetGuard()->GetActorLocation());
					const int32 Hits = Audio.GetEffectCount(EScapegoatCue::Headbutt) - InitialHeadbutts;
					Test.TestTrue(TEXT("Repeated corner shoves land while maintaining zero bond damage"),
						Hits >= 4 && Goat->GetScapegoatHealth() == 100.f && BondEffects == 0);
					Test.TestTrue(TEXT("Guard pursues and starts a spatially valid warning far from the original station"),
						Mode->IsGuardWindingUp(*Mode->GetGuard()) && StationDistance > 450.0 && GuardTravel > 400.0
						&& FVector::Dist2D(Mode->GetGuard()->GetActorLocation(), King.GetActorLocation()) <= 238.f
						&& King.GetStateTimeRemaining() > 1.75f);
					Test.AddInfo(FString::Printf(TEXT("Corner pressure: %d attempts, %d impacts, guard traveled %.0f cm, warning %.0f cm from station"),
						CornerAttempts, Hits, GuardTravel, StationDistance));
					Advance(EStep::CornerStrike, Now);
				}
				else if (Mode->CanHeadbutt())
				{
					PressKingAgainstBoundary(*Goat, King, *Controller);
				}
				break;
			case EStep::CornerStrike:
				if (BondEffects && BondAfterWarning == 0.0)
				{
					BondAfterWarning = Age;
				}
				if ((BondEffects && Age - BondAfterWarning >= 0.28) || Age > 2.60)
				{
					Test.TestTrue(TEXT("A pursued guard still uses a full warning and one valid strike"),
						BondAfterWarning > 1.75 && BondEffects == 1 && Goat->GetScapegoatHealth() == 89.f);
					Test.AddInfo(FString::Printf(TEXT("Guard strike after %.2fs of warning, goat HP %.0f, %d bond cues"),
						BondAfterWarning, Goat->GetScapegoatHealth(), BondEffects));
					float Progress = 0.f;
					FLinearColor BondColor;
					Test.TestTrue(TEXT("One bond event drives the visual with the same damage amount"),
						Mode->GetBondVisual(Progress, BondColor) && Mode->GetLastBondDamage() == 11.f);
					if (bPolishCapture)
					{
						Controller->SetControlRotation((King.GetActorLocation() - Goat->GetActorLocation()).Rotation());
						Capture(TEXT("SG11-Bond.png"));
					}
					Advance(EStep::RoundPressure, Now);
				}
				break;
			case EStep::RoundPressure:
				if (bPolishCapture)
				{
					return Age > 0.15;
				}
				if (Mode->GetRoundState() != EScapegoatRound::Playing)
				{
					const int32 Hits = Audio.GetEffectCount(EScapegoatCue::Headbutt) - InitialHeadbutts;
					const bool bSurvived = Mode->GetRoundState() == EScapegoatRound::Victory;
					Test.TestTrue(TEXT("Sustained king pressure allows legal encounters and a resolved round"),
						CornerAttempts >= 60 && Hits >= 40 && BondEffects >= 2 && bRecoveredUnderPressure
						&& (bSurvived ? Mode->GetTimeRemaining() == 0.f : Goat->GetScapegoatHealth() == 0.f));
					Test.AddInfo(FString::Printf(TEXT("Sustained king pressure: %s at %.2fs, %d attempts, %d impacts, %d bond transfers, %.0f HP"),
						bSurvived ? TEXT("victory") : TEXT("defeat"), 180.f - Mode->GetTimeRemaining(),
						CornerAttempts, Hits, BondEffects, Goat->GetScapegoatHealth()));
					return true;
				}
				bRecoveredUnderPressure |= King.GetDemonstrationState() == EScapegoatKingState::Recover;
				if (Mode->CanHeadbutt() && King.GetActorEnableCollision()
					&& Mode->GetFinaleStage() != EScapegoatFinaleStage::Boarding)
				{
					PressKingAgainstBoundary(*Goat, King, *Controller);
				}
				break;
			default:
				break;
			}
			return false;
		}

	private:
		enum class EStep : uint8
		{
			Reset, Begin, Accelerate, Turn, Brake, WalkRestored, SprintJump, Stand, MeasureStand,
			RunUp, Strike, MeasureRun, BackUp, BackwardsStrike, MeasureBackwards, RepeatHits, FreeLunge, WallSetup, WallLunge,
			GuardRunUp, GuardHit, GuardLean, GuardRest, SetCorner, CornerPressure, CornerStrike, RoundPressure
		};

		void Advance(EStep Next, double Now)
		{
			Step = Next;
			StepAt = Now;
		}

		static void Key(APlayerController& Controller, const FKey& Input, EInputEvent Event = IE_Pressed)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Input, Event,
				Event == IE_Released ? 0.f : 1.f, false, FPlatformTime::Cycles64()));
		}

		static void Tap(APlayerController& Controller, const FKey& Input)
		{
			Key(Controller, Input);
			Key(Controller, Input, IE_Released);
		}

		void Capture(const TCHAR* Filename) const
		{
			if (bPolishCapture)
			{
				FScreenshotRequest::RequestScreenshot(Filename, true, false);
			}
		}

		static void PlaceCharacter(ACharacter& Character, const FVector& Position)
		{
			Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
		}

		static bool HasUprightCapsule(const ACharacter& Character)
		{
			const FRotator Rotation = Character.GetCapsuleComponent()->GetComponentRotation();
			return FMath::Abs(Rotation.Pitch) < 0.1 && FMath::Abs(Rotation.Roll) < 0.1;
		}

		void PlaceHeadbuttFixture(AKingdomJamCharacter& Goat, AScapegoatKing& King, APlayerController& Controller, float Gap)
		{
			KingStartY = 500.0;
			King.SetActorLocation(FVector(0.f, KingStartY, King.GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			Goat.SetActorLocation(FVector(0.f, KingStartY - Gap, Goat.GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			King.GetCharacterMovement()->StopMovementImmediately();
			Goat.GetCharacterMovement()->StopMovementImmediately();
			Controller.SetControlRotation(FRotator(0.f, 90.f, 0.f));
		}

		void PressKingAgainstBoundary(AKingdomJamCharacter& Goat, const AScapegoatKing& King, APlayerController& Controller)
		{
			const FVector KingLocation = King.GetActorLocation();
			FVector Inward = (-KingLocation).GetSafeNormal2D();
			if (Inward.IsNearlyZero())
			{
				Inward = FVector::ForwardVector;
			}
			FVector StrikePosition = KingLocation + Inward * 154.f;
			StrikePosition.Z = Goat.GetActorLocation().Z;
			Goat.SetActorLocation(StrikePosition, false, nullptr, ETeleportType::TeleportPhysics);
			Goat.GetCharacterMovement()->StopMovementImmediately();
			Controller.SetControlRotation((-Inward).Rotation());
			Tap(Controller, EKeys::LeftMouseButton);
			++CornerAttempts;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 180.0;
		const bool bPolishCapture = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCapturePolish"));
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		EStep Step = EStep::Reset;
		double StepAt = 0.0;
		float WalkSpeed = 0.f;
		float WalkAcceleration = 0.f;
		float WalkBraking = 0.f;
		float JumpSpeed = 0.f;
		double SpeedAtTenth = 0.0;
		double KingStartY = 0.0;
		double StandDistance = 0.0;
		double RunSpeed = 0.0;
		double LungeStartX = 0.0;
		double BondAfterWarning = 0.0;
		FVector GuardStart = FVector::ZeroVector;
		int32 CornerAttempts = 0;
		int32 InitialHeadbutts = 0;
		int32 FollowUps = 0;
		bool bTappedDuringCooldown = false;
		bool bRecoveredUnderPressure = false;
	};
}

bool FScapegoatJuiceTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FExerciseJuice(*this));
	return true;
}

#endif
