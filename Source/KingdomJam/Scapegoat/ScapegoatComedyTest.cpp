#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatAudio.h"
#include "ScapegoatCourtyard.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatComedyTest, "Scapegoat.PhysicalComedy",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FPlayPhysicalComedy final : public IAutomationLatentCommand
	{
	public:
		explicit FPlayPhysicalComedy(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Physical comedy timed out at step %d"), static_cast<int32>(Step)));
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
			const ACharacter& Guard = *Mode->GetGuard();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const EScapegoatKingState State = King.GetDemonstrationState();
			const double Now = World->GetTimeSeconds();
			const double Age = Now - StepAt;
			const FVector Position = Goat->GetActorLocation();
			const int32 Crashes = Audio.GetEffectCount(EScapegoatCue::PropCrash);
			switch (Step)
			{
			case EStep::Reset:
				Restart(*Mode, *Controller, EStep::PracticeKing, Now);
				break;
			case EStep::PracticeKing:
				if (PreviousMode.Get() != Mode && MoveNear(*Controller, Position, King.GetActorLocation(), 165.f)
					&& Mode->CanHeadbutt())
				{
					Test.TestTrue(TEXT("Free shove begins during safe practice"), Mode->GetPhase() == ECourtyardPhase::Practice);
					KingStart = King.GetActorLocation();
					FirstHitAt = Now;
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::VerifyFree, Now);
				}
				break;
			case EStep::VerifyFree:
				if (Age > 0.30)
				{
					const double Moved = FVector::Dist2D(KingStart, King.GetActorLocation());
					Test.TestTrue(TEXT("A practice hit visibly displaces the king"), Moved > 75.f);
					Test.TestTrue(TEXT("Physical impact leaves the encounter in approach"), State == EScapegoatKingState::Approach);
					Test.TestTrue(TEXT("Strong free hit starts the resistance window"), King.IsStaggerResistant());
					Test.TestEqual(TEXT("Hitting the king in practice transfers no damage"), Goat->GetScapegoatHealth(), 100.f);
					Test.AddInfo(FString::Printf(TEXT("Free headbutt displaced the king %.0f cm"), Moved));
					Capture(TEXT("SG07-FreeHit.png"));
					Advance(EStep::BracedHit, Now);
				}
				break;
			case EStep::BracedHit:
				if (MoveNear(*Controller, Position, King.GetActorLocation(), 172.f) && Mode->CanHeadbutt())
				{
					Test.TestTrue(TEXT("Fast follow-up lands inside the resistance window"), King.IsStaggerResistant());
					HeadbuttsBefore = Audio.GetEffectCount(EScapegoatCue::Headbutt);
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::VerifyBraced, Now);
				}
				break;
			case EStep::VerifyBraced:
				if (!King.IsStaggerResistant() || Now - FirstHitAt > 1.65)
				{
					Test.TestTrue(TEXT("Repeated input does not renew resistance"), !King.IsStaggerResistant()
						&& Now - FirstHitAt >= 1.47 && Now - FirstHitAt <= 1.59);
					Test.TestEqual(TEXT("The braced hit still produces one impact sound"),
						Audio.GetEffectCount(EScapegoatCue::Headbutt), HeadbuttsBefore + 1);
					Advance(EStep::TravelHit, Now);
				}
				break;
			case EStep::TravelHit:
				if (MoveNear(*Controller, Position, King.GetActorLocation(), 180.f)
					&& Mode->GetPhase() == ECourtyardPhase::Guard && State == EScapegoatKingState::Approach
					&& King.GetVelocity().SizeSquared2D() > FMath::Square(90.f) && Mode->CanHeadbutt())
				{
					KingStart = King.GetActorLocation();
					TravelImpactDirection = (KingStart - Position).GetSafeNormal2D();
					Tap(*Controller, EKeys::LeftMouseButton);
					Advance(EStep::VerifyTravel, Now);
				}
				break;
			case EStep::VerifyTravel:
				if (Age > 0.28)
				{
					const double Moved = FVector::DotProduct(King.GetActorLocation() - KingStart, TravelImpactDirection);
					Test.TestTrue(TEXT("A traveling king gets a real shove"), Moved > 65.f && King.IsStaggerResistant());
					Test.TestTrue(TEXT("The travel shove leaves the encounter active"), State != EScapegoatKingState::Interrupted);
					Test.AddInfo(FString::Printf(TEXT("Travel headbutt displaced the king %.0f cm along the strike"), Moved));
					Advance(EStep::WaitForWarning, Now);
				}
				break;
			case EStep::WaitForWarning:
				if (Mode->IsGuardWindingUp(Guard) || Age > 7.0)
				{
					Test.TestTrue(TEXT("The king recovers and reaches the scheduled guard warning"), Mode->IsGuardWindingUp(Guard));
					Restart(*Mode, *Controller, EStep::FirstChain, Now);
				}
				break;
			case EStep::FirstChain:
				if (PreviousMode.Get() != Mode && ReadyChain(*World, *Controller, Position, false))
				{
					Advance(EStep::MeasureFirstChain, Now);
				}
				break;
			case EStep::MeasureFirstChain:
				if (Age > 0.68)
				{
					MeasureChain(TEXT("Crate dominoes"));
					Capture(TEXT("SG07-CrateChain.png"));
					Advance(EStep::SecondChain, Now);
				}
				break;
			case EStep::SecondChain:
				if (ReadyChain(*World, *Controller, Position, true))
				{
					Advance(EStep::MeasureSecondChain, Now);
				}
				break;
			case EStep::MeasureSecondChain:
				if (Age > 0.85)
				{
					MeasureChain(TEXT("Table and crates"));
					Capture(TEXT("SG07-TableChain.png"));
					Restart(*Mode, *Controller, EStep::PropTrials, Now);
				}
				break;
			case EStep::PropTrials:
				if (PreviousMode.Get() != Mode)
				{
					Fixture = FindProp(*World, TEXT("ScapegoatDominoLead"));
					if (!Test.TestNotNull(TEXT("Physics fixture after map reset"), Fixture.Get()))
					{
						return true;
					}
					FixtureHome = Fixture->GetActorTransform();
					Test.TestTrue(TEXT("Restart restores the crate chain at its anchor"),
						FVector::Dist2D(FixtureHome.GetLocation(), FVector(-190.f, -490.f, 0.f)) < 1.f);
					CrashesBefore = Crashes;
					GuardBefore = Guard.GetActorLocation();
					SendFixture(Guard, 75.f, 148.f);
					Advance(EStep::VerifyWeakProp, Now);
				}
				break;
			case EStep::VerifyWeakProp:
				if (Age > 0.45)
				{
					Test.TestEqual(TEXT("A weak contact does not produce a character impact"), Crashes, CrashesBefore);
					Test.TestTrue(TEXT("The guard stays put under a low-speed nudge"),
						FVector::Dist2D(GuardBefore, Guard.GetActorLocation()) < 15.f);
					KingStart = King.GetActorLocation();
					SendFixture(King, 202.f, 735.f);
					Advance(EStep::VerifyPropKing, Now);
				}
				break;
			case EStep::VerifyPropKing:
				if (Age > 0.67)
				{
					const double Moved = FVector::Dist2D(KingStart, King.GetActorLocation());
					Test.TestTrue(TEXT("A moving crate pushes the king without any encounter active"), Moved > 55.f);
					Test.TestEqual(TEXT("One physical contact produces one crash cue"), Crashes, CrashesBefore + 1);
					Test.TestEqual(TEXT("A prop impact never transfers damage"), Goat->GetScapegoatHealth(), 100.f);
					Test.AddInfo(FString::Printf(TEXT("Physical crate contact displaced the king %.0f cm"), Moved));
					RestoreFixture();
					Advance(EStep::PropGuard, Now);
				}
				break;
			case EStep::PropGuard:
				if (Mode->IsGuardWindingUp(Guard))
				{
					GuardBefore = Guard.GetActorLocation();
					CrashesBefore = Crashes;
					SendFixture(Guard, 205.f, 740.f);
					Advance(EStep::VerifyPropGuard, Now);
				}
				break;
			case EStep::VerifyPropGuard:
				if (Age > 0.55)
				{
					const double Moved = FVector::Dist2D(GuardBefore, Guard.GetActorLocation());
					Test.TestTrue(TEXT("A moving crate interrupts the active guard"), State == EScapegoatKingState::Interrupted && Moved > 55.f);
					Test.TestEqual(TEXT("The guard collision gives exactly one crash"), Crashes, CrashesBefore + 1);
					Test.TestEqual(TEXT("The stopped guard causes no damage"), Goat->GetScapegoatHealth(), 100.f);
					Test.AddInfo(FString::Printf(TEXT("Physical crate contact interrupted and moved the guard %.0f cm"), Moved));
					Capture(TEXT("SG07-GuardCrate.png"));
					RestoreFixture();
					GoatBeforeRecoil = Position;
					Advance(EStep::WaitForDamage, Now);
				}
				break;
			case EStep::WaitForDamage:
				if (Goat->GetScapegoatHealth() < 100.f)
				{
					RecoilDirection = (GoatBeforeRecoil - King.GetActorLocation()).GetSafeNormal2D();
					ResumeDirection = FVector(-RecoilDirection.Y, RecoilDirection.X, 0.f);
					Advance(EStep::Recoil, Now);
				}
				break;
			case EStep::Recoil:
				if (Age > 0.1)
				{
					const FVector Delta = Position - GoatBeforeRecoil;
					Test.TestTrue(TEXT("One real transfer causes a brief physical recoil"),
						FVector::DotProduct(Delta, RecoilDirection) > 10.f && Delta.Z > 1.f);
					Test.TestEqual(TEXT("Recoil does not duplicate bond audio"), Audio.GetEffectCount(EScapegoatCue::BondTransfer), 1);
					Test.AddInfo(FString::Printf(TEXT("Bond recoil moved the goat %.0f cm away and lifted it %.0f cm in %.2fs"),
						FVector::DotProduct(Delta, RecoilDirection), Delta.Z, Age));
					Turn(*Controller, ResumeDirection);
					SetWalking(*Controller, true);
					Capture(TEXT("SG07-Recoil.png"));
					Advance(EStep::ControlAfterRecoil, Now);
				}
				break;
			case EStep::ControlAfterRecoil:
				if (Age > 0.45)
				{
					Test.TestTrue(TEXT("Movement inputs continue immediately after recoil"),
						FVector::DotProduct(Position - GoatBeforeRecoil, ResumeDirection) > 55.f);
					Restart(*Mode, *Controller, EStep::Done, Now);
				}
				break;
			case EStep::Done:
				if (PreviousMode.Get() != Mode)
				{
					Test.TestTrue(TEXT("Restart clears recoil and physics reactions"),
						Goat->GetScapegoatHealth() == 100.f && Mode->GetPhase() == ECourtyardPhase::Practice
						&& Audio.GetEffectCount(EScapegoatCue::PropCrash) == 0 && !King.IsStaggerResistant());
					return true;
				}
				break;
			}
			if (Now - StepAt > 22.0)
			{
				Test.AddError(FString::Printf(TEXT("Physical comedy gameplay did not reach step %d"), static_cast<int32>(Step)));
				return true;
			}
			return false;
		}

	private:
		enum class EStep : uint8
		{
			Reset, PracticeKing, VerifyFree, BracedHit, VerifyBraced, TravelHit, VerifyTravel, WaitForWarning,
			FirstChain, MeasureFirstChain, SecondChain, MeasureSecondChain, PropTrials, VerifyWeakProp,
			VerifyPropKing, PropGuard, VerifyPropGuard, WaitForDamage, Recoil, ControlAfterRecoil, Done
		};

		void Advance(EStep Next, double Now)
		{
			Step = Next;
			StepAt = Now;
		}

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

		static void Turn(APlayerController& Controller, const FVector& Direction)
		{
			Controller.SetControlRotation(FRotator(-7.f, Direction.Rotation().Yaw, 0.f));
		}

		bool MoveNear(APlayerController& Controller, const FVector& Position, const FVector& Target, float Radius)
		{
			const FVector Delta = Target - Position;
			const bool bNear = Delta.SizeSquared2D() <= FMath::Square(Radius);
			Turn(Controller, Delta);
			SetWalking(Controller, !bNear);
			return bNear;
		}

		void Restart(AScapegoatCourtyard& Mode, APlayerController& Controller, EStep Next, double Now)
		{
			SetWalking(Controller, false);
			PreviousMode = &Mode;
			Tap(Controller, EKeys::R);
			Advance(Next, Now);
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

		bool ReadyChain(UWorld& World, APlayerController& Controller, const FVector& Position, bool bRam)
		{
			if (Chain.IsEmpty())
			{
				Chain.Add(FindProp(World, bRam ? TEXT("ScapegoatRamLead") : TEXT("ScapegoatDominoLead")));
				Chain.Add(FindProp(World, bRam ? TEXT("ScapegoatRamMiddle") : TEXT("ScapegoatDominoMiddle")));
				Chain.Add(FindProp(World, bRam ? TEXT("ScapegoatRamEnd") : TEXT("ScapegoatDominoEnd")));
			}
			if (!Chain[0].IsValid() || !Chain[1].IsValid() || !Chain[2].IsValid())
			{
				return false;
			}
			const FVector Lead = Chain[0]->GetActorLocation();
			const FVector Axis = (Chain[1]->GetActorLocation() - Lead).GetSafeNormal2D();
			if (!MoveNear(Controller, Position, Lead - Axis * 210.f, 18.f))
			{
				return false;
			}
			Turn(Controller, Lead - Position);
			Test.TestTrue(TEXT("The receiving prop starts beyond headbutt range"), FVector::Dist2D(Chain[1]->GetActorLocation(), Position) > 277.f);
			for (const TWeakObjectPtr<AStaticMeshActor>& Prop : Chain)
			{
				ChainStart.Add(Prop->GetActorLocation());
			}
			Tap(Controller, EKeys::LeftMouseButton);
			return true;
		}

		void MeasureChain(const TCHAR* Label)
		{
			const double A = FVector::Dist2D(ChainStart[0], Chain[0]->GetActorLocation());
			const double B = FVector::Dist2D(ChainStart[1], Chain[1]->GetActorLocation());
			const double C = FVector::Dist2D(ChainStart[2], Chain[2]->GetActorLocation());
			Test.TestTrue(FString::Printf(TEXT("%s transfer momentum through both links"), Label), A > 35.f && B > 25.f && C > 13.f);
			Test.AddInfo(FString::Printf(TEXT("%s moved %.0f, %.0f, and %.0f cm"), Label, A, B, C));
			Chain.Reset();
			ChainStart.Reset();
		}

		void SendFixture(const ACharacter& Target, float Distance, float Speed)
		{
			FVector Start = Target.GetActorLocation() - FVector(0.f, Distance, 0.f);
			Start.Z = FixtureHome.GetLocation().Z + 0.5;
			Fixture->SetActorLocationAndRotation(Start, FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
			Fixture->GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			Fixture->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector(0.f, Speed, 0.f));
		}

		void RestoreFixture()
		{
			Fixture->SetActorTransform(FixtureHome, false, nullptr, ETeleportType::TeleportPhysics);
			Fixture->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Fixture->GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}

		void Capture(const TCHAR* Filename) const
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("ScapegoatCaptureComedy")))
			{
				FScreenshotRequest::RequestScreenshot(Filename, true, false);
			}
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 150.0;
		EStep Step = EStep::Reset;
		TWeakObjectPtr<AScapegoatCourtyard> PreviousMode;
		TWeakObjectPtr<AStaticMeshActor> Fixture;
		TArray<TWeakObjectPtr<AStaticMeshActor>, TInlineAllocator<3>> Chain;
		TArray<FVector, TInlineAllocator<3>> ChainStart;
		FTransform FixtureHome;
		FVector KingStart;
		FVector GuardBefore;
		FVector TravelImpactDirection;
		FVector GoatBeforeRecoil;
		FVector RecoilDirection;
		FVector ResumeDirection;
		double StepAt = 0.0;
		double FirstHitAt = 0.0;
		int32 HeadbuttsBefore = 0;
		int32 CrashesBefore = 0;
		bool bWalking = false;
	};
}

bool FScapegoatComedyTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlayPhysicalComedy>(*this));
	return true;
}

#endif
