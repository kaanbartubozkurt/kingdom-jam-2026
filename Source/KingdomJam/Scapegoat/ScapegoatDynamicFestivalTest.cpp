#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatKing.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatDynamicFestivalTest, "Scapegoat.DynamicFestival",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ScapegoatDynamicFestivalFixtures
{
	const FVector AttackStart(-620, -570, 52);
	const FVector KingMark(-487, -570, 91);
	const FVector GuardMark(-490, -570, 90);

	void Place(ACharacter& Character, const FVector& Position)
	{
		Character.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
		Character.GetCharacterMovement()->StopMovementImmediately();
		Character.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}

	void Aim(AKingdomJamCharacter& Goat, APlayerController& Controller, const FVector& Position, const FVector& Direction)
	{
		Place(Goat, FVector(Position.X, Position.Y, 52));
		Controller.SetControlRotation(Direction.Rotation());
		Goat.SetActorRotation(Direction.Rotation());
		Goat.GetCharacterMovement()->Velocity = Direction * 760.f;
	}

	class FExerciseDynamicFestival final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseDynamicFestival(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Dynamic festival timed out at step %d"), static_cast<int32>(Step)));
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
		enum class EStep { Start, Focus, Down, Grace, Relative, RelativeResult, Pursuit, Prop, Relay, RelayResult, Reset };

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard() || Mode == OldRound.Get()
				|| Mode->GetRoundState() == EScapegoatRound::Restarting)
			{
				return false;
			}
			if (!Test.TestTrue(TEXT("The candidate loads both dynamic impacts and the SG-17 rules"),
				Mode->UsesDynamicInteractions() && Mode->UsesPlayerExperience() && Mode->IsFestivalSabotageEnabled()))
			{
				return true;
			}
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			ACharacter& Guard = *const_cast<ACharacter*>(Mode->GetGuard());
			const double Now = World.GetTimeSeconds();
			const double Age = Now - StruckAt;
			const int32 Hits = Audio.GetEffectCount(EScapegoatCue::Headbutt);
			switch (Step)
			{
			case EStep::Start:
				OldRound = Mode;
				Mode->RestartRound();
				Step = EStep::Focus;
				break;
			case EStep::Focus:
				if (Mode->GetDayElapsed() > .35)
				{
					Test.TestTrue(TEXT("Fresh dynamic festival starts during its 180-second Opening Ceremony"),
						Mode->GetFestivalDay() == 1 && Mode->GetTimeRemaining() > 176.f);
					const AActor* Toast = Mode->GetCeremonyTable();
					if (!Test.TestNotNull(TEXT("The opening still has the royal toast"), Toast))
					{
						return true;
					}
					Aim(*Goat, *Controller, Toast->GetActorLocation() - FVector(0, 125, 0), FVector::RightVector);
					Test.TestTrue(TEXT("The muzzle-height preview catches the low toast table"), Mode->GetHeadbuttFocus() == Toast);
					Place(King, KingMark);
					Place(Guard, GuardMark + FVector(12, 86, 0));
					Aim(*Goat, *Controller, AttackStart, FVector::ForwardVector);
					Test.TestTrue(TEXT("The goat previews the king with a guard beside him"), Mode->GetHeadbuttFocus() == &King);
					HitCount = Hits;
					Mode->TryHeadbutt();
					Test.TestEqual(TEXT("Pressing headbutt waits for contact"), Audio.GetEffectCount(EScapegoatCue::Headbutt), HitCount);
					StruckAt = Now;
					Step = EStep::Down;
				}
				break;
			case EStep::Down:
				if (Age > .22)
				{
					Test.TestTrue(TEXT("One confirmed horn contact downs only the aimed character"),
						Hits - HitCount == 1 && Mode->IsCharacterDown(King) && !Mode->IsCharacterBraced(Guard));
					Test.TestEqual(TEXT("The physical impact itself causes no bond damage"), Goat->GetScapegoatHealth(), 100.f);
					Step = EStep::Grace;
				}
				break;
			case EStep::Grace:
				if (Age > 1.0)
				{
					Test.TestTrue(TEXT("The king gets up into temporary bracing"),
						!Mode->IsCharacterDown(King) && Mode->IsCharacterBraced(King));
					Step = EStep::Relative;
				}
				break;
			case EStep::Relative:
				if (Age > 1.9)
				{
					Test.TestFalse(TEXT("Knockdown grace expires"), Mode->IsCharacterBraced(King));
					Place(King, KingMark);
					King.GetCharacterMovement()->GroundFriction = 0.f;
					King.GetCharacterMovement()->BrakingDecelerationWalking = 0.f;
					King.GetCharacterMovement()->Velocity = FVector(260, 0, 0);
					Aim(*Goat, *Controller, AttackStart, FVector::ForwardVector);
					HitCount = Hits;
					Mode->TryHeadbutt();
					StruckAt = Now;
					Step = EStep::RelativeResult;
				}
				break;
			case EStep::RelativeResult:
				if (Age > .22)
				{
					Test.TestTrue(TEXT("A target moving away takes one shove and stays upright"),
						Hits - HitCount == 1 && !Mode->IsCharacterDown(King) && Mode->GetFeedback().Contains(TEXT("SHOVE")));
					OldRound = Mode;
					Mode->RestartRound();
					Step = EStep::Pursuit;
				}
				break;
			case EStep::Pursuit:
				if (Mode->GetFestivalDay() == 2 && !bPursuitPositioned)
				{
					const FVector Station = Mode->GetHazardLocation();
					Place(King, FVector(Station.X, Station.Y, 91));
					Place(Guard, FVector(Station.X, Station.Y + 440.f, 90));
					GuardPost = Guard.GetActorLocation();
					GuardAcceleration = Guard.GetCharacterMovement()->MaxAcceleration;
					Guard.GetCharacterMovement()->MaxAcceleration = 0.f;
					bPursuitPositioned = true;
				}
				if (Mode->GetFestivalDay() == 2 && Mode->GetDayElapsed() >= 3.0)
				{
					Guard.GetCharacterMovement()->MaxAcceleration = GuardAcceleration;
				}
				if (Mode->GetFestivalDay() == 2 && Mode->IsGuardWindingUp(Guard))
				{
					Test.TestTrue(TEXT("The duel guard pursues the king before winding up"),
						FVector::Dist2D(GuardPost, Guard.GetActorLocation()) > 60.f);
					AStaticMeshActor* Crate = nullptr;
					for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
					{
						if (Actor->ActorHasTag(TEXT("ScapegoatProp")))
						{
							Crate = *Actor;
							break;
						}
					}
					if (!Test.TestNotNull(TEXT("The festival has a registered pursuit prop"), Crate))
					{
						return true;
					}
					// Keep the live windup, but use an open lane so nearby props cannot absorb the test hit.
					Place(Guard, GuardMark);
					Place(King, GuardMark + FVector(0, 115, 1));
					const FVector CrossStrike = FVector::ForwardVector;
					const FVector CrateStart = GuardMark - CrossStrike * 147.f;
					Crate->SetActorLocationAndRotation(FVector(CrateStart.X, CrateStart.Y, 35), FRotator::ZeroRotator,
						false, nullptr, ETeleportType::TeleportPhysics);
					Crate->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
					Crate->GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
					Aim(*Goat, *Controller, CrateStart - CrossStrike * 122.f, CrossStrike);
					Test.TestTrue(TEXT("Focus marks the physical prop in front of the guard"), Mode->GetHeadbuttFocus() == Crate);
					HitCount = Hits;
					Mode->TryHeadbutt();
					StruckAt = Now;
					Step = EStep::Prop;
				}
				break;
			case EStep::Prop:
				if (Age > .38)
				{
					Test.TestTrue(TEXT("A headbutted prop knocks down the pursuing guard and stops the strike"),
						Hits - HitCount == 1 && Mode->IsCharacterDown(Guard) && !Mode->IsGuardWindingUp(Guard)
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0);
					// Keep the encounter actors away from the damage stations until the normal Day 4 spawn.
					Place(King, FVector(750, -650, 91));
					Place(Guard, FVector(-850, 200, 90));
					King.GetCharacterMovement()->MaxAcceleration = 0.f;
					Guard.GetCharacterMovement()->MaxAcceleration = 0.f;
					Step = EStep::Relay;
				}
				break;
			case EStep::Relay:
				if (Mode->GetFestivalDay() == 4 && Mode->GetSecondGuard())
				{
					ACharacter& Receiver = *const_cast<ACharacter*>(Mode->GetSecondGuard());
					if (const AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(&Guard))
					{
						const AScapegoatGuard* Patrol = Cast<AScapegoatGuard>(&Receiver);
						Test.TestTrue(TEXT("Both festival guards use the rig and carry their own spear"),
							Skeletal->HasGuardPresentation() && Patrol && Patrol->HasGuardPresentation()
							&& !Skeletal->IsSpearLoose() && !Patrol->IsSpearLoose());
					}
					Place(Guard, GuardMark);
					Place(Receiver, GuardMark + FVector(155, 0, 0));
					Receiver.GetCharacterMovement()->MaxAcceleration = 0.f;
					ReceiverStart = Receiver.GetActorLocation();
					Aim(*Goat, *Controller, AttackStart, FVector::ForwardVector);
					PropCues = Audio.GetEffectCount(EScapegoatCue::PropCrash);
					Mode->TryHeadbutt();
					StruckAt = Now;
					Step = EStep::RelayResult;
				}
				break;
			case EStep::RelayResult:
				if (Age > .52)
				{
					Test.TestTrue(TEXT("A hit guard shoves the second guard once in Royal Chaos"),
						Mode->IsCharacterDown(Guard) && Audio.GetEffectCount(EScapegoatCue::PropCrash) - PropCues == 1
						&& FVector::Dist2D(Mode->GetSecondGuard()->GetActorLocation(), ReceiverStart) > 40.f);
					OldRound = Mode;
					Mode->RestartRound();
					Step = EStep::Reset;
				}
				break;
			case EStep::Reset:
				Test.TestTrue(TEXT("Restart keeps SG-21C with a clean opening and fresh recovery state"),
					Mode->GetFestivalDay() == 1 && Mode->GetTimeRemaining() > 179.f && Goat->GetScapegoatHealth() == 100.f
					&& !Mode->IsCharacterBraced(King) && !Mode->IsCharacterBraced(Guard) && !Mode->GetSecondGuard());
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 55.0;
		EStep Step = EStep::Start;
		TWeakObjectPtr<AScapegoatFullGame> OldRound;
		FVector GuardPost;
		FVector ReceiverStart;
		double StruckAt = 0.0;
		int32 HitCount = 0;
		int32 PropCues = 0;
		float GuardAcceleration = 0.f;
		bool bPursuitPositioned = false;
	};
}

bool FScapegoatDynamicFestivalTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<ScapegoatDynamicFestivalFixtures::FExerciseDynamicFestival>(*this));
	return true;
}

#endif
