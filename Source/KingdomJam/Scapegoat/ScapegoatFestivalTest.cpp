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
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatFestivalTest, "Scapegoat.Festival",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseFestival final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseFestival(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Festival timed out in step %d"), static_cast<int32>(Step)));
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
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing())
			{
				return false;
			}
			if (Step == EStep::Reset)
			{
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::Opening;
				return false;
			}
			if (PreviousMode.Get() == Mode)
			{
				return false;
			}

			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Elapsed = 180.0 - Mode->GetTimeRemaining();
			AStaticMeshActor* Opening = Find(*World, TEXT("ScapegoatFestivalPlaceholder"), TEXT("Day01"));
			AStaticMeshActor* Duel = Find(*World, TEXT("ScapegoatFestivalPlaceholder"), TEXT("Day02"));
			AStaticMeshActor* Fire = Find(*World, TEXT("ScapegoatFestivalPlaceholder"), TEXT("Day03"));
			AActor* Child = FindChild(*World);
			AStaticMeshActor* Persistent = Find(*World, TEXT("Persistent"));
			AStaticMeshActor* Conflict = Find(*World, TEXT("ScapegoatFestivalConflict"));
			if (!Opening || !Duel || !Fire || !Child || !Persistent || !Conflict)
			{
				Test.AddError(TEXT("Missing festival placeholders. Launch with -ScapegoatTestFestival."));
				return true;
			}

			switch (Step)
			{
			case EStep::Opening:
				if (Elapsed < 0.3)
				{
					break;
				}
				SafeGoat = Goat->GetActorLocation();
				SafeKing = King.GetActorLocation();
				CrateHome = Duel->GetActorLocation();
				Test.TestTrue(TEXT("Day 1 has its title and static collision with no simulation"),
					Mode->GetFestivalDay() == 1 && Mode->GetFestivalEventTitle().ToString() == TEXT("Opening Ceremony")
					&& Mode->GetFestivalTransitionRemaining() > 0.f && HasCollision(*World, *Opening)
					&& !Opening->GetStaticMeshComponent()->IsSimulatingPhysics());
				Test.TestTrue(TEXT("Inactive props and managed child actors are hidden and nonparticipating"),
					IsInactive(*Mode, *Duel) && IsInactive(*Mode, *Fire) && IsInactive(*Mode, *Child)
					&& !HasCollision(*World, *Duel) && Child->GetParentActor() == Fire);
				Test.TestTrue(TEXT("Persistent and conflicting actors preserve authored collision"),
					HasCollision(*World, *Persistent) && HasCollision(*World, *Conflict));
				CheckFloorAndWall(*World);
				UGameplayStatics::ApplyDamage(&King, 35.f, nullptr, Persistent, nullptr);
				Test.TestTrue(TEXT("Goat exposes 65 percent health and Bruised condition"),
					FMath::IsNearlyEqual(Mode->GetHealthFraction(), 0.65f)
					&& Mode->GetGoatCondition() == EScapegoatGoatCondition::Bruised);
				Test.TestTrue(TEXT("The opening bell and damage gasp preserve the intro and queued damage line"),
					Audio.GetEffectCount(EScapegoatCue::FestivalBell) == 1 && Audio.GetEffectCount(EScapegoatCue::CrowdGasp) == 1
					&& Audio.GetActiveVoice() == EScapegoatCue::Intro && Audio.GetPendingVoice() == EScapegoatCue::Damage
					&& Audio.IsOpeningFanfarePending() && Audio.GetEffectCount(EScapegoatCue::RoyalFanfare) == 0);
				Tap(*Controller, EKeys::Q);
				Step = EStep::BleatCooldown;
				break;
			case EStep::BleatCooldown:
				if (Elapsed > 0.55)
				{
					Test.TestEqual(TEXT("A recent bond injury gives the first contextual Q one angry bleat"),
						Audio.GetEffectCount(EScapegoatCue::GoatAngry), 1);
					Tap(*Controller, EKeys::Q);
					Step = EStep::StageOverlap;
				}
				break;
			case EStep::StageOverlap:
				if (Elapsed > 19.6)
				{
					Test.TestTrue(TEXT("The second Q respects the shared cooldown and the fanfare plays once"),
						Audio.GetEffectCount(EScapegoatCue::GoatAngry) == 1 && Audio.GetEffectCount(EScapegoatCue::GoatBleat) == 0
						&& Audio.GetEffectCount(EScapegoatCue::RoyalFanfare) == 1 && !Audio.IsOpeningFanfarePending());
					MoveToFootprint(*Goat, CrateHome);
					Step = EStep::PlayerOverlap;
				}
				break;
			case EStep::PlayerOverlap:
				if (Mode->GetFestivalDay() == 2 && Elapsed > 20.25)
				{
					Test.TestTrue(TEXT("The Day 2 prop waits for the goat to clear and Day 1 is off"),
						IsInactive(*Mode, *Duel) && IsInactive(*Mode, *Opening) && !HasCollision(*World, *Opening));
					Test.TestEqual(TEXT("Day 2 preserves exactly 65 HP"), Goat->GetScapegoatHealth(), 65.f);
					MoveToFootprint(King, CrateHome);
					King.GetCharacterMovement()->DisableMovement();
					MoveToFootprint(*Goat, SafeGoat);
					Step = EStep::KingOverlap;
				}
				break;
			case EStep::KingOverlap:
				if (Elapsed > 20.55)
				{
					Test.TestTrue(TEXT("The same prop stays inactive while the king occupies the footprint"),
						IsInactive(*Mode, *Duel) && !HasCollision(*World, *Duel));
					MoveToFootprint(King, SafeKing);
					Step = EStep::Duel;
				}
				break;
			case EStep::Duel:
				if (Elapsed > 21.05)
				{
					UStaticMeshComponent* Body = Duel->GetStaticMeshComponent();
					Test.TestTrue(TEXT("A clear set restores scene visibility, collision and authored simulation"),
						Mode->IsFestivalActorActive(Duel) && !Duel->IsHidden() && !Body->bHiddenInGame
						&& Duel->GetActorEnableCollision() && HasCollision(*World, *Duel) && Body->IsSimulatingPhysics());
					UGameplayStatics::ApplyDamage(&King, 33.f, nullptr, Persistent, nullptr);
					Test.TestTrue(TEXT("Goat exposes 32 percent health and Critical condition"),
						FMath::IsNearlyEqual(Mode->GetHealthFraction(), 0.32f)
						&& Mode->GetGoatCondition() == EScapegoatGoatCondition::Critical);
					Duel->SetActorLocation(CrateHome + FVector(100.f, -80.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
					Body->SetPhysicsLinearVelocity(FVector(60.f, 35.f, 0.f));
					Step = EStep::TrialByFire;
				}
				break;
			case EStep::TrialByFire:
				if (Mode->GetFestivalDay() == 3 && Elapsed > 55.28)
				{
					UStaticMeshComponent* OldBody = Duel->GetStaticMeshComponent();
					Test.TestTrue(TEXT("The old physics prop resets to its transform with collision off and no velocities"),
						IsInactive(*Mode, *Duel) && Duel->GetActorLocation().Equals(CrateHome, 2.f)
						&& OldBody->GetPhysicsLinearVelocity().IsNearlyZero() && OldBody->GetPhysicsAngularVelocityInRadians().IsNearlyZero());
					Test.TestTrue(TEXT("The Day 3 parent restores authored collision"),
						HasCollision(*World, *Fire) && Fire->GetStaticMeshComponent()->GetCollisionProfileName() == TEXT("BlockAll"));
					Test.TestTrue(TEXT("The tagged child activates and remains attached to its Day 3 parent"),
						Mode->IsFestivalActorActive(Child) && !Child->IsHidden() && Child->GetParentActor() == Fire);
					Test.TestTrue(TEXT("The child component restores its authored tick"),
						Child->FindComponentByClass<UStaticMeshComponent>()->IsComponentTickEnabled());
					Test.TestEqual(TEXT("The tagged child keeps its authored NoCollision"),
						Child->FindComponentByClass<UStaticMeshComponent>()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
					Test.AddInfo(FString::Printf(TEXT("Day 3 parent at %s and child at %s"),
						*Fire->GetActorLocation().ToCompactString(), *Child->GetActorLocation().ToCompactString()));
					Test.TestTrue(TEXT("Health and protected actors persist through Day 3"),
						Goat->GetScapegoatHealth() == 32.f && HasCollision(*World, *Persistent) && HasCollision(*World, *Conflict));
					CheckFloorAndWall(*World);
					Test.TestTrue(TEXT("Restart input is sent during the Day 3 transition"), Mode->GetFestivalTransitionRemaining() > 0.8f);
					if (FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCaptureFestival")))
					{
						FScreenshotRequest::RequestScreenshot(TEXT("SG10-TrialByFire.png"), true, false);
					}
					Step = EStep::Restart;
				}
				break;
			case EStep::Restart:
				if (Elapsed > 55.5)
				{
					PreviousMode = Mode;
					Mode->RestartRound();
					Test.TestTrue(TEXT("Restart stops the departed day's live audio before travel"), Audio.IsStopped());
					Step = EStep::VerifyRestart;
				}
				break;
			case EStep::VerifyRestart:
			{
				Test.TestTrue(TEXT("A restart during a transition opens a fresh Day 1 with fresh audio and HP"),
					Mode->GetFestivalDay() == 1 && Elapsed < 1.f && Mode->GetHealthFraction() == 1.f
					&& Mode->GetGoatCondition() == EScapegoatGoatCondition::Healthy
					&& Mode->GetFestivalTransitionRemaining() > 0.f && Audio.GetEffectCount(EScapegoatCue::BondTransfer) == 0
					&& Audio.GetEffectCount(EScapegoatCue::FestivalBell) == 1 && Audio.GetEffectCount(EScapegoatCue::RoyalFanfare) == 0
					&& Audio.IsOpeningFanfarePending());
				Test.TestTrue(TEXT("Restart restores the festival group and physics state at its original placement"),
					HasCollision(*World, *Opening) && IsInactive(*Mode, *Duel) && IsInactive(*Mode, *Fire)
					&& IsInactive(*Mode, *Child) && Duel->GetActorLocation().Equals(CrateHome, 2.f));
				Test.AddInfo(TEXT("Day 2 collision was held until both characters cleared. Day 3 restart restored 100 HP and Day 1."));
				PreviousMode = Mode;
				Mode->RestartRound();
				Test.TestTrue(TEXT("Restart cancels the previous opening's pending fanfare before travel"),
					Audio.IsStopped() && Audio.GetEffectCount(EScapegoatCue::RoyalFanfare) == 0);
				Step = EStep::VerifyPendingCleanup;
				break;
			}
			case EStep::VerifyPendingCleanup:
				Test.TestTrue(TEXT("The replacement world starts its own opening audio"),
					Audio.GetEffectCount(EScapegoatCue::FestivalBell) == 1 && Audio.IsOpeningFanfarePending());
				return true;
			default:
				break;
			}
			return false;
		}

	private:
		enum class EStep : uint8
		{
			Reset, Opening, BleatCooldown, StageOverlap, PlayerOverlap, KingOverlap, Duel, TrialByFire, Restart, VerifyRestart,
			VerifyPendingCleanup
		};

		static AStaticMeshActor* Find(UWorld& World, FName Tag, FName AdditionalTag = NAME_None)
		{
			for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
			{
				if (It->ActorHasTag(Tag) && (AdditionalTag.IsNone() || It->ActorHasTag(AdditionalTag)))
				{
					return *It;
				}
			}
			return nullptr;
		}

		static AActor* FindChild(UWorld& World)
		{
			for (TActorIterator<AActor> It(&World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("ScapegoatFestivalChild")))
				{
					return *It;
				}
			}
			return nullptr;
		}

		static bool IsInactive(const AScapegoatFullGame& Mode, AActor& Prop)
		{
			const UStaticMeshComponent* Mesh = Prop.FindComponentByClass<UStaticMeshComponent>();
			return Mesh && !Mode.IsFestivalActorActive(&Prop) && Prop.IsHidden() && Mesh->bHiddenInGame && !Prop.GetActorEnableCollision()
				&& !Mesh->IsSimulatingPhysics() && !Prop.IsActorTickEnabled() && !Mesh->IsComponentTickEnabled();
		}

		static bool HasCollision(UWorld& World, const AActor& Actor)
		{
			FHitResult Hit;
			const FVector Position = Actor.GetActorLocation();
			const FCollisionObjectQueryParams Objects(ECC_TO_BITFIELD(ECC_WorldStatic) | ECC_TO_BITFIELD(ECC_PhysicsBody));
			return World.LineTraceSingleByObjectType(Hit, Position + FVector(0.f, 0.f, 170.f), Position, Objects) && Hit.GetActor() == &Actor;
		}

		void CheckFloorAndWall(UWorld& World)
		{
			FHitResult Floor;
			FHitResult Wall;
			const FCollisionObjectQueryParams Static(ECC_WorldStatic);
			World.LineTraceSingleByObjectType(Floor, FVector(0.f, 0.f, 150.f), FVector(0.f, 0.f, -30.f), Static);
			World.LineTraceSingleByObjectType(Wall, FVector(0.f, 0.f, 150.f), FVector(1400.f, 0.f, 150.f), Static);
			Test.TestTrue(TEXT("Permanent courtyard floor and boundary retain collision"),
				Floor.GetActor() && Floor.GetActor()->ActorHasTag(TEXT("CourtyardFloor"))
				&& Wall.GetActor() && Wall.GetActor()->ActorHasTag(TEXT("CourtyardBoundary")));
		}

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		}

		static void MoveToFootprint(ACharacter& Character, const FVector& Position)
		{
			Character.SetActorLocation(FVector(Position.X, Position.Y, Character.GetActorLocation().Z),
				false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 180.0;
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		EStep Step = EStep::Reset;
		FVector SafeGoat = FVector::ZeroVector;
		FVector SafeKing = FVector::ZeroVector;
		FVector CrateHome = FVector::ZeroVector;
	};
}

bool FScapegoatFestivalTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FExerciseFestival(*this));
	return true;
}

#endif
