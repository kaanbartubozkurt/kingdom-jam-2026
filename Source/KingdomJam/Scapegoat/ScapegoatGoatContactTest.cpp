#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"
#include "ScapegoatPlayground.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatGoatContactTest, "Scapegoat.GoatContact",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	enum class EContactFixture { King, Guard, Crate, Barrel, Wall, MovingCrate, NearWall };
	const TCHAR* FixtureNames[] = { TEXT("king"), TEXT("guard"), TEXT("crate"), TEXT("barrel"),
		TEXT("wall"), TEXT("moving-crate"), TEXT("near-wall") };
	const FVector AttackStart(-620, -570, 52);

	void PlaceFighter(ACharacter& Fighter, const FVector& Position)
	{
		Fighter.SetActorLocationAndRotation(Position, FRotator(0, 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
		Fighter.GetCharacterMovement()->StopMovementImmediately();
		Fighter.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}

	AStaticMeshActor* AddContactProp(UWorld& World, const FVector& Location, const FVector& Scale, bool bMoving, bool bBarrel)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator, Params);
		UStaticMeshComponent* Body = Actor->GetStaticMeshComponent();
		Body->SetMobility(EComponentMobility::Movable);
		Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, bBarrel
			? TEXT("/Engine/BasicShapes/Cylinder.Cylinder") : TEXT("/Engine/BasicShapes/Cube.Cube")));
		Body->SetWorldScale3D(Scale);
		Body->SetCollisionProfileName(bMoving ? TEXT("PhysicsActor") : TEXT("BlockAll"));
		if (bMoving)
		{
			Body->SetSimulatePhysics(true);
			Body->SetMassOverrideInKg(NAME_None, 15.f);
		}
		return Actor;
	}

	double MeasureDepth(USkeletalMeshComponent& Mesh, const AActor& Target, bool bCylinder)
	{
		const FSkeletalMeshLODRenderData& LOD = Mesh.GetSkeletalMeshRenderData()->LODRenderData[0];
		FSkinWeightVertexBuffer& Weights = *Mesh.GetSkinWeightBuffer(0);
		TArray<FMatrix44f> RefToLocal;
		Mesh.CacheRefToLocalMatrices(RefToLocal);
		const ACharacter* Character = Cast<ACharacter>(&Target);
		const FBox Bounds = Character ? FBox(ForceInit) : CastChecked<AStaticMeshActor>(&Target)
			->GetStaticMeshComponent()->GetStaticMesh()->GetBoundingBox();
		double Depth = 0;
		for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
		{
			const FVector3f Position = Mesh.GetSkinnedVertexPosition(&Mesh, Index, LOD, Weights, RefToLocal);
			const FVector Point = Mesh.GetComponentTransform().TransformPosition(FVector(Position));
			if (Character)
			{
				const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
				const FVector Delta = Point - Capsule->GetComponentLocation();
				const double Radius = Capsule->GetScaledCapsuleRadius();
				const double Axis = Capsule->GetScaledCapsuleHalfHeight() - Radius;
				Depth = FMath::Max(Depth, Radius - FVector(Delta.X, Delta.Y, FMath::Max(0., FMath::Abs(Delta.Z) - Axis)).Length());
			}
			else
			{
				const FVector Local = Target.GetActorTransform().InverseTransformPosition(Point);
				const FVector Scale = Target.GetActorScale3D();
				const FVector Delta = (Local - Bounds.GetCenter()) * Scale;
				const FVector Half = Bounds.GetExtent() * Scale;
				const double XY = bCylinder ? Half.X - Delta.Size2D()
					: FMath::Min(Half.X - FMath::Abs(Delta.X), Half.Y - FMath::Abs(Delta.Y));
				Depth = FMath::Max(Depth, FMath::Min(XY, Half.Z - FMath::Abs(Delta.Z)));
			}
		}
		return Depth;
	}

	class FExerciseGoatContacts final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseGoatContacts(FAutomationTestBase& InTest) : Test(InTest)
		{
			FParse::Value(FCommandLine::Get(), TEXT("GoatIdentity="), Label);
		}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Goat contact test timed out at fixture %d."), Index));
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
		bool Exercise(UWorld& World)
		{
			AScapegoatPlayground* Mode = World.GetAuthGameMode<AScapegoatPlayground>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || Mode == OldRound.Get() || Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				return false;
			}
			const double Now = World.GetTimeSeconds();
			if (!bRestarted)
			{
				bRestarted = true;
				OldRound = Mode;
				Mode->RestartRound();
				return false;
			}
			if (!Camera && Now > .18)
			{
				Camera = World.SpawnActor<ACameraActor>();
				Camera->GetCameraComponent()->SetFieldOfView(45.f);
				Camera->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Camera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0;
				const FVector Focus = AttackStart + FVector(87, 0, 20);
				Camera->SetActorLocationAndRotation(Focus + FVector(70, 315, 60), FVector(-70, -315, -60).Rotation());
				Controller->SetViewTarget(Camera);
				if (AHUD* HUD = Controller->GetHUD())
				{
					HUD->bShowHUD = false;
				}
				SetUp(*Mode, *Goat, *Controller);
			}
			if (!Target)
			{
				return false;
			}
			const bool bSprint = (Index % 2) != 0;
			const double Age = Now - Started;
			if (Age > .16 && !bAttacked)
			{
				bAttacked = true;
				PressedAt = Now;
				Goat->GetCharacterMovement()->Velocity = bSprint ? FVector(760, 0, 0) : FVector::ZeroVector;
				if (Fixture() == EContactFixture::MovingCrate)
				{
					CastChecked<AStaticMeshActor>(Target)->GetStaticMeshComponent()->SetPhysicsLinearVelocity(FVector(-180, 0, 0));
				}
				if (bSprint)
				{
					Key(*Controller, EKeys::LeftShift, true);
				}
				Mode->TryHeadbutt();
			}
			if (bAttacked)
			{
				const double AttackAge = Now - PressedAt;
				const int32 Hits = Audio->GetEffectCount(EScapegoatCue::Headbutt) - InitialCues;
				if (AttackAge <= .235)
				{
					if (bSprint)
					{
						Goat->DoMove(0.f, 1.f);
					}
					Depth = FMath::Max(Depth, MeasureDepth(*Goat->GetMesh(), *Target, Fixture() == EContactFixture::Barrel));
					Travel = FMath::Max(Travel, Goat->GetActorLocation().X - AttackStart.X);
					if (!bCaptured && ((Label == TEXT("Before") && AttackAge >= .085)
						|| (Label != TEXT("Before") && Hits > 0) || AttackAge >= .145))
					{
						bCaptured = true;
						ContactAt = AttackAge;
						Capture();
					}
				}
				if (AttackAge > .70)
				{
					Key(*Controller, EKeys::LeftShift, false);
					const FString Case = Name();
					Test.AddInfo(FString::Printf(TEXT("SG21A %s %s: cues %d, frame %.1f ms, mesh penetration %.2f cm, approach %.2f cm"),
						*Label, *Case, Hits, ContactAt * 1000, Depth, Travel));
					if (Label != TEXT("Before"))
					{
						Test.TestEqual(*FString::Printf(TEXT("%s resolves one contact"), *Case), Hits, 1);
						Test.TestTrue(*FString::Printf(TEXT("%s has no deep mesh penetration"), *Case), Depth <= 6.0);
					}
					if (++Index == 2 * UE_ARRAY_COUNT(FixtureNames))
					{
						return true;
					}
					SetUp(*Mode, *Goat, *Controller);
				}
			}
			return false;
		}

		EContactFixture Fixture() const { return static_cast<EContactFixture>(Index / 2); }

		FString Name() const
		{
			return FString(FixtureNames[Index / 2]) + (Index % 2 ? TEXT("-sprint") : TEXT("-standing"));
		}

		void Capture() const
		{
			const FString Out = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG21A/Contact"));
			IFileManager::Get().MakeDirectory(*Out, true);
			FScreenshotRequest::RequestScreenshot(Out / (Label + TEXT("-") + Name() + TEXT(".png")), false, false);
		}

		static void Key(APlayerController& Controller, FKey KeyName, bool bDown)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, KeyName,
				bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		}

		void SetUp(AScapegoatPlayground& Mode, AKingdomJamCharacter& Goat, APlayerController& Controller)
		{
			UWorld& World = *Mode.GetWorld();
			for (AActor* Prop : Props)
			{
				Prop->Destroy();
			}
			Props.Reset();
			ACharacter& King = *const_cast<AScapegoatKing*>(Mode.GetKing());
			ACharacter& Guard = *const_cast<ACharacter*>(Mode.GetGuard());
			// Keep the character fixtures in the lane while retaining the actual
			// capsule, strike response and knockback. The moving crate tests relative motion.
			King.GetCharacterMovement()->MaxAcceleration = 0.f;
			Guard.GetCharacterMovement()->MaxAcceleration = 0.f;
			PlaceFighter(King, FVector(730, 532, 91));
			PlaceFighter(Guard, FVector(530, 495, 90));
			const FVector Floor = AttackStart - FVector(0, 0, AttackStart.Z);
			switch (Fixture())
			{
			case EContactFixture::King:
				PlaceFighter(King, Floor + FVector(133, 0, 91));
				Target = &King;
				break;
			case EContactFixture::Guard:
				PlaceFighter(Guard, Floor + FVector(130, 0, 90));
				Target = &Guard;
				break;
			case EContactFixture::Crate:
			case EContactFixture::MovingCrate:
				Target = Props.Add_GetRef(AddContactProp(World,
					Floor + FVector(Fixture() == EContactFixture::MovingCrate ? 157 : 133, 0, 34),
					FVector(.66), true, false));
				break;
			case EContactFixture::Barrel:
				Target = Props.Add_GetRef(AddContactProp(World, Floor + FVector(133, 0, 40), FVector(.66, .66, .79), true, true));
				break;
			case EContactFixture::Wall:
				Target = Props.Add_GetRef(AddContactProp(World, Floor + FVector(120, 0, 91), FVector(.12, 1.65, 1.8), false, false));
				break;
			case EContactFixture::NearWall:
				PlaceFighter(King, Floor + FVector(130, 0, 91));
				Target = &King;
				Props.Add(AddContactProp(World, Floor + FVector(188, 0, 91), FVector(.12, 1.65, 1.8), false, false));
				break;
			}
			PlaceFighter(Goat, AttackStart);
			Goat.SetActorRotation(FRotator::ZeroRotator);
			Controller.SetControlRotation(FRotator::ZeroRotator);
			Audio = Mode.FindComponentByClass<UScapegoatAudio>();
			InitialCues = Audio->GetEffectCount(EScapegoatCue::Headbutt);
			Started = World.GetTimeSeconds();
			Depth = Travel = ContactAt = 0;
			bAttacked = bCaptured = false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 85.;
		TWeakObjectPtr<AScapegoatPlayground> OldRound;
		TArray<AActor*> Props;
		FString Label = TEXT("After");
		ACameraActor* Camera = nullptr;
		AActor* Target = nullptr;
		UScapegoatAudio* Audio = nullptr;
		double Started = 0;
		double PressedAt = 0;
		double Depth = 0;
		double Travel = 0;
		double ContactAt = 0;
		int32 Index = 0;
		int32 InitialCues = 0;
		bool bRestarted = false;
		bool bAttacked = false;
		bool bCaptured = false;
	};
}

bool FScapegoatGoatContactTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FExerciseGoatContacts>(*this));
	return true;
}

#endif
