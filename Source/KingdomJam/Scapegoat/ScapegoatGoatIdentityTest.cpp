#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatGoatIdentityTest, "Scapegoat.GoatIdentity",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FCaptureGoatIdentity final : public IAutomationLatentCommand
	{
	public:
		explicit FCaptureGoatIdentity(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("No game viewport for the goat identity comparison."));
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
			if (!Controller || !Controller->GetPawn() || !World.HasBegunPlay())
			{
				return false;
			}
			const double Now = World.GetTimeSeconds();
			const FVector Plinth(-525, -435, 0);
			if (!Fixture)
			{
				constexpr TCHAR GoatPath[] = TEXT("/Game/Scapegoat/Art/Characters/Goat/");
				UStaticMesh* Source = LoadObject<UStaticMesh>(nullptr,
					*(FString(GoatPath) + TEXT("Meshes/SM_Goat.SM_Goat")));
				USkeletalMesh* Rig = LoadObject<USkeletalMesh>(nullptr,
					*(FString(GoatPath) + TEXT("Rig/SK_Goat.SK_Goat")));
				if (!Test.TestNotNull(TEXT("DevB static goat"), Source) || !Test.TestNotNull(TEXT("SG-21 skeletal goat"), Rig))
				{
					return true;
				}
				FParse::Value(FCommandLine::Get(), TEXT("GoatIdentity="), Label);
				ACharacter* Player = Cast<ACharacter>(Controller->GetPawn());
				if (!Test.TestNotNull(TEXT("The possessed goat character"), Player))
				{
					return true;
				}
				Player->GetCharacterMovement()->DisableMovement();
				Player->SetActorLocationAndRotation(Plinth + FVector(0, 0, 50), FRotator::ZeroRotator);
				if (AHUD* HUD = Controller->GetHUD())
				{
					HUD->bShowHUD = false;
				}
				Fixture = World.SpawnActor<AActor>();
				Fixture->SetActorEnableCollision(false);
				Static = NewObject<UStaticMeshComponent>(Fixture);
				Static->SetMobility(EComponentMobility::Movable);
				Static->SetStaticMesh(Source);
				Static->RegisterComponent();
				const FBox Bounds = Source->GetBoundingBox();
				const int32 LongAxis = Bounds.GetSize().X > Bounds.GetSize().Y ? 0 : 1;
				FVector Facing = FVector::ZeroVector;
				Facing[LongAxis] = FMath::Abs(Bounds.Min[LongAxis]) > FMath::Abs(Bounds.Max[LongAxis]) ? -1 : 1;
				Static->SetWorldLocationAndRotation(Plinth - FVector(0, 0, Bounds.Min.Z),
					FRotator(0, -Facing.Rotation().Yaw, 0));
				Skeletal = Player->GetMesh();
				UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr,
					*(FString(GoatPath) + TEXT("Animation/A_Goat_Idle.A_Goat_Idle")));
				Skeletal->PlayAnimation(Idle, false);
				Skeletal->SetPosition(0, false);
				Skeletal->bPauseAnims = true;
				Skeletal->RefreshBoneTransforms();
				Skeletal->SetVisibility(false);
				Test.AddInfo(FString::Printf(TEXT("Identity static bounds %s yaw %.0f; skeletal bounds %s"),
					*Bounds.ToString(), -Facing.Rotation().Yaw, *Rig->GetImportedBounds().GetBox().ToString()));
				Camera = World.SpawnActor<ACameraActor>();
				UCameraComponent* Lens = Camera->GetCameraComponent();
				Lens->SetFieldOfView(35.f);
				Lens->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Lens->PostProcessSettings.MotionBlurAmount = 0.f;
				Lens->PostProcessSettings.bOverride_AutoExposureMethod = true;
				Lens->PostProcessSettings.AutoExposureMethod = AEM_Manual;
				Lens->PostProcessSettings.bOverride_AutoExposureBias = true;
				Lens->PostProcessSettings.AutoExposureBias = 0.6f;
				Lens->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
				Lens->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
				Controller->SetViewTarget(Camera);
				PositionCamera(Plinth, false);
				ChangedAt = Now;
				return false;
			}
			if (Now - ChangedAt < .45)
			{
				return false;
			}
			if (bChangeFixture)
			{
				const bool bShowSkeletal = (Step % 2) == 1;
				Static->SetVisibility(!bShowSkeletal);
				Skeletal->SetVisibility(bShowSkeletal);
				PositionCamera(Plinth, Step >= 2);
				bChangeFixture = false;
				ChangedAt = Now;
				return false;
			}
			const FString Out = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG21A/Identity"));
			IFileManager::Get().MakeDirectory(*Out, true);
			if (Step == 4)
			{
				return true;
			}
			const TCHAR* Names[] = { TEXT("static-front"), TEXT("skeletal-front"), TEXT("static-quarter"), TEXT("skeletal-quarter") };
			FScreenshotRequest::RequestScreenshot(Out / (Label + TEXT("-") + Names[Step] + TEXT(".png")), false, false);
			// Keep the fixture stable until the screenshot has been rendered.
			bChangeFixture = true;
			++Step;
			ChangedAt = Now;
			return false;
		}

		void PositionCamera(const FVector& Plinth, bool bQuarter) const
		{
			const FVector Focus = Plinth + FVector(34, 0, 64);
			const FVector Offset = bQuarter ? FVector(217, 134, 5) : FVector(250, 0, 2);
			Camera->SetActorLocationAndRotation(Focus + Offset, (-Offset).Rotation());
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 30.0;
		AActor* Fixture = nullptr;
		UStaticMeshComponent* Static = nullptr;
		USkeletalMeshComponent* Skeletal = nullptr;
		ACameraActor* Camera = nullptr;
		FString Label = TEXT("goat");
		double ChangedAt = 0;
		int32 Step = 0;
		bool bChangeFixture = false;
	};
}

bool FScapegoatGoatIdentityTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCaptureGoatIdentity>(*this));
	return true;
}

#endif
