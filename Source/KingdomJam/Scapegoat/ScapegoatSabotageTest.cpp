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
#include "ScapegoatAudio.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatKing.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatSabotageTest, "Scapegoat.Sabotage",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FPlaySabotage final : public IAutomationLatentCommand
	{
	public:
		explicit FPlaySabotage(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Sabotage test timed out in step %d"), static_cast<int32>(Step)));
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
		enum class EStep { Restart, Toast, Water, Cover, VerifyCover, Bleat, FireDay, Chaos, VerifyDouse, ResolveGuard, Reset };

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		}

		static void PlaceGoat(AKingdomJamCharacter& Goat, APlayerController& Controller, const FVector& Position, const FVector& Toward)
		{
			const float FloorHeight = Goat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
			Goat.SetActorLocation(FVector(Position.X, Position.Y, FloorHeight), false, nullptr, ETeleportType::TeleportPhysics);
			Goat.GetCharacterMovement()->StopMovementImmediately();
			Controller.SetControlRotation(Toward.Rotation());
		}

		static void HitToward(AKingdomJamCharacter& Goat, APlayerController& Controller, const AActor& Prop, const FVector& Destination)
		{
			const FVector Direction = (Destination - Prop.GetActorLocation()).GetSafeNormal2D();
			PlaceGoat(Goat, Controller, Prop.GetActorLocation() - Direction * 130.f, Direction);
			Tap(Controller, EKeys::LeftMouseButton);
		}

		static void PlaceCover(AStaticMeshActor& Prop, const FTransform& Transform)
		{
			Prop.SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
			Prop.GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Prop.GetStaticMeshComponent()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}

		static int32 WindingGuardCount(const AScapegoatFullGame& Mode)
		{
			const ACharacter* Second = Mode.GetSecondGuard();
			return static_cast<int32>(Mode.IsGuardWindingUp(*Mode.GetGuard()))
				+ static_cast<int32>(IsValid(Second) && Mode.IsGuardWindingUp(*Second));
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard())
			{
				return false;
			}
			if ((Step == EStep::Toast || Step == EStep::Reset) && PreviousMode.Get() == Mode)
			{
				return false;
			}
			const ACharacter& Guard = *Mode->GetGuard();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Elapsed = 180.0 - Mode->GetTimeRemaining();
			const AActor* Barrel = Mode->GetWaterBarrel();
			const AActor* Brazier = Mode->GetBrazier();
			if (Step != EStep::Reset && !Test.TestTrue(TEXT("The greybox sabotage tools are available"),
				Mode->IsFestivalSabotageEnabled() && IsValid(Barrel) && IsValid(Brazier) && IsValid(Mode->GetCeremonyTable())))
			{
				return true;
			}
			if (Step != EStep::Restart && Step != EStep::Reset && Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				Test.AddError(FString::Printf(TEXT("Round ended during sabotage step %d at %.2fs"), static_cast<int32>(Step), Elapsed));
				return true;
			}

			switch (Step)
			{
			case EStep::Restart:
				PreviousMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::Toast;
				break;
			case EStep::Toast:
				if (Elapsed >= 0.6 && !bHitToast)
				{
					FirstBarrelStart = Barrel->GetActorLocation();
					const FVector Center = Mode->GetCeremonyTable()->GetActorLocation();
					HitToward(*Goat, *Controller, *Mode->GetCeremonyTable(), Center + FVector(0.f, 500.f, 0.f));
					bHitToast = true;
				}
				if (Mode->WasCeremonySpoiled())
				{
					Test.TestTrue(TEXT("A real headbutt spoils the toast during the opening"),
						Elapsed < 5.0 && Mode->IsKingFrustrated() && Goat->GetScapegoatHealth() == 100.f);
					NextHit = Elapsed + 0.8;
					Step = EStep::Water;
				}
				break;
			case EStep::Water:
				if (Elapsed >= NextHit)
				{
					HitToward(*Goat, *Controller, *Barrel, Brazier->GetActorLocation());
					NextHit = Elapsed + 0.9;
				}
				if (Mode->IsFireDoused())
				{
					FVector Origin;
					float Progress = 0.f;
					Test.TestTrue(TEXT("A physical barrel douses the fire before the king's demonstration"),
						Elapsed < 55.0 && Mode->GetSteam(Origin, Progress) && Progress < 1.f);
					Step = EStep::Cover;
				}
				break;
			case EStep::Cover:
				if (Mode->IsGuardWindingUp(Guard))
				{
					for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
					{
						if (Actor->ActorHasTag(TEXT("ScapegoatDuelCover")))
						{
							Cover = *Actor;
							break;
						}
					}
					if (!Test.TestNotNull(TEXT("Duel cover fixture"), Cover.Get()))
					{
						return true;
					}
					CoverHome = Cover->GetActorTransform();
					const FVector ToKing = Mode->GetKing()->GetActorLocation() - Guard.GetActorLocation();
					FVector Middle = Guard.GetActorLocation() + ToKing * 0.5;
					Middle.Z = 37.f;
					const FRotator AcrossStrike(0.f, ToKing.Rotation().Yaw + 90.f, 0.f);
					PlaceCover(*Cover, FTransform(AcrossStrike, Middle, CoverHome.GetScale3D()));
					Test.TestTrue(TEXT("The telegraphed strike recognizes movable cover"), Mode->IsGuardStrikeBlocked(Guard));
					GuardHealth = Goat->GetScapegoatHealth();
					Step = EStep::VerifyCover;
				}
				break;
			case EStep::VerifyCover:
				if (!Mode->IsGuardWindingUp(Guard))
				{
					Test.TestEqual(TEXT("Cover blocks the damage transfer"), Goat->GetScapegoatHealth(), GuardHealth);
					Test.TestTrue(TEXT("The player is told the strike hit cover"), Mode->GetFeedback().Contains(TEXT("BLOCKED BY COVER")));
					PlaceCover(*Cover, CoverHome);
					Step = EStep::Bleat;
				}
				break;
			case EStep::Bleat:
				if (Mode->IsGuardWindingUp(Guard))
				{
					const FVector Side(0.f, -300.f, 0.f);
					PlaceGoat(*Goat, *Controller, Guard.GetActorLocation() + Side, -Side);
					Tap(*Controller, EKeys::Q);
					Step = EStep::FireDay;
				}
				break;
			case EStep::FireDay:
				bSawBleat |= Mode->IsGuardDistracted(Guard) && !Mode->IsGuardWindingUp(Guard);
				if (Mode->GetFestivalDay() == 3 && !bSampledFire)
				{
					Test.TestTrue(TEXT("The duel also offers a real bleat interception"), bSawBleat);
					bSampledFire = true;
					FireHealth = Goat->GetScapegoatHealth();
					FireBonds = Audio.GetEffectCount(EScapegoatCue::BondTransfer);
				}
				if (Mode->GetFestivalDay() == 4)
				{
					Test.TestTrue(TEXT("Trial by Fire stayed safe until Royal Chaos and the fire was rearmed"),
						bSampledFire && Goat->GetScapegoatHealth() == FireHealth
						&& Audio.GetEffectCount(EScapegoatCue::BondTransfer) == FireBonds && !Mode->IsFireDoused());
					Step = EStep::Chaos;
				}
				break;
			case EStep::Chaos:
				if (Mode->IsFireWindingUp() && WindingGuardCount(*Mode) > 0)
				{
					ChaosGuards = WindingGuardCount(*Mode);
					Test.AddInfo(FString::Printf(TEXT("Royal Chaos offered both threats at %.2fs with %d guards"), Elapsed, ChaosGuards));
					HitToward(*Goat, *Controller, *Barrel, Brazier->GetActorLocation());
					NextHit = Elapsed + 0.85;
					Step = EStep::VerifyDouse;
				}
				break;
			case EStep::VerifyDouse:
				if (Mode->IsFireDoused())
				{
					Test.TestTrue(TEXT("A physical douse removes fire while the guard warning stays live"),
						!Mode->IsFireWindingUp() && WindingGuardCount(*Mode) == ChaosGuards);
					BondsAtDouse = Audio.GetEffectCount(EScapegoatCue::BondTransfer);
					Step = EStep::ResolveGuard;
				}
				else if (Elapsed >= NextHit && Mode->IsFireWindingUp())
				{
					HitToward(*Goat, *Controller, *Barrel, Brazier->GetActorLocation());
					NextHit = Elapsed + 0.85;
				}
				break;
			case EStep::ResolveGuard:
				if (WindingGuardCount(*Mode) == 0)
				{
					const int32 Bonds = Audio.GetEffectCount(EScapegoatCue::BondTransfer) - BondsAtDouse;
					Test.TestTrue(TEXT("The remaining guard attack cannot duplicate the damage transfer"), Bonds <= 1);
					Test.AddInfo(FString::Printf(TEXT("Remaining guards after the douse produced %d bond transfers"), Bonds));
					PreviousMode = Mode;
					Tap(*Controller, EKeys::R);
					Step = EStep::Reset;
				}
				break;
			case EStep::Reset:
				Test.TestTrue(TEXT("Restart restores the ceremony, charged barrel and full health"),
					Mode->GetFestivalDay() == 1 && !Mode->WasCeremonySpoiled() && !Mode->IsFireDoused()
					&& IsValid(Barrel) && FVector::Dist(Barrel->GetActorLocation(), FirstBarrelStart) < 10.f
					&& Goat->GetScapegoatHealth() == 100.f);
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 70.0;
		EStep Step = EStep::Restart;
		TWeakObjectPtr<AScapegoatFullGame> PreviousMode;
		TWeakObjectPtr<AStaticMeshActor> Cover;
		FTransform CoverHome;
		FVector FirstBarrelStart = FVector::ZeroVector;
		double NextHit = 0.0;
		float GuardHealth = 0.f;
		float FireHealth = 0.f;
		int32 FireBonds = 0;
		int32 ChaosGuards = 0;
		int32 BondsAtDouse = 0;
		bool bHitToast = false;
		bool bSawBleat = false;
		bool bSampledFire = false;
	};
}

bool FScapegoatSabotageTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FPlaySabotage>(*this));
	return true;
}

#endif
