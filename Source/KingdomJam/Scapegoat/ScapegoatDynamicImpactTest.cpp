#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"
#include "ScapegoatPlayground.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatDynamicImpactTest, "Scapegoat.DynamicImpact",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseDynamicImpact final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseDynamicImpact(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Dynamic impact timed out in step %d"), static_cast<int32>(Step)));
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
		enum class EStep { Setup, Focus, Down, Grace, Glance, Wall, WallResult, Chase, Prop, Relay, RelayResult, Reset };

		static void Place(ACharacter& Character, const FVector& Position)
		{
			Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
			Character.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}

		static void Aim(AKingdomJamCharacter& Goat, APlayerController& Controller, const FVector& Position, const FVector& Direction)
		{
			Place(Goat, FVector(Position.X, Position.Y, 92.f));
			Controller.SetControlRotation(Direction.Rotation());
			// Give the input handler identical approach velocity across otherwise different fixtures.
			Goat.GetCharacterMovement()->Velocity = Direction * 760.f;
		}

		static void PlaceProp(AStaticMeshActor& Prop, const FVector& Position, const FRotator& Rotation)
		{
			Prop.SetActorLocationAndRotation(Position, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			Prop.GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Prop.GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}

		void Restart(AScapegoatPlayground& Mode, APlayerController& Controller, EStep Next)
		{
			PreviousMode = &Mode;
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::R, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::R, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
			Step = Next;
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatPlayground* Mode = World.GetAuthGameMode<AScapegoatPlayground>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard() || !Mode->GetSecondGuard()
				|| Mode == PreviousMode.Get() || Mode->GetRoundState() == EScapegoatRound::Restarting)
			{
				return false;
			}
			if (!Test.TestTrue(TEXT("The dynamic playground uses Heavy"), Mode->UsesDynamicInteractions()
				&& FString(Mode->GetImpactPresetName()) == TEXT("Heavy")))
			{
				return true;
			}
			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			ACharacter& Guard = *const_cast<ACharacter*>(Mode->GetGuard());
			ACharacter& Second = *const_cast<ACharacter*>(Mode->GetSecondGuard());
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Now = World.GetTimeSeconds();
			const double Age = Now - StepAt;
			const double Elapsed = 30.0 - Mode->GetTimeRemaining();
			const FVector Forward(0.0, 1.0, 0.0);

			switch (Step)
			{
			case EStep::Setup:
				Restart(*Mode, *Controller, EStep::Focus);
				break;
			case EStep::Focus:
				if (Elapsed > 0.42)
				{
					Place(King, FVector(0.f, 415.f, 91.f));
					Place(Guard, FVector(62.f, 417.f, 90.f));
					Place(Second, FVector(-650.f, 110.f, 90.f));
					KingStart = King.GetActorLocation();
					KingRest = King.GetPresentationRoot()->GetRelativeTransform();
					Aim(*Goat, *Controller, KingStart - Forward * 147.f, Forward);
					Test.TestTrue(TEXT("A centered target wins over the adjacent guard"), Mode->GetHeadbuttFocus() == &King);
					Mode->TryHeadbutt();
					Test.TestTrue(TEXT("The single hit knocks down the king without hitting the guard beside him"),
						Mode->IsCharacterDown(King) && !Mode->IsCharacterBraced(Guard));
					StepAt = Now;
					Step = EStep::Down;
				}
				break;
			case EStep::Down:
				OpenRise = FMath::Max(OpenRise, King.GetActorLocation().Z - KingStart.Z);
				OpenTilt = FMath::Max(OpenTilt, FMath::RadiansToDegrees(
					King.GetPresentationRoot()->GetRelativeRotation().Quaternion().AngularDistance(KingRest.GetRotation())));
				if (Age > 0.66)
				{
					Test.TestTrue(TEXT("A centered closing hit moves and tilts the king with an upright collision root"),
						OpenRise > 8.f && OpenTilt > 65.f && FMath::Abs(King.GetActorRotation().Pitch) < 0.1);
					Test.AddInfo(FString::Printf(TEXT("SG20 open hit moved king %.0f cm with %.0f cm rise and %.0f degrees visual tilt"),
						FVector::Dist2D(KingStart, King.GetActorLocation()), OpenRise, OpenTilt));
					Aim(*Goat, *Controller, King.GetActorLocation() - Forward * 145.f, Forward);
					Mode->TryHeadbutt();
					Test.TestTrue(TEXT("A legal follow-up is absorbed during knockdown"),
						Mode->GetFeedback().Contains(TEXT("DOWN ALREADY")));
					Step = EStep::Grace;
				}
				break;
			case EStep::Grace:
				if (Age > 0.83 && !bCheckedGrace)
				{
					Test.TestTrue(TEXT("The follow-up never extends down time and the visual resets"),
						!Mode->IsCharacterDown(King) && Mode->IsCharacterBraced(King)
						&& King.GetPresentationRoot()->GetRelativeTransform().Equals(KingRest, 0.01));
					bCheckedGrace = true;
				}
				if (Age > 1.78)
				{
					Test.TestFalse(TEXT("The king returns to ordinary vulnerability"), Mode->IsCharacterBraced(King));
					Place(King, FVector(310.f, 500.f, 91.f));
					Aim(*Goat, *Controller, King.GetActorLocation() - Forward * 148.f, Forward);
					King.GetCharacterMovement()->Velocity = Forward * 360.f;
					Mode->TryHeadbutt();
					Test.TestTrue(TEXT("A target moving away absorbs the same sprint as a shove"),
						!Mode->IsCharacterDown(King) && Mode->GetFeedback().Contains(TEXT("CLEAN SHOVE")));
					StepAt = Now;
					Step = EStep::Glance;
				}
				break;
			case EStep::Glance:
				if (Age > 0.67)
				{
					Place(King, FVector(-355.f, 540.f, 91.f));
					Aim(*Goat, *Controller, King.GetActorLocation() - FVector(70.f, 145.f, 0.f), Forward);
					Test.TestTrue(TEXT("The edge target is visible to the aimed sweep"), Mode->GetHeadbuttFocus() == &King);
					Mode->TryHeadbutt();
					Test.TestTrue(TEXT("An off-axis sprint clips the target without toppling it"),
						!Mode->IsCharacterDown(King) && Mode->GetFeedback().Contains(TEXT("GLANCING BUMP")));
					StepAt = Now;
					Step = EStep::Wall;
				}
				break;
			case EStep::Wall:
				if (Age > 0.67)
				{
					Place(King, FVector(170.f, 1117.f, 91.f));
					KingStart = King.GetActorLocation();
					Aim(*Goat, *Controller, KingStart - Forward * 142.f, Forward);
					Mode->TryHeadbutt();
					Test.TestTrue(TEXT("Solid geometry checks a hard hit before the wall"),
						Mode->IsCharacterDown(King) && Mode->GetFeedback().Contains(TEXT("CHECKED BY COVER")));
					StepAt = Now;
					Step = EStep::WallResult;
				}
				break;
			case EStep::WallResult:
				if (Age > 0.67)
				{
					Test.TestTrue(TEXT("A checked hit does not launch through the wall or hurt the goat"),
						FVector::Dist2D(KingStart, King.GetActorLocation()) < 72.f && King.GetActorLocation().Z < 101.f
						&& Goat->GetScapegoatHealth() == 100.f && Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0);
					Place(King, FVector(170.f, 1290.f, 91.f));
					Aim(*Goat, *Controller, FVector(170.f, 1146.f, 92.f), Forward);
					const int32 HitsBeforeWall = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Test.TestNull(TEXT("The focus indicator ignores a character visible only through the wall"), Mode->GetHeadbuttFocus());
					Mode->TryHeadbutt();
					Test.TestEqual(TEXT("An occluded target causes no impact cue"), Audio.GetEffectCount(EScapegoatCue::Headbutt), HitsBeforeWall);
					Restart(*Mode, *Controller, EStep::Chase);
				}
				break;
			case EStep::Chase:
				if (Elapsed > 0.10)
				{
					if (!bSampledChase)
					{
						GuardStart = Guard.GetActorLocation();
						bSampledChase = true;
					}
					if (Mode->IsGuardWindingUp(Guard))
					{
						Test.TestTrue(TEXT("The guard follows the king before telegraphing"), FVector::Dist2D(GuardStart, Guard.GetActorLocation()) > 60.f);
						AStaticMeshActor* Table = Cast<AStaticMeshActor>(const_cast<AActor*>(Mode->GetPursuitCover()));
						AStaticMeshActor* Crate = Cast<AStaticMeshActor>(const_cast<AActor*>(Mode->GetCrateLead()));
						if (!Test.TestNotNull(TEXT("Pursuit table"), Table) || !Test.TestNotNull(TEXT("Playable crate"), Crate))
						{
							return true;
						}
						const FVector ToKing = King.GetActorLocation() - Guard.GetActorLocation();
						const FVector Midpoint = Guard.GetActorLocation() + ToKing * 0.5;
						const FVector TableHome = Table->GetActorLocation();
						const FRotator TableRotation = Table->GetActorRotation();
						PlaceProp(*Table, FVector(Midpoint.X, Midpoint.Y, 38.f), TableRotation);
						Test.TestTrue(TEXT("A real movable table obstructs a pursuing guard's strike"), Mode->IsGuardStrikeBlocked(Guard));
						PlaceProp(*Table, TableHome, TableRotation);

						const FVector ThroughGuard = ToKing.GetSafeNormal2D().RotateAngleAxis(90.f, FVector::UpVector);
						const FVector LaunchPoint = Guard.GetActorLocation() - ThroughGuard * 144.f;
						PlaceProp(*Crate, FVector(LaunchPoint.X, LaunchPoint.Y, 35.f), FRotator::ZeroRotator);
						Aim(*Goat, *Controller, LaunchPoint - ThroughGuard * 132.f, ThroughGuard);
						Test.TestTrue(TEXT("The aimed strike selects the crate"), Mode->GetHeadbuttFocus() == Crate);
						Mode->TryHeadbutt();
						StepAt = Now;
						Step = EStep::Prop;
					}
				}
				break;
			case EStep::Prop:
				if (Age > 0.40)
				{
					Test.TestTrue(TEXT("A headbutted prop takes a pursuing guard down and stops its windup"),
						Mode->IsCharacterDown(Guard) && !Mode->IsGuardWindingUp(Guard)
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0);
					Restart(*Mode, *Controller, EStep::Relay);
				}
				break;
			case EStep::Relay:
				if (Elapsed > 0.33)
				{
					Place(King, FVector(370.f, 690.f, 91.f));
					Place(Guard, FVector(370.f, 300.f, 90.f));
					Place(Second, FVector(370.f, 455.f, 90.f));
					SecondStart = Second.GetActorLocation();
					Aim(*Goat, *Controller, Guard.GetActorLocation() - Forward * 138.f, Forward);
					CuesBeforeRelay = Audio.GetEffectCount(EScapegoatCue::PropCrash);
					Mode->TryHeadbutt();
					StepAt = Now;
					Step = EStep::RelayResult;
				}
				break;
			case EStep::RelayResult:
				if (Age > 0.58)
				{
					const double Moved = FVector::Dist2D(SecondStart, Second.GetActorLocation());
					Test.TestTrue(TEXT("A moving guard causes one secondary contact without a ping-pong chain"),
						Moved > 45.f && Audio.GetEffectCount(EScapegoatCue::PropCrash) - CuesBeforeRelay == 1
						&& Mode->GetFeedback().Contains(TEXT("GUARD COLLISION")));
					Test.AddInfo(FString::Printf(TEXT("SG20 secondary guard moved %.0f cm before the sample"), Moved));
					const float OriginalHealth = Goat->GetScapegoatHealth();
					UGameplayStatics::ApplyDamage(&King, 13.f, Controller, Goat, nullptr);
					Test.TestEqual(TEXT("Player-instigated damage still cannot transfer"), Goat->GetScapegoatHealth(), OriginalHealth);
					UGameplayStatics::ApplyDamage(&King, 13.f, nullptr, nullptr, nullptr);
					Test.TestTrue(TEXT("One valid event still sends one bond transfer"),
						Goat->GetScapegoatHealth() == OriginalHealth - 13.f && Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 1);
					Restart(*Mode, *Controller, EStep::Reset);
				}
				break;
			case EStep::Reset:
				Test.TestTrue(TEXT("Restart restores Heavy dynamic play, health, and both guards"),
					Mode->UsesDynamicInteractions() && Mode->GetTimeRemaining() > 29.f && Goat->GetScapegoatHealth() == 100.f
					&& !Mode->IsCharacterBraced(King) && !Mode->IsCharacterBraced(Guard) && !Mode->IsCharacterBraced(Second));
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 55.0;
		EStep Step = EStep::Setup;
		TWeakObjectPtr<AScapegoatPlayground> PreviousMode;
		FVector KingStart = FVector::ZeroVector;
		FVector GuardStart = FVector::ZeroVector;
		FVector SecondStart = FVector::ZeroVector;
		FTransform KingRest;
		double StepAt = 0.0;
		double OpenRise = 0.0;
		double OpenTilt = 0.0;
		int32 CuesBeforeRelay = 0;
		bool bSampledChase = false;
		bool bCheckedGrace = false;
	};
}

bool FScapegoatDynamicImpactTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FExerciseDynamicImpact>(*this));
	return true;
}

#endif
