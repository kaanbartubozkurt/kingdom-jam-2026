#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatPlayground.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatPropArtCapture, "Scapegoat.PropArtCapture",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	struct FPropShot
	{
		const TCHAR* File;
		FVector Focus;
		FVector CameraOffset;
	};

	class FCaptureProps final : public IAutomationLatentCommand
	{
	public:
		FCaptureProps(FAutomationTestBase& InTest, const FString& Label)
			: Test(InTest), Directory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG34A") / Label)) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("Timed out capturing settled props"));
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
		bool Capture(UWorld& World)
		{
			APlayerController* Controller = World.GetFirstPlayerController();
			if (!Controller || !Controller->GetPawn() || World.GetTimeSeconds() < 1.f)
			{
				return false;
			}
			if (!Camera.IsValid())
			{
				if (const AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>())
				{
					if (!Mode->GetCeremonyTable() || !Mode->GetWaterBarrel() || !Mode->GetReserveWaterBarrel())
					{
						Test.AddError(TEXT("Load the SG-30B courtyard with festival sabotage"));
						return true;
					}
					const FVector Table = Mode->GetCeremonyTable()->GetActorLocation();
					const FVector FireProps = (Mode->GetWaterBarrel()->GetActorLocation() + Mode->GetReserveWaterBarrel()->GetActorLocation()) * 0.5;
					Shots.Add({TEXT("Banquet.png"), FVector(Table.X, Table.Y, 58), FVector(-195, -295, 175)});
					Shots.Add({TEXT("OpeningRelay.png"), FVector(-480, -677, 35), FVector(-175, -250, 125)});
					Shots.Add({TEXT("DuelCover.png"), FVector(323, -182, 38), FVector(-195, -218, 112)});
					Shots.Add({TEXT("WaterBarrels.png"), FVector(FireProps.X, FireProps.Y, 44), FVector(30, -540, 230)});
				}
				else if (World.GetAuthGameMode<AScapegoatPlayground>())
				{
					for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
					{
						if (Actor->ActorHasTag(TEXT("PlaygroundBarrel")))
						{
							Shots.Add({TEXT("OrdinaryBarrel.png"), Actor->GetActorLocation(), FVector(147, -159, 86)});
							break;
						}
					}
				}
				if (Shots.IsEmpty())
				{
					Test.AddError(TEXT("Load the SG-30B courtyard or the physical playground"));
					return true;
				}
				IFileManager::Get().MakeDirectory(*Directory, true);
				Camera = World.SpawnActor<ACameraActor>();
				Camera->GetCameraComponent()->SetFieldOfView(57.f);
				Controller->SetViewTarget(Camera.Get());
				PositionCamera();
				return false;
			}
			if (++FramesAtShot < 60)
			{
				return false;
			}
			const FString Path = Directory / Shots[Index].File;
			if (FramesAtShot == 60)
			{
				IFileManager::Get().Delete(*Path, false, true);
				FScreenshotRequest::RequestScreenshot(Path, false, false);
				return false;
			}
			if (!IFileManager::Get().FileExists(*Path))
			{
				return false;
			}
			if (++Index == Shots.Num())
			{
				Controller->SetViewTarget(Controller->GetPawn());
				Camera->Destroy();
				return true;
			}
			PositionCamera();
			return false;
		}

		void PositionCamera()
		{
			const FPropShot& Shot = Shots[Index];
			Camera->SetActorLocationAndRotation(Shot.Focus + Shot.CameraOffset, (-Shot.CameraOffset).Rotation());
			FramesAtShot = 0;
		}

		FAutomationTestBase& Test;
		FString Directory;
		TWeakObjectPtr<ACameraActor> Camera;
		TArray<FPropShot> Shots;
		int32 Index = 0;
		int32 FramesAtShot = 0;
		double Deadline = FPlatformTime::Seconds() + 180.0;
	};
}

bool FScapegoatPropArtCapture::RunTest(const FString& Parameters)
{
	FString Label;
	if (FParse::Value(FCommandLine::Get(), TEXT("SG34ACapture="), Label))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FCaptureProps(*this, Label));
	}
	return true;
}

#endif
