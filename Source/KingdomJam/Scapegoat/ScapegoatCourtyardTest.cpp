#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatAudio.h"
#include "ScapegoatCourtyard.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatCourtyardTest, "Scapegoat.Courtyard",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FPlayCourtyard final : public IAutomationLatentCommand
	{
	public:
		explicit FPlayCourtyard(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Courtyard timed out at step %d"), static_cast<int32>(Step)));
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
			AScapegoatCourtyard* Mode = World ? World->GetAuthGameMode<AScapegoatCourtyard>() : nullptr;
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing())
			{
				return false;
			}
			const AScapegoatKing& King = *Mode->GetKing();
			const ECourtyardPhase Phase = Mode->GetPhase();
			const EScapegoatKingState State = King.GetDemonstrationState();
			const double Elapsed = 75.0 - Mode->GetTimeRemaining();
			const FVector Position = Goat->GetActorLocation();
			const ACharacter* Guard = Mode->GetGuard();
			const ACharacter* Patrol = Mode->GetSecondGuard();
			const UScapegoatAudio* Audio = Mode->FindComponentByClass<UScapegoatAudio>();

			switch (Step)
			{
			case EStep::Reset:
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::IdleStart;
				break;
			case EStep::IdleStart:
				if (PreviousMode.Get() != Mode)
				{
					CheckGeometry(*World, *Goat, King);
					Capture(TEXT("SG06-Courtyard.png"));
					PreviousMode = Mode;
					Step = EStep::Idle;
				}
				break;
			case EStep::Idle:
				IdlePhases.Add(Phase);
				if (Phase == ECourtyardPhase::Practice && Elapsed >= 9.7)
				{
					bSafePractice = Goat->GetScapegoatHealth() == 100.f;
				}
				if (Patrol)
				{
					if (!PatrolFirstLocation.IsSet())
					{
						PatrolFirstLocation = Patrol->GetActorLocation();
					}
					PatrolTravel = FMath::Max(PatrolTravel, FVector::Dist2D(*PatrolFirstLocation, Patrol->GetActorLocation()));
					bBothGuardsWoundUp |= Mode->IsGuardWindingUp(*Guard) && Mode->IsGuardWindingUp(*Patrol);
					if (Phase == ECourtyardPhase::Patrol && State == EScapegoatKingState::Telegraph && !bCapturedPatrol)
					{
						bCapturedPatrol = true;
						Capture(TEXT("SG06-Patrol.png"));
					}
				}
				if (Mode->GetRoundState() != EScapegoatRound::Playing)
				{
					Test.TestTrue(TEXT("Safe practice deals no damage"), bSafePractice);
					Test.TestEqual(TEXT("An idle round visits all five phases"), IdlePhases.Num(), 5);
					Test.TestTrue(TEXT("Inactivity loses during the finale"), Phase == ECourtyardPhase::Finale
						&& Mode->GetRoundState() == EScapegoatRound::Defeat && Elapsed > 55.f);
					Test.TestTrue(TEXT("Second guard patrols through the courtyard"), PatrolTravel > 500.f);
					Test.TestTrue(TEXT("Two guards can telegraph the same encounter"), bBothGuardsWoundUp);
					Test.AddInfo(FString::Printf(TEXT("Idle round ended at %.2fs; patrol traveled %.0f cm from its spawn"), Elapsed, PatrolTravel));
					Tap(*Controller, EKeys::R);
					Step = EStep::ActiveStart;
				}
				break;
			case EStep::ActiveStart:
				if (PreviousMode.Get() != Mode)
				{
					Test.TestTrue(TEXT("R restores the courtyard, first phase, and health"), Elapsed < 1.f
						&& Phase == ECourtyardPhase::Practice && Goat->GetScapegoatHealth() == 100.f && !Patrol);
					PracticeProp = FindPracticeProp(*World, Position);
					if (!Test.TestNotNull(TEXT("Practice crate after restart"), PracticeProp.Get()))
					{
						return true;
					}
					SpawnPosition = Position;
					CrateStart = PracticeProp->GetActorLocation();
					Step = EStep::Practice;
				}
				break;
			case EStep::Practice:
				if (WalkNear(*Controller, Position, CrateStart, 151.f))
				{
					Test.TestTrue(TEXT("Template movement reaches a practice prop from the actual spawn"),
						FVector::Dist2D(Position, SpawnPosition) > 130.f);
					Tap(*Controller, EKeys::LeftMouseButton);
					ActionAt = Elapsed;
					Step = EStep::VerifyCrate;
				}
				break;
			case EStep::VerifyCrate:
				if (Elapsed - ActionAt > 0.3)
				{
					const double Moved = FVector::Dist2D(CrateStart, PracticeProp->GetActorLocation());
					Test.TestTrue(TEXT("Actual headbutt moves a lightweight crate"), Moved > 30.f);
					Test.AddInfo(FString::Printf(TEXT("Crate moved %.0f cm after the player walked up to it"), Moved));
					Step = EStep::Center;
				}
				break;
			case EStep::Center:
				if (WalkNear(*Controller, Position, FVector(0.f, -70.f, 0.f), 86.f))
				{
					Step = EStep::Guard;
				}
				break;
			case EStep::Guard:
				if (WalkNear(*Controller, Position, Guard->GetActorLocation(), 158.f)
					&& Mode->IsGuardWindingUp(*Guard) && Mode->CanHeadbutt())
				{
					Capture(TEXT("SG06-Guard.png"));
					HealthBefore = Goat->GetScapegoatHealth();
					Tap(*Controller, EKeys::LeftMouseButton);
					ActionAt = Elapsed;
					Step = EStep::VerifyGuard;
				}
				break;
			case EStep::VerifyGuard:
				if (Elapsed - ActionAt > 0.24)
				{
					Test.TestTrue(TEXT("A real guard headbutt stops the solo guard warning"),
						State == EScapegoatKingState::Interrupted && !Mode->IsGuardWindingUp(*Guard));
					Test.TestEqual(TEXT("Guard interruption leaves the goat unhurt"), Goat->GetScapegoatHealth(), HealthBefore);
					Step = EStep::Cover;
				}
				break;
			case EStep::Cover:
				if (Mode->IsGuardWindingUp(*Guard))
				{
					Table = FindTable(*World);
					if (!Test.TestNotNull(TEXT("A movable courtyard table can be used as cover"), Table.Get()))
					{
						return true;
					}
					TableStart = Table->GetActorTransform();
					FVector Midpoint = (Guard->GetActorLocation() + King.GetActorLocation()) * 0.5;
					Midpoint.Z = Table->GetStaticMeshComponent()->Bounds.BoxExtent.Z + 1.f;
					const float Crosswise = (King.GetActorLocation() - Guard->GetActorLocation()).Rotation().Yaw + 90.f;
					Table->SetActorLocationAndRotation(Midpoint, FRotator(0.f, Crosswise, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
					Table->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
					Table->GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
					HealthBefore = Goat->GetScapegoatHealth();
					Step = EStep::VerifyCover;
				}
				break;
			case EStep::VerifyCover:
				if (State == EScapegoatKingState::Demonstrate && Phase == ECourtyardPhase::Guard)
				{
					Test.TestEqual(TEXT("A table across the real strike prevents bond damage"), Goat->GetScapegoatHealth(), HealthBefore);
					Test.TestTrue(TEXT("The strike resolves as physically blocked"), Mode->GetFeedback().Contains(TEXT("BLOCKED BY COVER")));
					Table->SetActorTransform(TableStart, false, nullptr, ETeleportType::TeleportPhysics);
					Step = EStep::FireStaging;
				}
				break;
			case EStep::FireStaging:
				if (WalkNear(*Controller, Position, FVector(750.f, 256.f, 0.f), 48.f))
				{
					Step = EStep::Fire;
				}
				break;
			case EStep::Fire:
				if (Phase == ECourtyardPhase::Fire && State == EScapegoatKingState::Telegraph)
				{
					if (!bCapturedFire)
					{
						bCapturedFire = true;
						Capture(TEXT("SG06-Fire.png"));
					}
					if (WalkNear(*Controller, Position, King.GetActorLocation(), 165.f) && Mode->CanHeadbutt())
					{
						KingBefore = King.GetActorLocation();
						HealthBefore = Goat->GetScapegoatHealth();
						Tap(*Controller, EKeys::LeftMouseButton);
						Step = EStep::VerifyFire;
					}
				}
				break;
			case EStep::VerifyFire:
				if (State == EScapegoatKingState::Demonstrate && Phase == ECourtyardPhase::Fire)
				{
					Capture(TEXT("SG06-FireBurst.png"));
					const double Moved = FVector::Dist2D(KingBefore, King.GetActorLocation());
					Test.TestTrue(TEXT("King physically leaves the burst"), Moved > 175.f
						&& Mode->GetFeedback().Contains(TEXT("CLEAR OF THE FIRE")));
					Test.TestEqual(TEXT("Fire outside the king's position does not damage the goat"), Goat->GetScapegoatHealth(), HealthBefore);
					Test.AddInfo(FString::Printf(TEXT("Player pushed the king %.0f cm clear of the fire"), Moved));
					Step = EStep::ReturnThroughCenter;
				}
				break;
			case EStep::ReturnThroughCenter:
				if (WalkNear(*Controller, Position, FVector(0.f, 90.f, 0.f), 84.f))
				{
					Step = EStep::PatrolFlank;
				}
				break;
			case EStep::PatrolFlank:
				if (WalkNear(*Controller, Position, FVector(-855.f, 557.f, 0.f), 44.f))
				{
					Step = EStep::PatrolShove;
				}
				break;
			case EStep::PatrolShove:
				if (Phase == ECourtyardPhase::Patrol && State == EScapegoatKingState::Telegraph
					&& WalkNear(*Controller, Position, King.GetActorLocation(), 168.f) && Mode->CanHeadbutt())
				{
					HealthBefore = Goat->GetScapegoatHealth();
					Tap(*Controller, EKeys::LeftMouseButton);
					Step = EStep::VerifyPatrol;
				}
				break;
			case EStep::VerifyPatrol:
				if (Phase == ECourtyardPhase::Patrol && State == EScapegoatKingState::Demonstrate)
				{
					Test.TestTrue(TEXT("Shoving the king away also makes guard attacks miss"),
						Mode->GetFeedback().Contains(TEXT("GUARD STRIKE MISSED")));
					Test.TestEqual(TEXT("Out-of-range guards do not transfer damage"), Goat->GetScapegoatHealth(), HealthBefore);
					SpamStart = Elapsed;
					LandedBeforeSpam = Audio->GetEffectCount(EScapegoatCue::Headbutt);
					Step = EStep::Spam;
				}
				break;
			case EStep::Spam:
				if (Mode->GetRoundState() != EScapegoatRound::Playing)
				{
					SetWalking(*Controller, false);
					Test.TestTrue(TEXT("An active run survives the full 75-second round"),
						Mode->GetRoundState() == EScapegoatRound::Victory && Mode->GetTimeRemaining() == 0.f);
					Test.TestTrue(TEXT("Repeated legal headbutts did not suppress the finale"), bFinaleFired && SpamPresses >= 20);
					const int32 Landed = Audio->GetEffectCount(EScapegoatCue::Headbutt) - LandedBeforeSpam;
					Test.TestTrue(TEXT("The spam test sustained physical contact"), Landed >= 8);
					Test.AddInfo(FString::Printf(TEXT("%d cooldown-limited attacks over %.2fs, %d landed; finished at %.0f HP"),
						SpamPresses, Elapsed - SpamStart, Landed, Goat->GetScapegoatHealth()));
					return true;
				}
				bFinaleFired |= Phase == ECourtyardPhase::Finale && State == EScapegoatKingState::Demonstrate;
				WalkNear(*Controller, Position, King.GetActorLocation(), 135.f);
				if (Mode->CanHeadbutt())
				{
					Tap(*Controller, EKeys::LeftMouseButton);
					++SpamPresses;
				}
				break;
			}
			if (Mode->GetRoundState() != EScapegoatRound::Playing
				&& Step >= EStep::Practice && Step < EStep::Spam)
			{
				SetWalking(*Controller, false);
				Test.AddError(FString::Printf(TEXT("Round ended before agency check at step %d"), static_cast<int32>(Step)));
				return true;
			}
			return false;
		}

	private:
		enum class EStep : uint8
		{
			Reset, IdleStart, Idle, ActiveStart, Practice, VerifyCrate, Center, Guard, VerifyGuard,
			Cover, VerifyCover, FireStaging, Fire, VerifyFire, ReturnThroughCenter, PatrolFlank, PatrolShove, VerifyPatrol, Spam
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

		void SetWalking(APlayerController& Controller, bool bWalk)
		{
			if (bWalking != bWalk)
			{
				bWalking = bWalk;
				Input(Controller, EKeys::W, bWalk ? IE_Pressed : IE_Released);
			}
		}

		bool WalkNear(APlayerController& Controller, const FVector& Position, const FVector& Target, float Radius)
		{
			const FVector Delta = Target - Position;
			const bool bNear = Delta.SizeSquared2D() <= FMath::Square(Radius);
			Controller.SetControlRotation(FRotator(-7.f, Delta.Rotation().Yaw, 0.f));
			SetWalking(Controller, !bNear);
			return bNear;
		}

		void CheckGeometry(UWorld& World, const AKingdomJamCharacter& Goat, const AScapegoatKing& King)
		{
			FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatArenaTest), false, &Goat);
			Query.AddIgnoredActor(&King);
			FHitResult Hit;
			const bool bFloor = World.LineTraceSingleByChannel(Hit, FVector(0.f, 0.f, 160.f), FVector(0.f, 0.f, -100.f), ECC_Pawn, Query);
			Test.TestTrue(TEXT("Pawn collision finds the flat floor at world Z=0"), bFloor && Hit.GetActor()
				&& Hit.GetActor()->ActorHasTag(TEXT("CourtyardFloor")) && FMath::IsNearlyZero(Hit.ImpactPoint.Z, 0.5));
			if (bFloor && Hit.GetActor())
			{
				FVector Origin;
				FVector Extent;
				Hit.GetActor()->GetActorBounds(true, Origin, Extent);
				Test.TestTrue(TEXT("Collision floor spans 2400 by 2400 cm with its top at zero"),
					Extent.Equals(FVector(1200.f, 1200.f, 20.f), 1.f) && (Origin.Z + Extent.Z < 0.5) && (Origin.Z + Extent.Z > -0.5));
			}
			const FCollisionShape PropProbe = FCollisionShape::MakeSphere(25.f);
			const bool bPropFloor = World.SweepSingleByChannel(Hit, FVector(0.f, 0.f, 160.f), FVector(0.f, 0.f, -75.f),
				FQuat::Identity, ECC_PhysicsBody, PropProbe, Query);
			Test.TestTrue(TEXT("Physical objects are caught by the floor"), bPropFloor && Hit.GetActor()
				&& Hit.GetActor()->ActorHasTag(TEXT("CourtyardFloor")));
			for (const FVector& Direction : { FVector(1.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f),
				FVector(0.f, 1.f, 0.f), FVector(0.f, -1.f, 0.f) })
			{
				const FVector Start(0.f, 0.f, 200.f);
				const bool bWall = World.LineTraceSingleByChannel(Hit, Start, Start + Direction * 1350.f, ECC_Pawn, Query);
				Test.TestTrue(TEXT("Each inner wall blocks pawns at 1200 cm from the origin"), bWall && Hit.GetActor()
					&& Hit.GetActor()->ActorHasTag(TEXT("CourtyardBoundary")) && FMath::IsNearlyEqual(Hit.Distance, 1200.f, 1.f));
				const bool bPropWall = World.SweepSingleByChannel(Hit, Start, Start + Direction * 1350.f,
					FQuat::Identity, ECC_PhysicsBody, PropProbe, Query);
				Test.TestTrue(TEXT("Each inner wall also contains physical objects"),
					bPropWall && Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("CourtyardBoundary")));
			}
			Test.TestTrue(TEXT("Player and king start at the designed XY anchors"),
				FVector::Dist2D(Goat.GetActorLocation(), FVector(0.f, -750.f, 0.f)) < 1.f
				&& FVector::Dist2D(King.GetActorLocation(), FVector(0.f, 500.f, 0.f)) < 1.f);
			int32 Crates = 0;
			int32 Tables = 0;
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->GetStaticMeshComponent()->IsSimulatingPhysics())
				{
					Crates += Actor->ActorHasTag(TEXT("ScapegoatProp")) ? 1 : 0;
					Tables += Actor->ActorHasTag(TEXT("ScapegoatTable")) ? 1 : 0;
				}
			}
			Test.TestEqual(TEXT("Six physics crates"), Crates, 6);
			Test.TestEqual(TEXT("Two physics tables"), Tables, 2);
			const UCapsuleComponent* Capsule = Goat.GetCapsuleComponent();
			Test.AddInfo(FString::Printf(TEXT("Floor traced at Z=0, four walls traced at +/-1200 cm; goat capsule radius %.0f cm, half-height %.0f cm"),
				Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight()));
		}

		static AStaticMeshActor* FindPracticeProp(UWorld& World, const FVector& Near)
		{
			AStaticMeshActor* Closest = nullptr;
			double Best = TNumericLimits<double>::Max();
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				const double Distance = FVector::DistSquared2D(Actor->GetActorLocation(), Near);
				if (Actor->ActorHasTag(TEXT("ScapegoatProp")) && Distance < Best)
				{
					Closest = *Actor;
					Best = Distance;
				}
			}
			return Closest;
		}

		static AStaticMeshActor* FindTable(UWorld& World)
		{
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				if (Actor->ActorHasTag(TEXT("ScapegoatTable")) && Actor->GetActorLocation().X < 0.f)
				{
					return *Actor;
				}
			}
			return nullptr;
		}

		void Capture(const TCHAR* Filename) const
		{
			if (bCapture)
			{
				FScreenshotRequest::RequestScreenshot(Filename, true, false);
			}
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 180.0;
		const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCaptureCourtyard"));
		EStep Step = EStep::Reset;
		TWeakObjectPtr<AScapegoatCourtyard> PreviousMode;
		TWeakObjectPtr<AStaticMeshActor> PracticeProp;
		TWeakObjectPtr<AStaticMeshActor> Table;
		TSet<ECourtyardPhase> IdlePhases;
		TOptional<FVector> PatrolFirstLocation;
		FTransform TableStart;
		FVector SpawnPosition;
		FVector CrateStart;
		FVector KingBefore;
		double PatrolTravel = 0.0;
		double ActionAt = 0.0;
		double SpamStart = 0.0;
		float HealthBefore = 100.f;
		int32 SpamPresses = 0;
		int32 LandedBeforeSpam = 0;
		bool bWalking = false;
		bool bSafePractice = false;
		bool bBothGuardsWoundUp = false;
		bool bCapturedPatrol = false;
		bool bCapturedFire = false;
		bool bFinaleFired = false;
	};
}

bool FScapegoatCourtyardTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlayCourtyard>(*this));
	return true;
}

#endif
