#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "KingdomJamCharacter.h"
#include "PhysicsEngine/BodyInstance.h"
#include "ScapegoatFullGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatPhysicalPropArtTest, "Scapegoat.PhysicalPropArt",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
	struct FBanquetPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Body;
		FVector Rest;
	};

	class FCheckPhysicalPropArt final : public IAutomationLatentCommand
	{
	public:
		explicit FCheckPhysicalPropArt(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("Timed out validating SG-34A props on the courtyard"));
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
		enum class EStep { Begin, Rest, Scatter, Restart };

		static void Tap(APlayerController& Controller, const FKey& Key)
		{
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Pressed, 1.f, false, FPlatformTime::Cycles64()));
			Controller.InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		}

		TArray<FBanquetPiece> CheckProps(UWorld& World)
		{
			TMap<FName, int32> Counts;
			TArray<FBanquetPiece> Banquet;
			for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
			{
				TInlineComponentArray<UStaticMeshComponent*> Meshes(*Actor);
				for (const UStaticMeshComponent* Visual : Meshes)
				{
					if (Visual->GetFName() != TEXT("ScapegoatPropArt"))
					{
						continue;
					}
					UStaticMeshComponent* Body = Actor->GetStaticMeshComponent();
					const FName Mesh = Visual->GetStaticMesh()->GetFName();
					++Counts.FindOrAdd(Mesh);
					const FString Label = Mesh.ToString() + TEXT(" on ") + Actor->GetName();
					Test.TestTrue(Label + TEXT(" has one visible mesh on a simulated gameplay root"),
						!Body->GetVisibleFlag() && Visual->GetVisibleFlag() && Visual->GetAttachParent() == Body
						&& Actor->GetRootComponent() == Body && Body->IsSimulatingPhysics());
					Test.TestTrue(Label + TEXT(" retains CCD and hit events"),
						Body->BodyInstance.bUseCCD && Body->BodyInstance.bNotifyRigidBodyCollision && Body->OnComponentHit.IsBound());
					Test.TestTrue(Label + TEXT(" retains blocking PhysicsBody collision"),
						Body->GetCollisionObjectType() == ECC_PhysicsBody
						&& Body->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block
						&& Body->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block);
					const FBoxSphereBounds Target = Body->GetStaticMesh()->GetBounds();
					const FBoxSphereBounds Fit = Visual->GetStaticMesh()->GetBounds().TransformBy(Visual->GetRelativeTransform());
					Test.TestTrue(Label + TEXT(" art is centered in body space and aligned with its base"),
						Fit.Origin.Equals(Target.Origin, 0.02) && Fit.BoxExtent.Equals(Target.BoxExtent, 0.02));
					for (const UStaticMeshComponent* Child : Meshes)
					{
						if (Child != Body)
						{
							Test.TestTrue(Label + TEXT(" has collisionless presentation"),
								Child->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Child->GetGenerateOverlapEvents()
								&& !Child->IsSimulatingPhysics() && !Child->BodyInstance.bNotifyRigidBodyCollision);
						}
						if (Child->GetFName() == TEXT("ScapegoatWaterBadge"))
						{
							Test.TestTrue(Label + TEXT(" keeps its water state color"), Child->GetMaterial(0) == Body->GetMaterial(0));
						}
					}
					if (Mesh == TEXT("SM_WoodenChair") || Mesh == TEXT("SM_WoodenPlate")
						|| Mesh == TEXT("SM_Bread") || Mesh == TEXT("SM_RoastedChicken"))
					{
						Banquet.Add({Body, Body->GetComponentLocation()});
					}
				}
			}
			Test.TestEqual(TEXT("One physical chair"), Counts.FindRef(TEXT("SM_WoodenChair")), 1);
			Test.TestEqual(TEXT("Two physical plates"), Counts.FindRef(TEXT("SM_WoodenPlate")), 2);
			Test.TestEqual(TEXT("One physical loaf"), Counts.FindRef(TEXT("SM_Bread")), 1);
			Test.TestEqual(TEXT("One physical roast"), Counts.FindRef(TEXT("SM_RoastedChicken")), 1);
			Test.TestEqual(TEXT("Both wooden mugs"), Counts.FindRef(TEXT("SM_WoodenMug")), 2);
			Test.TestEqual(TEXT("Both water barrels use water barrel art"), Counts.FindRef(TEXT("SM_WaterBarrel")), 2);
			Test.TestTrue(TEXT("Courtyard, duel and toast tables use table art"), Counts.FindRef(TEXT("SM_WoodenTable")) >= 3);
			Test.TestTrue(TEXT("The three SG-30B crate pairs use crate art"), Counts.FindRef(TEXT("SM_WoodenCrate")) >= 6);
			return Banquet;
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Goat || !Mode->GetCeremonyTable() || Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				return false;
			}
			const double Elapsed = 180.0 - Mode->GetTimeRemaining();
			switch (Step)
			{
			case EStep::Begin:
				OldMode = Mode;
				Tap(*Controller, EKeys::R);
				Step = EStep::Rest;
				break;
			case EStep::Rest:
				if (OldMode.Get() != Mode && Elapsed >= 2.0)
				{
					Test.TestEqual(TEXT("Toast is still in Act I"), Mode->GetFestivalDay(), 1);
					Test.TestFalse(TEXT("The banquet settles without spoiling the toast"), Mode->WasCeremonySpoiled());
					OriginalBanquet = CheckProps(World);
					const FVector Center = Mode->GetCeremonyTable()->GetActorLocation();
					const double GoatHeight = Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0;
					Goat->SetActorLocation(FVector(Center.X, Center.Y - 130.0, GoatHeight), false, nullptr, ETeleportType::TeleportPhysics);
					Goat->GetCharacterMovement()->StopMovementImmediately();
					Controller->SetControlRotation(FRotator(0.0, 90.0, 0.0));
					Tap(*Controller, EKeys::LeftMouseButton);
					OldMode = Mode;
					Step = EStep::Scatter;
				}
				break;
			case EStep::Scatter:
				if (Elapsed >= 3.8)
				{
					int32 Scattered = 0;
					for (const FBanquetPiece& Piece : OriginalBanquet)
					{
						if (Piece.Body.IsValid() && FVector::Dist(Piece.Rest, Piece.Body->GetComponentLocation()) > 52.0)
						{
							++Scattered;
						}
					}
					Test.AddInfo(FString::Printf(TEXT("Headbutt scattered %d of five additional banquet props"), Scattered));
					Test.TestTrue(TEXT("Headbutt moves loose banquet pieces"), Scattered > 0);
					Test.TestTrue(TEXT("Headbutt triggers the existing toast sabotage"), Mode->WasCeremonySpoiled());
					Tap(*Controller, EKeys::R);
					Step = EStep::Restart;
				}
				break;
			case EStep::Restart:
				if (OldMode.Get() != Mode && Elapsed >= 2.0)
				{
					Test.TestEqual(TEXT("Restart restores Act I"), Mode->GetFestivalDay(), 1);
					Test.TestFalse(TEXT("Restart restores a fresh toast"), Mode->WasCeremonySpoiled());
					Test.TestFalse(TEXT("Restart clears dousing"), Mode->IsFireDoused());
					const TArray<FBanquetPiece> Fresh = CheckProps(World);
					for (const FBanquetPiece& Piece : OriginalBanquet)
					{
						Test.TestTrue(TEXT("Previous prop no longer participates in physics"),
							!Piece.Body.IsValid() || !Piece.Body->IsRegistered());
						Test.TestTrue(TEXT("A fresh piece settles back at the previous starting position"),
							Fresh.ContainsByPredicate([&Piece](const FBanquetPiece& New)
							{
								return FVector::Dist(Piece.Rest, New.Rest) < 3.0
									&& New.Body.IsValid() && New.Body->GetPhysicsLinearVelocity().Size() < 3.0;
							}));
					}
					return true;
				}
				break;
			}
			return false;
		}

		FAutomationTestBase& Test;
		TWeakObjectPtr<AScapegoatFullGame> OldMode;
		TArray<FBanquetPiece> OriginalBanquet;
		EStep Step = EStep::Begin;
		double Deadline = FPlatformTime::Seconds() + 90.0;
	};
}

bool FScapegoatPhysicalPropArtTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FCheckPhysicalPropArt(*this));
	return true;
}

#endif
