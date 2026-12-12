#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatGoatAnimation.h"
#include "ScapegoatKing.h"
#include "ScapegoatPlayground.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatGoatTest, "Scapegoat.GoatCharacter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseGoatCharacter final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseGoatCharacter(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Goat character timed out at stage %d."), static_cast<int32>(Stage)));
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
		enum class EStage { Setup, Front, Walk, Run, Sprint, Air, Land, Bleat, Attack, Recoil, Complete };
		const FName Hoof = TEXT("front_hoof_l");

		void Advance(EStage Next, double Now)
		{
			Stage = Next;
			StageAt = Now;
		}

		static void Input(APlayerController& Controller, FKey Key, bool bPressed)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key,
				bPressed ? IE_Pressed : IE_Released, bPressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		}

		static void Capture(const TCHAR* Name)
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("SG21Capture")))
			{
				const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG21A/Animation"));
				IFileManager::Get().MakeDirectory(*Directory, true);
				FScreenshotRequest::RequestScreenshot(Directory / Name, false, false);
			}
		}

		void SetInspectionView(const AKingdomJamCharacter& Goat, const FVector& Offset) const
		{
			const FVector Focus = Goat.GetActorLocation() + FVector(0, 0, 3) + Goat.GetActorForwardVector() * 15.f;
			const FVector FromFocus = Goat.GetActorRotation().RotateVector(Offset);
			Camera->SetActorLocationAndRotation(Focus + FromFocus, (-FromFocus).Rotation());
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatPlayground* Mode = World.GetAuthGameMode<AScapegoatPlayground>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || Mode == PreviousRound.Get() || Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				return false;
			}
			USkeletalMeshComponent& Mesh = *Goat->GetMesh();
			UScapegoatGoatAnimation* Animation = Cast<UScapegoatGoatAnimation>(Mesh.GetAnimInstance());
			if (!Test.TestNotNull(TEXT("The possessed player uses ABP_Goat"), Animation))
			{
				return true;
			}
			const double Now = World.GetTimeSeconds();
			const double Age = Now - StageAt;
			const float Speed = Goat->GetVelocity().Size2D();
			switch (Stage)
			{
			case EStage::Setup:
			{
				if (Mode->GetTimeRemaining() < 28.f && !PreviousRound.IsValid())
				{
					PreviousRound = Mode;
					Mode->RestartRound();
					break;
				}
				if (Now < .25)
				{
					break;
				}
				InitialPosition = Goat->GetActorLocation() - FVector(535.f, 0, 0);
				Goat->SetActorLocation(InitialPosition, false, nullptr, ETeleportType::TeleportPhysics);
				Test.TestTrue(TEXT("The capsule and boom fit the goat"), Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() == 50.f);
				FVector Horn;
				const bool bHasHorn = Goat->TryGetHornOrigin(Goat->GetActorRotation(), Horn);
				if (Test.TestTrue(TEXT("The rig has a head-mounted contact point"), bHasHorn))
				{
					const FVector Offset = Goat->GetActorTransform().InverseTransformPosition(Horn);
					Test.AddInfo(FString::Printf(TEXT("SG-21 local horn contact in cm: %s"), *Offset.ToCompactString()));
					Test.TestTrue(TEXT("The horn contact is forward, centered and above the capsule centre"),
						Offset.X > 25.f && FMath::Abs(Offset.Y) < 12.f && Offset.Z > 17.f);
				}
				Test.TestTrue(TEXT("The skeletal mesh has the textured goat material"),
					GetNameSafe(Mesh.GetMaterial(0)) == TEXT("M_Goat_Skinned"));
				Camera = World.SpawnActor<ACameraActor>();
				Camera->GetCameraComponent()->SetFieldOfView(48.f);
				Camera->GetCameraComponent()->PostProcessBlendWeight = 1.f;
				Camera->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Camera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.f;
				Camera->GetCameraComponent()->PostProcessSettings.bOverride_AutoExposureBias = true;
				Camera->GetCameraComponent()->PostProcessSettings.AutoExposureBias = -.4f;
				SetInspectionView(*Goat, FVector(285.f, 0.f, 11.f));
				if (AHUD* HUD = Controller->GetHUD())
				{
					HUD->bShowHUD = false;
				}
				Controller->SetViewTarget(Camera);
				Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
				Advance(EStage::Front, Now);
				break;
			}
			case EStage::Front:
				if (Age > .2)
				{
					Capture(TEXT("01-front.png"));
					Advance(EStage::Walk, Now);
				}
				break;
			case EStage::Walk:
				Goat->DoMove(0.f, .2f);
				SetInspectionView(*Goat, FVector(8.f, 280.f, 17.f));
				if (Age > .25 && !bSampledWalk)
				{
					bSampledWalk = true;
					WalkHoof = Mesh.GetSocketTransform(Hoof, RTS_Component).GetLocation();
					Capture(TEXT("02-side-walk-a.png"));
				}
				if (Age > .46)
				{
					Test.TestTrue(TEXT("Analog walk uses the 100 cm/s gait"), FMath::IsNearlyEqual(Speed, 100.f, 8.f)
						&& FMath::IsNearlyEqual(Animation->GroundGait, 1.f, .08f));
					Test.TestTrue(TEXT("Walk articulates the front hoof"), FVector::Dist(WalkHoof,
						Mesh.GetSocketTransform(Hoof, RTS_Component).GetLocation()) > 4.f);
					Capture(TEXT("03-side-walk-b.png"));
					Advance(EStage::Run, Now);
				}
				break;
			case EStage::Run:
				if (Age < .14)
				{
					break;
				}
				if (!bPressedMove)
				{
					bPressedMove = true;
					Controller->SetViewTarget(Goat);
					Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
					if (AHUD* HUD = Controller->GetHUD())
					{
						HUD->bShowHUD = true;
					}
					Input(*Controller, EKeys::W, true);
				}
				if (Age > .58)
				{
					Test.TestTrue(TEXT("Enhanced Input reaches the gameplay run speed"), FMath::IsNearlyEqual(Speed, 500.f, 10.f)
						&& FMath::IsNearlyEqual(Animation->GroundGait, 2.f, .08f));
					Test.TestTrue(TEXT("The gameplay pawn actually moved"), FVector::Dist2D(Goat->GetActorLocation(), InitialPosition) > 140.f);
					Capture(TEXT("04-gameplay-run.png"));
					Input(*Controller, EKeys::LeftShift, true);
					Advance(EStage::Sprint, Now);
				}
				break;
			case EStage::Sprint:
				if (Age > .24)
				{
					Test.TestTrue(TEXT("Sprint uses the gameplay speed and sprint clip"),
						FMath::IsNearlyEqual(Speed, 760.f, 10.f) && FMath::IsNearlyEqual(Animation->GroundGait, 3.f, .08f));
					Capture(TEXT("05-gameplay-sprint.png"));
					Input(*Controller, EKeys::LeftShift, false);
					Input(*Controller, EKeys::W, false);
					Input(*Controller, EKeys::SpaceBar, true);
					Advance(EStage::Air, Now);
				}
				break;
			case EStage::Air:
				if (Age > .20)
				{
					Test.TestTrue(TEXT("The normal jump input moves the pawn and plays the jump clip"),
						Goat->GetCharacterMovement()->IsFalling() && Animation->IsPlayingSlotAnimation(Animation->Jump, Animation->ActionSlot));
					Capture(TEXT("06-gameplay-jump.png"));
					Input(*Controller, EKeys::SpaceBar, false);
					Advance(EStage::Land, Now);
				}
				break;
			case EStage::Land:
				if (Goat->GetCharacterMovement()->IsMovingOnGround())
				{
					if (LandedAt < 0)
					{
						LandedAt = Now;
					}
					if (Now - LandedAt > .075)
					{
						Test.TestTrue(TEXT("Landing plays the landing clip"), Animation->IsPlayingSlotAnimation(Animation->Land, Animation->ActionSlot));
						Capture(TEXT("06b-gameplay-land.png"));
						Advance(EStage::Bleat, Now);
					}
				}
				break;
			case EStage::Bleat:
				if (Age > .47 && !bPressedBleat)
				{
					bPressedBleat = true;
					Input(*Controller, EKeys::Q, true);
				}
				if (Age > .57)
				{
					Input(*Controller, EKeys::Q, false);
					Test.TestTrue(TEXT("An accepted bleat plays the bleat clip"), Animation->IsPlayingSlotAnimation(Animation->Bleat, Animation->ActionSlot));
					Capture(TEXT("06c-gameplay-bleat.png"));
					Advance(EStage::Attack, Now);
				}
				break;
			case EStage::Attack:
				if (Age > .15 && !bPressedAttack)
				{
					bPressedAttack = true;
					AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
					const FVector Aim = Controller->GetControlRotation().Vector().GetSafeNormal2D();
					const FVector Target = Goat->GetActorLocation() + Aim * 145.f + FVector(0, 0, 43.f);
					King.SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
					King.GetCharacterMovement()->StopMovementImmediately();
					Test.TestTrue(TEXT("The horn-aligned query focuses the centered target"), Mode->GetHeadbuttFocus() == &King);
					Input(*Controller, EKeys::LeftMouseButton, true);
				}
				if (Age > .24)
				{
					Input(*Controller, EKeys::LeftMouseButton, false);
					Test.TestTrue(TEXT("The accepted input plays the headbutt clip"),
						Animation->IsPlayingSlotAnimation(Animation->Headbutt, Animation->ActionSlot));
					Capture(TEXT("07-gameplay-headbutt.png"));
					Advance(EStage::Recoil, Now);
				}
				break;
			case EStage::Recoil:
				if (Age > .43)
				{
					AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
					HealthBefore = Goat->GetScapegoatHealth();
					UGameplayStatics::ApplyDamage(&King, 13.f, nullptr, nullptr, nullptr);
					Advance(EStage::Complete, Now);
				}
				break;
			case EStage::Complete:
				if (Age > .12)
				{
					Test.TestEqual(TEXT("One bond event takes 13 health"), Goat->GetScapegoatHealth(), HealthBefore - 13.f);
					Test.TestTrue(TEXT("Bond recoil plays the damage clip"), Animation->IsPlayingSlotAnimation(Animation->Damage, Animation->ActionSlot));
					Capture(TEXT("08-gameplay-recoil.png"));
					return true;
				}
				break;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 40.0;
		EStage Stage = EStage::Setup;
		double StageAt = 0;
		double LandedAt = -1;
		ACameraActor* Camera = nullptr;
		TWeakObjectPtr<AScapegoatPlayground> PreviousRound;
		FVector InitialPosition;
		FVector WalkHoof;
		float HealthBefore = 0;
		bool bSampledWalk = false;
		bool bPressedMove = false;
		bool bPressedBleat = false;
		bool bPressedAttack = false;
	};
}

bool FScapegoatGoatTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FExerciseGoatCharacter>(*this));
	return true;
}

#endif
