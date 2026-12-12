#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatSprintImpactTest, "Scapegoat.SprintImpact",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	class FExerciseSprintImpact final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseSprintImpact(FAutomationTestBase& InTest) : Test(InTest)
		{
			FParse::Value(FCommandLine::Get(), TEXT("SG26ContactEvidence="), EvidenceSet);
		}
		~FExerciseSprintImpact() override
		{
			if (AScapegoatFullGame* Mode = SampledMode.Get())
			{
				Mode->OnGoatContactSample.Remove(ContactHandle);
			}
		}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("Sprint impact fixture timed out"));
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
		struct FApproach
		{
			const TCHAR* Label;
			bool bGuard;
			bool bSprint;
			double LateralOffset;
			double ClickDistance;
			double AimTurn;
			double TargetYaw = 180.;
			bool bStationary = false;
			bool bMovingTarget = false;
		};

		static void Input(APlayerController& Controller, const FKey& Key, EInputEvent Event)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, Event,
				Event == IE_Released ? 0.f : 1.f, false, FPlatformTime::Cycles64()));
		}

		static void Place(ACharacter& Character, const FVector& Position, double Yaw)
		{
			Character.SetActorLocationAndRotation(Position, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
		}

		static void AppendPose(FString& Obj, const TCHAR* Name, USkeletalMeshComponent& Visual, uint32& Offset)
		{
			const FSkeletalMeshLODRenderData& LOD = Visual.GetSkeletalMeshRenderData()->LODRenderData[0];
			const FSkinWeightVertexBuffer& Weights = *Visual.GetSkinWeightBuffer(0);
			TArray<FMatrix44f> RefToLocal;
			Visual.CacheRefToLocalMatrices(RefToLocal);
			Obj += FString::Printf(TEXT("o %s\n"), Name);
			for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
			{
				const FVector Local(Visual.GetSkinnedVertexPosition(&Visual, Index, LOD, Weights, RefToLocal));
				const FVector World = Visual.GetComponentTransform().TransformPosition(Local);
				Obj += FString::Printf(TEXT("v %.4f %.4f %.4f\n"), World.X, World.Y, World.Z);
			}
			TArray<uint32> Triangles;
			LOD.MultiSizeIndexContainer.GetIndexBuffer(Triangles);
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				Obj += FString::Printf(TEXT("f %u %u %u\n"), Offset + Triangles[Index] + 1,
					Offset + Triangles[Index + 1] + 1, Offset + Triangles[Index + 2] + 1);
			}
			Offset += LOD.GetNumVertices();
		}

		void CapturePose(UWorld& World, APlayerController& Controller, const ACharacter& Goat, const ACharacter& Target, int32 Frame)
		{
			const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG26A") / EvidenceSet);
			IFileManager::Get().MakeDirectory(*Dir, true);
			const FString Prefix = Dir / FString::Printf(TEXT("approach-%d-frame-%03d"), Pass, Frame);
			const FVector Goal = Target.GetActorLocation();
			const FVector Horn = Goat.GetMesh()->GetSocketLocation(TEXT("horn_contact"));
			FString Obj = FString::Printf(TEXT("# Goat root %s target root %s horn %s\n"), *Goat.GetActorLocation().ToCompactString(),
				*Goal.ToCompactString(), *Horn.ToCompactString());
			uint32 Offset = 0;
			AppendPose(Obj, TEXT("Goat"), *Goat.GetMesh(), Offset);
			AppendPose(Obj, TEXT("Target"), *Target.GetMesh(), Offset);
			FFileHelper::SaveStringToFile(Obj, *(Prefix + TEXT(".obj")));
			if (Frame == -1 || Frame == 5 || Frame == 8 || Frame == 12 || Frame == 16 || Frame == 24 || Frame == 50 || Frame == 69)
			{
				if (!Camera.IsValid())
				{
					Camera = World.SpawnActor<ACameraActor>();
					Controller.SetViewTarget(Camera.Get());
				}
				const FVector Focus = (Horn + Goal) * .5;
				const FVector View = FVector(-74, Pass % 2 == 0 ? -272. : 272., 60.);
				Camera->SetActorLocationAndRotation(Focus + View, (-View).Rotation());
				FScreenshotRequest::RequestScreenshot(Prefix + TEXT(".png"), false, false);
			}
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetKing() || !Mode->GetGuard() || (StartedAt < 0. && Mode->GetDayElapsed() < .6))
			{
				return false;
			}
			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			AScapegoatGuard* Guard = Cast<AScapegoatGuard>(const_cast<ACharacter*>(Mode->GetGuard()));
			if (!Test.TestNotNull(TEXT("The default festival uses the playable guard"), Guard))
			{
				return true;
			}
			const FApproach& Approach = Approaches[Pass];
			ACharacter& Target = Approach.bGuard ? static_cast<ACharacter&>(*Guard) : King;
			ACharacter& Bystander = Approach.bGuard ? static_cast<ACharacter&>(King) : *Guard;
			const double Now = World.GetTimeSeconds();
			const FVector Mark(-490, -570, Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.);
			const FVector Start(Mark.X - (Approach.bStationary ? 124. : 435.), Mark.Y + Approach.LateralOffset, 52.);
			if (StartedAt < 0.)
			{
				Place(Target, Mark, Approach.TargetYaw);
				TargetAcceleration = Target.GetCharacterMovement()->MaxAcceleration;
				if (!Approach.bMovingTarget)
				{
					// Hold the intended facing while the player's approach comes from normal input.
					Target.GetCharacterMovement()->MaxAcceleration = 0.f;
				}
				Place(Bystander, FVector(710, -540, 93), 180.);
				Place(*Goat, Start, 0.);
				Controller->SetControlRotation(FRotator(-7, 0, 0));
				SampledMode = Mode;
				ContactHandle = Mode->OnGoatContactSample.AddLambda([this, &Target](const FHitResult& Hit, FName, const FVector&, float, double)
				{
					bConnected |= Hit.GetActor() == &Target;
				});
				StartedAt = Now;
				if (!Approach.bStationary)
				{
					Input(*Controller, EKeys::W, IE_Pressed);
				}
				if (Approach.bSprint)
				{
					Input(*Controller, EKeys::LeftShift, IE_Pressed);
				}
				return false;
			}

			if (FiredAt < 0. && (Approach.bStationary ? Now - StartedAt >= .20
				: Target.GetActorLocation().X - Goat->GetActorLocation().X <= Approach.ClickDistance || Now - StartedAt > 1.8))
			{
				if (!EvidenceSet.IsEmpty())
				{
					CapturePose(World, *Controller, *Goat, Target, -1);
				}
				FiredAt = Now;
				SpeedAtPress = Goat->GetVelocity().Size2D();
				Controller->SetControlRotation(FRotator(-7, Approach.AimTurn, 0));
				Input(*Controller, EKeys::LeftMouseButton, IE_Pressed);
				Input(*Controller, EKeys::LeftMouseButton, IE_Released);
			}
			if (!EvidenceSet.IsEmpty() && FiredAt >= 0. && Now > FiredAt)
			{
				const int32 Frame = FMath::RoundToInt((Now - FiredAt) * 60.);
				if (Frame <= 24 || Frame == 35 || Frame == 50 || Frame == 69)
				{
					CapturePose(World, *Controller, *Goat, Target, Frame);
				}
			}
			if (FiredAt >= 0. && Now - FiredAt >= .27 && !bSampled)
			{
				bSampled = true;
				Input(*Controller, EKeys::W, IE_Released);
				Input(*Controller, EKeys::LeftShift, IE_Released);
				const bool bRagdoll = Approach.bGuard ? Guard->IsGuardRagdoll() : King.IsRoyalRagdoll();
				Test.AddInfo(FString::Printf(TEXT("SG-26A %s: %.0f cm/s from movement input, contact=%d down=%d ragdoll=%d"),
					Approach.Label, SpeedAtPress, bConnected, Mode->IsCharacterDown(Target), bRagdoll));
				Test.TestTrue(Approach.Label, bConnected && (Approach.bSprint
					? SpeedAtPress > 620. && Mode->IsCharacterDown(Target) && (Approach.bMovingTarget ? !bRagdoll : bRagdoll)
					: SpeedAtPress <= 520. && !Mode->IsCharacterDown(Target)));
			}
			if (FiredAt >= 0. && Now - FiredAt > 2.2)
			{
				Target.GetCharacterMovement()->MaxAcceleration = TargetAcceleration;
				Mode->OnGoatContactSample.Remove(ContactHandle);
				if (++Pass == UE_ARRAY_COUNT(Approaches))
				{
					return true;
				}
				StartedAt = FiredAt = -1.;
				bSampled = bConnected = false;
			}
			return false;
		}

		static constexpr FApproach Approaches[] = {
			{ TEXT("Walking contact leaves the king standing"), false, false, 0., 143., 0. },
			{ TEXT("Sprint with a late diagonal aim knocks the king down"), false, true, 44., 151., -1.5 },
			{ TEXT("An off-centre sprint knocks the guard down from the rear"), true, true, -32., 147., 0., 0. },
			{ TEXT("A sprint across the king's flank knocks him down"), false, true, -39., 145., 3., 90. },
			{ TEXT("Standing headbutt leaves the guard standing"), true, false, 0., 0., 0., 90., true },
			{ TEXT("A sprint catches the moving guard and cover checks the fall"), true, true, 104., 145., 5., 180., false, true }
		};
		FAutomationTestBase& Test;
		FString EvidenceSet;
		TWeakObjectPtr<ACameraActor> Camera;
		TWeakObjectPtr<AScapegoatFullGame> SampledMode;
		FDelegateHandle ContactHandle;
		const double Deadline = FPlatformTime::Seconds() + 45.;
		int32 Pass = 0;
		double StartedAt = -1.;
		double FiredAt = -1.;
		double SpeedAtPress = 0.;
		float TargetAcceleration = 0.f;
		bool bSampled = false;
		bool bConnected = false;
	};
}

bool FScapegoatSprintImpactTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FExerciseSprintImpact>(*this));
	return true;
}

#endif
