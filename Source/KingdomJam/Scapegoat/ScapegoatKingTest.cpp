#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"
#include "ScapegoatPlayground.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatRoyalCharacterTest, "Scapegoat.RoyalCharacter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ScapegoatKingFixtures
{
	const FVector KingMark(-487, -570, 91);
	const FVector StrikeMark(-690, -588, 91);

	class FExerciseRoyalCharacter final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseRoyalCharacter(FAutomationTestBase& InTest) : Test(InTest) {}
		~FExerciseRoyalCharacter() override
		{
			if (AScapegoatPlayground* Mode = SampleMode.Get())
			{
				Mode->OnGoatContactSample.RemoveAll(this);
			}
		}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("SG-22 timed out at test stage %d"), int32(Stage)));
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
		enum class EStage { Start, Front, Side, Walk, Run, Speech, Angry, Celebrate, Light, Strong, Reverse,
			Glancing, Wall, Props, FlankProp, MissingPhysics, Pursuit, Obstructed, Restart, Done };

		static void Place(ACharacter& Character, FVector Position, float Yaw)
		{
			Character.SetActorLocationAndRotation(Position, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
			Character.GetCharacterMovement()->StopMovementImmediately();
			Character.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}

		void Capture(const TCHAR* Filename) const
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("SG22Capture")))
			{
				FString Label;
				FParse::Value(FCommandLine::Get(), TEXT("SG22AEvidence="), Label);
				const FString Folder = (Label == TEXT("Before") || Label == TEXT("After"))
					? TEXT("SG22A/Evidence/Unreal-") + Label : TEXT("SG22/Evidence");
				const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / Folder);
				IFileManager::Get().MakeDirectory(*Dir, true);
				FScreenshotRequest::RequestScreenshot(Dir / Filename, false, false);
			}
		}

		void Advance(EStage Next, double Now)
		{
			Stage = Next;
			StageAt = Now;
			bFired = false;
			bSawPhysics = false;
			bCheckedDamage = false;
			bScreenshot = false;
			bGameplayScreenshot = false;
			bLeftGround = false;
			MaxJointGap = 0;
			MinPelvis = 10000;
		}

		bool Playing(UScapegoatKingAnimation& Animation, EScapegoatKingAction Action) const
		{
			return Animation.IsPlayingSlotAnimation(Animation.Actions.FindRef(Action), Animation.ActionSlot);
		}

		void MeasureRenderedContact(const FHitResult& Hit, FName Bone, const FVector& Horn, float Radius, double Age)
		{
			const AScapegoatKing* Royal = Cast<AScapegoatKing>(Hit.GetActor());
			if (!Royal || (Stage != EStage::Light && Stage != EStage::Strong && Stage != EStage::Reverse))
			{
				return;
			}
			USkeletalMeshComponent& KingMesh = *Royal->GetMesh();
			const FSkeletalMeshLODRenderData& LOD = KingMesh.GetSkeletalMeshRenderData()->LODRenderData[0];
			if (!Test.TestNotNull(TEXT("Cooked king contact can read its LOD0 positions"), LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData()))
			{
				return;
			}
			const FSkinWeightVertexBuffer& Weights = *KingMesh.GetSkinWeightBuffer(0);
			TArray<FMatrix44f> RefToLocal;
			KingMesh.CacheRefToLocalMatrices(RefToLocal);
			TArray<FVector> Vertices;
			Vertices.Reserve(LOD.GetNumVertices());
			for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
			{
				const FVector3f Position = KingMesh.GetSkinnedVertexPosition(&KingMesh, Index, LOD, Weights, RefToLocal);
				Vertices.Add(KingMesh.GetComponentTransform().TransformPosition(FVector(Position)));
			}
			TArray<uint32> Triangles;
			LOD.MultiSizeIndexContainer.GetIndexBuffer(Triangles);
			double Distance = TNumericLimits<double>::Max();
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				const FVector Closest = FMath::ClosestPointOnTriangleToPoint(Horn, Vertices[Triangles[Index]],
					Vertices[Triangles[Index + 1]], Vertices[Triangles[Index + 2]]);
				Distance = FMath::Min(Distance, FVector::DistSquared(Horn, Closest));
			}
			const double Gap = FMath::Sqrt(Distance) - Radius;
			Test.TestTrue(TEXT("A centered horn probe meets the rendered king on the impact tick"), Gap >= -.35 && Gap < 1.5);
			Test.AddInfo(FString::Printf(TEXT("SG-22A impact tick %s %s at %.1f ms: probe %.2f cm to mesh, radius %.2f cm, surface gap %.2f cm"),
				Stage == EStage::Light ? TEXT("standing") : Stage == EStage::Strong ? TEXT("sprint-front") : TEXT("sprint-back"),
				*Bone.ToString(), Age * 1000., FMath::Sqrt(Distance), Radius, Gap));
			Capture(Stage == EStage::Light ? TEXT("08-impact-tick-standing.png") : Stage == EStage::Strong
				? TEXT("09-impact-tick-sprint-front.png") : TEXT("10-impact-tick-sprint-back.png"));
		}

		void ViewKing(const FVector& Position, const FVector& Offset) const
		{
			Camera->SetActorLocationAndRotation(Position + Offset, (-Offset).Rotation());
		}

		AStaticMeshActor* AddFixture(UWorld& World, FVector Centre, FVector Scale, bool bProp)
		{
			AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
			UStaticMeshComponent* Shape = Actor->GetStaticMeshComponent();
			Shape->SetMobility(EComponentMobility::Movable);
			Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Shape->SetWorldScale3D(Scale);
			Shape->SetCollisionProfileName(bProp ? TEXT("PhysicsActor") : TEXT("BlockAll"));
			Shape->SetSimulatePhysics(bProp);
			return Actor;
		}

		void PrepareHit(AScapegoatPlayground& Mode, AScapegoatKing& King, AKingdomJamCharacter& Goat,
			APlayerController& Controller, bool bSprint, bool bRear)
		{
			const FVector Target = Stage == EStage::Glancing ? StrikeMark + FVector(0, 45, 0) : StrikeMark;
			Place(King, Target, bRear ? 0.f : 180.f);
			King.GetCharacterMovement()->MaxAcceleration = 0.f;
			King.GetCharacterMovement()->bOrientRotationToMovement = false;
			Place(Goat, StrikeMark - FVector(131, 0, 39), 0);
			Controller.SetControlRotation(FRotator::ZeroRotator);
			Goat.GetCharacterMovement()->Velocity = bSprint ? FVector(760, 0, 0) : FVector::ZeroVector;
			Audio = Mode.FindComponentByClass<UScapegoatAudio>();
			ContactCues = Audio->GetEffectCount(EScapegoatCue::Headbutt);
			Mode.TryHeadbutt();
			bFired = true;
			ViewKing(StrikeMark + FVector(16, 0, -31), FVector(-98, 222, 130));
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatPlayground* Mode = World.GetAuthGameMode<AScapegoatPlayground>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			AScapegoatKing* King = Mode ? const_cast<AScapegoatKing*>(Mode->GetKing()) : nullptr;
			if (!King || !Goat || Mode == PreviousRound.Get() || Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				return false;
			}
			UScapegoatKingAnimation* Anim = Cast<UScapegoatKingAnimation>(King->GetMesh()->GetAnimInstance());
			if (!Test.TestNotNull(TEXT("The real king uses ABP_King"), Anim))
			{
				return true;
			}
			const double Now = World.GetTimeSeconds();
			const double Age = Now - StageAt;
			switch (Stage)
			{
			case EStage::Start:
				PreviousRound = Mode;
				Mode->RestartRound();
				Advance(EStage::Front, 0);
				break;
			case EStage::Front:
				if (!Camera && Now > .18)
				{
					SampleMode = Mode;
					Mode->OnGoatContactSample.AddRaw(this, &FExerciseRoyalCharacter::MeasureRenderedContact);
					// Use a clean impact lane. The festival suite separately exercises guard pursuit and relay.
					for (const ACharacter* Guard : { Mode->GetGuard(), Mode->GetSecondGuard() })
					{
						if (ACharacter* Fighter = const_cast<ACharacter*>(Guard))
						{
							const float Y = Guard == Mode->GetGuard() ? 260.f : 420.f;
							Place(*Fighter, FVector(590, Y, 90), 0);
							Fighter->GetCharacterMovement()->DisableMovement();
						}
					}
					Place(*King, KingMark, 180);
					King->GetCharacterMovement()->MaxAcceleration = 0.f;
					Test.TestTrue(TEXT("King collision and source height use centimetres"),
						King->GetMesh()->GetSkeletalMeshAsset()->GetImportedBounds().BoxExtent.Z > 90.f);
					Test.TestEqual(TEXT("All nine action clips are set on ABP_King"), Anim->Actions.Num(), 9);
					Camera = World.SpawnActor<ACameraActor>();
					Camera->GetCameraComponent()->SetFieldOfView(47.f);
					Camera->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
					Camera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0;
					Controller->SetViewTarget(Camera);
					if (AHUD* HUD = Controller->GetHUD())
					{
						HUD->bShowHUD = false;
					}
					ViewKing(King->GetActorLocation(), FVector(-445, 0, 23));
					StageAt = Now;
				}
				if (Camera && Age > .40)
				{
					Capture(TEXT("01-front.png"));
					Advance(EStage::Side, Now);
				}
				break;
			case EStage::Side:
				ViewKing(King->GetActorLocation(), FVector(-13, 409, 25));
				if (Age > .32)
				{
					Capture(TEXT("02-side.png"));
					Place(*King, FVector(-420, -590, 91), 0);
					Advance(EStage::Walk, Now);
				}
				break;
			case EStage::Walk:
			case EStage::Run:
			{
				const bool bRun = Stage == EStage::Run;
				UCharacterMovementComponent& Move = *King->GetCharacterMovement();
				Move.MaxAcceleration = 2048.f;
				Move.MaxWalkSpeed = bRun ? 295.f : 140.f;
				King->AddMovementInput(FVector::ForwardVector);
				ViewKing(King->GetActorLocation(), FVector(280, -165, 105));
				if (Age > .43)
				{
					Test.TestTrue(bRun ? TEXT("Run samples the moving king gait") : TEXT("Walk samples the moving king gait"),
						bRun ? Anim->GroundGait > 1.65f : FMath::IsNearlyEqual(Anim->GroundGait, 1.f, .2f));
					Capture(bRun ? TEXT("04-run.png") : TEXT("03-walk.png"));
					Advance(bRun ? EStage::Speech : EStage::Run, Now);
				}
				break;
			}
			case EStage::Speech:
			case EStage::Angry:
			case EStage::Celebrate:
			{
				const EScapegoatKingAction Action = Stage == EStage::Speech ? EScapegoatKingAction::Speech
					: Stage == EStage::Angry ? EScapegoatKingAction::Angry : EScapegoatKingAction::Celebration;
				if (!bFired)
				{
					bFired = true;
					King->GetCharacterMovement()->MaxAcceleration = 0.f;
					King->GetCharacterMovement()->StopMovementImmediately();
					ViewKing(King->GetActorLocation(), FVector(385, -100, 34));
					Anim->StopSlotAnimation(0.f, Anim->ActionSlot);
					King->PresentRoyalAction(Action);
					Test.TestTrue(TEXT("The selected royal gesture starts on KingAction"), Playing(*Anim, Action));
				}
				if (Age > .47)
				{
					Capture(Stage == EStage::Speech ? TEXT("05-speech.png") : Stage == EStage::Angry
						? TEXT("06-frustration.png") : TEXT("07-celebration.png"));
					Advance(Stage == EStage::Speech ? EStage::Angry : Stage == EStage::Angry ? EStage::Celebrate : EStage::Light, Now);
				}
				break;
			}
			case EStage::Light:
			case EStage::Strong:
			case EStage::Reverse:
			case EStage::Glancing:
			case EStage::Wall:
			case EStage::Props:
			case EStage::FlankProp:
			case EStage::MissingPhysics:
			case EStage::Pursuit:
			case EStage::Obstructed:
			case EStage::Restart:
			{
				const bool bLight = Stage == EStage::Light;
				const bool bGlancing = Stage == EStage::Glancing;
				const bool bChecked = Stage == EStage::Wall || Stage == EStage::Props;
				const bool bFlankProp = Stage == EStage::FlankProp;
				const bool bMissingPhysics = Stage == EStage::MissingPhysics;
				if (Age > .12 && !bFired)
				{
					if (Stage == EStage::Wall)
					{
						Obstacle = AddFixture(World, StrikeMark + FVector(106, 0, 14), FVector(.15, 2.4, 2.1), false);
					}
					if (Stage == EStage::Props)
					{
						Obstacle = AddFixture(World, StrikeMark + FVector(96, 0, -51), FVector(.72, .77, .77), true);
					}
					if (bFlankProp)
					{
						Obstacle = AddFixture(World, StrikeMark + FVector(112, -86, -54), FVector(.55, .42, .72), true);
						Obstacle->GetStaticMeshComponent()->SetSimulatePhysics(false);
					}
					if (bMissingPhysics)
					{
						USkeletalMeshComponent& Visual = *King->GetMesh();
						SavedPhysics.Reset(Visual.GetPhysicsAsset());
						Visual.GetSkeletalMeshAsset()->SetPhysicsAsset(nullptr);
						Visual.SetPhysicsAsset(nullptr, true);
						Test.TestNull(TEXT("The fixture removes the physics asset"), Visual.GetPhysicsAsset());
					}
					PrepareHit(*Mode, *King, *Goat, *Controller, !bLight, Stage == EStage::Reverse);
					PokedAt = Now;
				}
				if (!bFired)
				{
					break;
				}
				const double SinceHit = Now - PokedAt;
				bLeftGround |= King->GetCharacterMovement()->IsFalling();
				if (bLight && !bScreenshot && Audio->GetEffectCount(EScapegoatCue::Headbutt) > ContactCues)
				{
					bScreenshot = true;
					Test.TestTrue(TEXT("Light contact plays the controlled animated response"), Playing(*Anim, EScapegoatKingAction::LightHit));
					Capture(TEXT("08-light-contact.png"));
				}
				if (bLight && SinceHit > .20 && SinceHit < .60 && !bGameplayScreenshot)
				{
					Controller->SetViewTarget(Goat);
					if (SinceHit > .38)
					{
						bGameplayScreenshot = true;
						Capture(TEXT("08b-gameplay-camera.png"));
					}
				}
				if (King->IsRoyalRagdoll())
				{
					if (bFlankProp && !bSawPhysics)
					{
						Obstacle->GetStaticMeshComponent()->SetSimulatePhysics(true);
					}
					bSawPhysics = true;
					const FVector PelvisLocation = King->GetMesh()->GetSocketLocation(TEXT("pelvis"));
					if (Stage == EStage::Pursuit)
					{
						if (!Pursuer)
						{
							Pursuer = const_cast<ACharacter*>(Mode->GetGuard());
							PursuitStart = FVector(PelvisLocation.X, PelvisLocation.Y + 240, 90);
							Place(*Pursuer, PursuitStart, -90);
							Pursuer->GetCharacterMovement()->Velocity = FVector(0, -235, 0);
						}
						const FVector GuardPosition = Pursuer->GetActorLocation();
						PursuitTravel = FMath::Max(PursuitTravel, FVector::Dist2D(PursuitStart, GuardPosition));
						NearestGuard = FMath::Min(NearestGuard,
							FVector::Dist2D(GuardPosition, King->GetRoyalGroundBodyPoint(GuardPosition)));
					}
					if (Stage == EStage::Obstructed && SinceHit > .43 && !bPlacedCeiling)
					{
						bPlacedCeiling = true;
						BlockedAnchor = King->GetActorLocation();
						Obstacle = AddFixture(World, StrikeMark + FVector(100, 0, 35), FVector(6.6, 3.8, .26), false);
						UStaticMeshComponent& Ceiling = *Obstacle->GetStaticMeshComponent();
						Ceiling.SetCollisionObjectType(ECC_WorldDynamic);
						Ceiling.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
					}
					if (Stage == EStage::Obstructed && bPlacedCeiling && !bCheckedBlockage)
					{
						ViewKing(PelvisLocation + FVector(0, 0, 14), FVector(-34, -260, 37));
					}
					MinPelvis = FMath::Min(MinPelvis, PelvisLocation.Z);
					MaxJointGap = FMath::Max(MaxJointGap, FVector::Dist(PelvisLocation, King->GetMesh()->GetSocketLocation(TEXT("chest"))));
					if (Stage == EStage::Restart && SinceHit > .20)
					{
						PreviousRound = Mode;
						Mode->RestartRound();
						Advance(EStage::Done, Now);
						break;
					}
					if (!bCheckedDamage && Stage == EStage::Strong && SinceHit > .25)
					{
						bCheckedDamage = true;
						const float Health = Goat->GetScapegoatHealth();
						const int32 Bonds = Audio->GetEffectCount(EScapegoatCue::BondTransfer);
						Mode->TryHeadbutt();
						UGameplayStatics::ApplyDamage(King, 11.f, Controller, Goat, nullptr);
						Test.TestEqual(TEXT("Player damage never transfers during ragdoll"), Goat->GetScapegoatHealth(), Health);
						UGameplayStatics::ApplyDamage(King, 11.f, nullptr, nullptr, nullptr);
						Test.TestEqual(TEXT("External damage transfers exactly once during ragdoll"), Goat->GetScapegoatHealth(), Health - 11.f);
						Test.TestEqual(TEXT("Exactly one external bond cue"), Audio->GetEffectCount(EScapegoatCue::BondTransfer) - Bonds, 1);
					}
					if (SinceHit > .39 && !bScreenshot)
					{
						bScreenshot = true;
						if (Stage == EStage::Pursuit)
						{
							ViewKing(PelvisLocation + FVector(0, 82, 25), FVector(-360, -80, 230));
						}
						else
						{
							ViewKing(PelvisLocation, FVector(-80, -235, 192));
						}
						if (Stage != EStage::Obstructed)
						{
							Capture(Stage == EStage::Pursuit ? TEXT("19-guard-pursuit.png") : bFlankProp ? TEXT("15-ragdoll-near-prop.png")
								: Stage == EStage::Reverse ? TEXT("10-reverse-ragdoll.png") : TEXT("09-centered-ragdoll.png"));
						}
					}
				}
				if (bMissingPhysics && SinceHit > .24 && !bScreenshot)
				{
					ViewKing(King->GetMesh()->GetSocketLocation(TEXT("pelvis")), FVector(-40, -350, 128));
				}
				if (bMissingPhysics && SinceHit > .33 && !bScreenshot)
				{
					bScreenshot = true;
					Test.TestTrue(TEXT("A missing physics asset plays the animated knockdown"), Playing(*Anim, EScapegoatKingAction::HeavyHit));
					Capture(TEXT("17-no-physics-animated-knockdown.png"));
				}
				if (Stage == EStage::Obstructed && SinceHit > 1.19 && Obstacle && !bCheckedBlockage)
				{
					bCheckedBlockage = true;
					Test.TestTrue(TEXT("Both obstructed recovery areas keep the body down without moving the capsule"),
						King->IsRoyalRagdoll() && King->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::QueryOnly
						&& King->GetActorLocation().Equals(BlockedAnchor, 1.));
					Capture(TEXT("18-recovery-obstructed.png"));
				}
				if (Stage == EStage::Obstructed && SinceHit > 1.40 && Obstacle)
				{
					Obstacle->Destroy();
					Obstacle = nullptr;
				}
				if (bSawPhysics && !King->IsRoyalRagdoll() && SinceHit < 1.3)
				{
					const bool bFront = Playing(*Anim, EScapegoatKingAction::GetUpFront);
					const bool bBack = Playing(*Anim, EScapegoatKingAction::GetUpBack);
					if (bFront && !bSawFront)
					{
						bSawFront = true;
						ViewKing(King->GetMesh()->GetSocketLocation(TEXT("pelvis")), FVector(-42, -173, 168));
						Capture(TEXT("11-front-recovery.png"));
					}
					if (bBack && !bSawBack)
					{
						bSawBack = true;
						ViewKing(King->GetMesh()->GetSocketLocation(TEXT("pelvis")), FVector(-42, -173, 168));
						Capture(TEXT("12-back-recovery.png"));
					}
				}
				if ((bChecked || bGlancing) && SinceHit > .23 && !bScreenshot)
				{
					bScreenshot = true;
					Test.TestTrue(TEXT("A checked or glancing hit uses the controlled clip"), Playing(*Anim, EScapegoatKingAction::LightHit));
					Capture(bGlancing ? TEXT("16-glancing.png") : Stage == EStage::Wall
						? TEXT("13-wall-checked.png") : TEXT("14-prop-checked.png"));
				}
				if (SinceHit > 1.93)
				{
					Test.TestEqual(TEXT("One impact cue for the attack, including a repeated request within cooldown"),
						Audio->GetEffectCount(EScapegoatCue::Headbutt) - ContactCues, 1);
					Test.TestEqual(TEXT("Only centered open sprint impacts with physics simulate"), bSawPhysics,
						!bLight && !bChecked && !bGlancing && !bMissingPhysics);
					if (bMissingPhysics)
					{
						USkeletalMeshComponent& Visual = *King->GetMesh();
						Visual.GetSkeletalMeshAsset()->SetPhysicsAsset(SavedPhysics.Get());
						Visual.SetPhysicsAsset(SavedPhysics.Get(), true);
						SavedPhysics.Reset();
						Test.TestTrue(TEXT("The animated fallback lands and restores movement"), King->GetCharacterMovement()->IsMovingOnGround());
					}
					if (Stage == EStage::Pursuit)
					{
						Test.TestTrue(TEXT("The pursuing guard approached without crossing the downed body"), PursuitTravel > 42. && NearestGuard > 62.);
						Test.AddInfo(FString::Printf(TEXT("SG-22A pursuit travelled %.1f cm, stayed %.1f cm from the body segment"), PursuitTravel, NearestGuard));
						if (Pursuer)
						{
							Place(*Pursuer, FVector(590, 260, 90), 0);
							Pursuer->GetCharacterMovement()->DisableMovement();
							Pursuer = nullptr;
						}
					}
					if (Stage == EStage::Obstructed)
					{
						Test.TestTrue(TEXT("Removing the overhead obstruction allows recovery"), bCheckedBlockage && !King->IsRoyalRagdoll());
					}
					if (bLight || bChecked || bGlancing)
					{
						Test.TestFalse(TEXT("Controlled impacts keep the king on the ground"), bLeftGround);
					}
					if (bLight)
					{
						Controller->SetViewTarget(Camera);
					}
					if (bSawPhysics)
					{
						Test.TestTrue(TEXT("The king recovered and the torso remained constrained"),
							!King->IsRoyalRagdoll() && King->GetCharacterMovement()->IsMovingOnGround() && MaxJointGap < 56.);
						Test.AddInfo(FString::Printf(TEXT("SG-22 physics stage %d: minimum pelvis %.1f cm, maximum torso span %.1f cm"),
							int32(Stage), MinPelvis, MaxJointGap));
					}
					if (Obstacle)
					{
						Obstacle->Destroy();
						Obstacle = nullptr;
					}
					if (Stage == EStage::Restart)
					{
						Test.AddError(TEXT("The restart fixture never entered ragdoll"));
						return true;
					}
					Advance(static_cast<EStage>(int32(Stage) + 1), Now);
				}
				break;
			}
			case EStage::Done:
				Test.TestTrue(TEXT("Restart re-creates an upright royal king with fresh health"),
					!King->IsRoyalRagdoll() && Goat->GetScapegoatHealth() == 100.f);
				Test.TestTrue(TEXT("Both front and back recovery were exercised"), bSawFront && bSawBack);
				return true;
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 85.;
		EStage Stage = EStage::Start;
		TWeakObjectPtr<AScapegoatPlayground> PreviousRound;
		TWeakObjectPtr<AScapegoatPlayground> SampleMode;
		ACameraActor* Camera = nullptr;
		AStaticMeshActor* Obstacle = nullptr;
		ACharacter* Pursuer = nullptr;
		TStrongObjectPtr<UPhysicsAsset> SavedPhysics;
		FVector PursuitStart = FVector::ZeroVector;
		FVector BlockedAnchor = FVector::ZeroVector;
		double PursuitTravel = 0.;
		double NearestGuard = 10000.;
		UScapegoatAudio* Audio = nullptr;
		double StageAt = 0;
		double PokedAt = 0;
		double MaxJointGap = 0;
		double MinPelvis = 10000;
		int32 ContactCues = 0;
		bool bFired = false;
		bool bSawPhysics = false;
		bool bCheckedDamage = false;
		bool bScreenshot = false;
		bool bGameplayScreenshot = false;
		bool bLeftGround = false;
		bool bSawFront = false;
		bool bSawBack = false;
		bool bPlacedCeiling = false;
		bool bCheckedBlockage = false;
	};
}

bool FScapegoatRoyalCharacterTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<ScapegoatKingFixtures::FExerciseRoyalCharacter>(*this));
	return true;
}

#endif
