#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatFullGame.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatVisualReview, "Scapegoat.VisualReview",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FVisualReview final : public IAutomationLatentCommand
	{
	public:
		FVisualReview(FAutomationTestBase& InTest, const FString& Label)
			: Test(InTest), Directory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG40B") / Label)) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Visual review timed out at step %d"), Step));
				return true;
			}
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World())
				{
					return Capture(*Context.World());
				}
			}
			return false;
		}

	private:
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

		void SetShot(const FVector& Focus, const FVector& Offset)
		{
			Camera->SetActorLocationAndRotation(Focus + Offset, (-Offset).Rotation());
		}

		void Next(int32 NewStep, double Now)
		{
			Step = NewStep;
			BeatAt = Now;
		}

		void Shot(const TCHAR* Filename)
		{
			const FString Path = Directory / Filename;
			IFileManager::Get().Delete(*Path, false, true);
			FScreenshotRequest::RequestScreenshot(Path, false, false);
			Files.Add(Path);
		}

		bool Capture(UWorld& World)
		{
			auto* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			auto* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || Mode->GetFestivalDay() < 1)
			{
				return false;
			}
			const double Now = World.GetTimeSeconds();
			const double Age = Now - BeatAt;
			const AActor* Brazier = Mode->GetBrazier();
			const AActor* Table = Mode->GetCeremonyTable();
			if (!Brazier || !Table || !Mode->GetWaterBarrel() || !Mode->UsesAirSlam() || !Mode->UsesRoyalFart())
			{
				Test.AddError(TEXT("Load the production courtyard with sabotage and both ability options"));
				return true;
			}
			const FVector Fire = Brazier->GetActorLocation();
			const FVector TableAt = Table->GetActorLocation();
			switch (Step)
			{
			case 0:
				if (Now < 1.5) { break; }
				IFileManager::Get().MakeDirectory(*Directory, true);
				Camera = World.SpawnActor<ACameraActor>();
				Camera->GetCameraComponent()->SetFieldOfView(57.f);
				Controller->SetViewTarget(Camera.Get());
				SetShot(FVector(-120, -150, 100), FVector(-570, -740, 410));
				for (TActorIterator<ADirectionalLight> Light(&World); Light; ++Light)
				{
					const auto* Component = Light->GetComponent();
					Test.AddInfo(FString::Printf(TEXT("SG40B sun %s intensity %.3f color %s rot %s"),
						*Light->GetName(), Component->Intensity, *Component->GetLightColor().ToString(),
						*Light->GetActorRotation().ToString()));
				}
				for (TActorIterator<ASkyLight> Light(&World); Light; ++Light)
				{
					const auto* Component = Light->GetLightComponent();
					Test.AddInfo(FString::Printf(TEXT("SG40B sky %s intensity %.3f color %s"),
						*Light->GetName(), Component->Intensity, *Component->LightColor.ToString()));
				}
				Next(1, Now);
				break;
			case 1:
				if (Age < .75) { break; }
				Shot(TEXT("01_Courtyard.png"));
				Next(2, Now);
				break;
			case 2:
			{
				const FVector Start(TableAt.X + 20., TableAt.Y - 126., Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.);
				Goat->SetActorLocationAndRotation(Start, FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics);
				Goat->GetCharacterMovement()->StopMovementImmediately();
				Controller->SetControlRotation(FRotator(0, 90, 0));
				SetShot(Start + FVector(-5, -12, 12), FVector(220, -168, 126));
				Next(3, Now);
				break;
			}
			case 3:
				if (Age < .60) { break; }
				Tap(*Controller, EKeys::F);
				Next(4, Now);
				break;
			case 4:
				if (Age < .17) { break; }
				Test.TestTrue(TEXT("Royal Fart fired through the normal input and entered cooldown"),
					Mode->GetRoyalFartCooldownRemaining() > 9.);
				Shot(TEXT("02_Royal_Fart.png"));
				Next(5, Now);
				break;
			case 5:
				if (Age < 1.) { break; }
				Input(*Controller, EKeys::SpaceBar, IE_Pressed);
				Next(6, Now);
				break;
			case 6:
				if (Goat->GetVelocity().Z > 100. && !bReleasedJump)
				{
					Input(*Controller, EKeys::SpaceBar, IE_Released);
					bReleasedJump = true;
				}
				if (Goat->GetVelocity().Z < -45. && Goat->GetCharacterMovement()->IsFalling() && Mode->CanHeadbutt())
				{
					Tap(*Controller, EKeys::LeftMouseButton);
					Next(7, Now);
				}
				break;
			case 7:
				if (Age < .034) { break; }
				Shot(TEXT("03_Air_Slam_Descent.png"));
				Next(8, Now);
				break;
			case 8:
				if (Goat->GetCharacterMovement()->IsFalling()) { break; }
				Next(9, Now);
				break;
			case 9:
				if (Age < .075) { break; }
				Shot(TEXT("04_Air_Slam_Contact.png"));
				Next(10, Now);
				break;
			case 10:
				if (Age < .8) { break; }
				Mode->PresentBurst(EScapegoatBurst::Light, Goat->GetActorLocation() + FVector(0, -25, -14), FVector::YAxisVector);
				Mode->PresentBurst(EScapegoatBurst::Chain, Goat->GetActorLocation() + FVector(0, 65, -12), FVector::YAxisVector);
				Next(11, Now);
				break;
			case 11:
				if (Age < .084) { break; }
				Shot(TEXT("05_Light_and_Chain.png"));
				Next(12, Now);
				break;
			case 12:
				SetShot(Fire + FVector(0, 0, 37), FVector(-190, -302, 162));
				UGameplayStatics::SetGlobalTimeDilation(&World, 5.f);
				Next(13, Now);
				break;
			case 13:
				if (Mode->GetFestivalDay() < 3) { break; }
				UGameplayStatics::SetGlobalTimeDilation(&World, 1.f);
				Next(14, Now);
				break;
			case 14:
				if (Age < .75) { break; }
				Shot(TEXT("06_Brazier_Active.png"));
				Next(15, Now);
				break;
			case 15:
			{
				auto* Water = const_cast<AActor*>(Mode->GetWaterBarrel());
				FVector Point = Fire;
				Point.Z = Water->GetActorLocation().Z;
				Water->SetActorLocation(Point, false, nullptr, ETeleportType::TeleportPhysics);
				Next(16, Now);
				break;
			}
			case 16:
				if (!Mode->IsFireDoused() || Age < 1.8) { break; }
				Shot(TEXT("07_Brazier_Doused.png"));
				Next(17, Now);
				break;
			case 17:
				if (Age < .3) { break; }
				for (const FString& File : Files)
				{
					Test.TestTrue(File, IFileManager::Get().FileSize(*File) > 1024);
				}
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		FString Directory;
		TArray<FString> Files;
		TWeakObjectPtr<ACameraActor> Camera;
		int32 Step = 0;
		double BeatAt = 0.;
		double Deadline = FPlatformTime::Seconds() + 240.;
		bool bReleasedJump = false;
	};
}

bool FScapegoatVisualReview::RunTest(const FString& Parameters)
{
	FString Label;
	if (FParse::Value(FCommandLine::Get(), TEXT("SG40BCapture="), Label))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FVisualReview(*this, Label));
	}
	return true;
}

#endif
