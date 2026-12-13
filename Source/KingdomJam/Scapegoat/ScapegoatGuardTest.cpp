#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Algo/AnyOf.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "KingdomJamCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ScapegoatAudio.h"
#include "PhysicsEngine/BodyInstance.h"
#include "ScapegoatFullGame.h"
#include "ScapegoatGuard.h"
#include "ScapegoatGuardAnimation.h"
#include "ScapegoatKing.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScapegoatGuardCharacterTest, "Scapegoat.GuardCharacter",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace ScapegoatGuardFixtures
{
	const FVector GuardMark(-490, -570, 93);

	void Place(ACharacter& Character, const FVector& Position, float Yaw)
	{
		Character.SetActorLocationAndRotation(Position, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		Character.GetCharacterMovement()->StopMovementImmediately();
		Character.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}

	class FExerciseGuardCharacter final : public IAutomationLatentCommand
	{
	public:
		explicit FExerciseGuardCharacter(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("SG-23 guard fixture timed out at stage %d"), int32(Stage)));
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
		enum class EStage { Start, Idle, Walk, Run, Light, Heavy, Covered, Warning, Strike, Restart, Done };

		void Advance(EStage Next, double Now)
		{
			Stage = Next;
			StageAt = Now;
			FiredAt = -1.;
			bSampled = false;
			bRecovery = false;
			bBounded = true;
			bRemovedCeiling = false;
			RecoveryAt = -1.;
			MinimumFloorZ = TNumericLimits<double>::Max();
			ReturnFrames = 0;
		}

		void Capture(const TCHAR* Filename) const
		{
			if (bCapture || bGripCapture)
			{
				const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()
					/ (bGripCapture ? TEXT("SG26A/EditorGrip") : TEXT("SG23A/Evidence")));
				IFileManager::Get().MakeDirectory(*Dir, true);
				FScreenshotRequest::RequestScreenshot(Dir / Filename, false, false);
			}
		}

		void CaptureFeel(const TCHAR* Filename) const
		{
			if (bFeelCapture)
			{
				const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SG25A/Evidence"));
				IFileManager::Get().MakeDirectory(*Dir, true);
				FScreenshotRequest::RequestScreenshot(Dir / Filename, false, false);
			}
		}

		void View(const FVector& Position, const FVector& Offset) const
		{
			if (Camera.IsValid())
			{
				Camera->SetActorLocationAndRotation(Position + Offset, (-Offset).Rotation());
			}
		}

		void CaptureGrip(const AScapegoatGuard& Guard, const TCHAR* Filename, const FVector& Offset) const
		{
			if (bGripCapture)
			{
				View(Guard.GetMesh()->GetSocketLocation(AScapegoatGuard::SpearSocket), Guard.GetActorQuat().RotateVector(Offset));
				Capture(Filename);
			}
		}

		void CheckGrip(const AScapegoatGuard& Guard)
		{
			const UCapsuleComponent& Spear = *Guard.GetSpearBody();
			const FTransform Grip = Guard.GetMesh()->GetSocketTransform(AScapegoatGuard::SpearSocket);
			const FVector PoleAxis = Spear.GetUpVector();
			const FVector FromGrip = Spear.GetComponentLocation() - Grip.GetLocation();
			const double Gap = FVector::CrossProduct(PoleAxis, FromGrip).Size();
			Test.TestTrue(TEXT("The shaft stays on the animated hand socket"),
				Spear.GetAttachParent() == Guard.GetMesh() && Spear.GetAttachSocketName() == AScapegoatGuard::SpearSocket
				&& Gap < .15 && FVector::DotProduct(PoleAxis, Grip.GetUnitAxis(EAxis::Z)) > .999
				&& FMath::IsNearlyEqual(FVector::DotProduct(PoleAxis, FromGrip), double(AScapegoatGuard::ShaftGripOffset), .25)
				&& Spear.GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			if (bCapture && Camera.IsValid())
			{
				const UStaticMeshComponent* PaintedSpear = Guard.FindComponentByClass<UStaticMeshComponent>();
				Test.TestTrue(TEXT("The spear mesh draws near the hand"),
					PaintedSpear && PaintedSpear->WasRecentlyRendered(.4f)
					&& FVector::Dist(PaintedSpear->GetComponentLocation(), Grip.GetLocation()) < 50.);
			}
			USkeletalMeshComponent& Visual = *Guard.GetMesh();
			const FSkeletalMeshLODRenderData& LOD = Visual.GetSkeletalMeshRenderData()->LODRenderData[0];
			const FSkinWeightVertexBuffer& Weights = *Visual.GetSkinWeightBuffer(0);
			TArray<FMatrix44f> RefToLocal;
			Visual.CacheRefToLocalMatrices(RefToLocal);
			double PalmDistance = TNumericLimits<double>::Max();
			const FVector FromWrist = Grip.GetLocation() - Visual.GetSocketLocation(TEXT("hand_r"));
			const FVector AcrossGrip = FVector::VectorPlaneProject(FromWrist, PoleAxis).GetSafeNormal();
			bool bGloveNear = false;
			bool bGloveFar = false;
			for (uint32 Index = 0; Index < LOD.GetNumVertices(); ++Index)
			{
				const FVector Local(Visual.GetSkinnedVertexPosition(&Visual, Index, LOD, Weights, RefToLocal));
				const FVector FromSocket = Visual.GetComponentTransform().TransformPosition(Local) - Grip.GetLocation();
				if (FMath::Abs(FVector::DotProduct(PoleAxis, FromSocket)) < 12.)
				{
					const double Radius = FVector::CrossProduct(PoleAxis, FromSocket).Size();
					PalmDistance = FMath::Min(PalmDistance, Radius);
					if (Radius <= 10.)
					{
						const double Side = FVector::DotProduct(AcrossGrip, FromSocket);
						bGloveNear |= Side < -2.;
						bGloveFar |= Side > 2.;
					}
				}
			}
			Test.TestTrue(FString::Printf(TEXT("The posed glove wraps both sides of the shaft (nearest vertex %.2f cm from the axis)"), PalmDistance),
				PalmDistance < 8.5 && bGloveNear && bGloveFar);
		}

		void Hit(AScapegoatFullGame& Mode, AScapegoatGuard& Guard, AKingdomJamCharacter& Goat,
			APlayerController& Controller, bool bSprint, double Now)
		{
			Place(Guard, GuardMark, 180.f);
			Place(Goat, GuardMark - FVector(133, 0, 41), 0.f);
			Controller.SetControlRotation(FRotator::ZeroRotator);
			Goat.GetCharacterMovement()->Velocity = bSprint ? FVector(760, 0, 0) : FVector::ZeroVector;
			FiredAt = Now;
			Health = Goat.GetScapegoatHealth();
			Mode.TryHeadbutt();
			View(GuardMark + FVector(34, 0, -3), FVector(-160, -435, 145));
		}

		bool Exercise(UWorld& World)
		{
			AScapegoatFullGame* Mode = World.GetAuthGameMode<AScapegoatFullGame>();
			APlayerController* Controller = World.GetFirstPlayerController();
			AKingdomJamCharacter* Goat = Controller ? Cast<AKingdomJamCharacter>(Controller->GetPawn()) : nullptr;
			if (!Mode || !Mode->GetKing() || !Mode->GetGuard() || !Goat || Mode == PreviousRound.Get()
				|| Mode->GetRoundState() != EScapegoatRound::Playing)
			{
				return false;
			}
			AScapegoatGuard* Guard = Cast<AScapegoatGuard>(const_cast<ACharacter*>(Mode->GetGuard()));
			if (!Test.TestNotNull(TEXT("The default festival spawns the skeletal guard"), Guard))
			{
				return true;
			}
			const UScapegoatGuardAnimation* Anim = Cast<UScapegoatGuardAnimation>(Guard->GetMesh()->GetAnimInstance());
			if (!Test.TestNotNull(TEXT("The guard runs ABP_Guard"), Anim))
			{
				return true;
			}
			AScapegoatKing& King = *const_cast<AScapegoatKing*>(Mode->GetKing());
			UCharacterMovementComponent& Move = *Guard->GetCharacterMovement();
			const UScapegoatAudio& Audio = *Mode->FindComponentByClass<UScapegoatAudio>();
			const double Now = World.GetTimeSeconds();
			const double Age = Now - StageAt;
			const auto Playing = [Anim](EScapegoatGuardAction Action)
			{
				return Anim->GetActiveAction() == Action && Anim->IsActionPlaying();
			};

			switch (Stage)
			{
			case EStage::Start:
				if (Now < .25)
				{
					break;
				}
				if (bCapture || bGripCapture)
				{
					Camera = World.SpawnActor<ACameraActor>();
					Camera->GetCameraComponent()->SetFieldOfView(47.f);
					Camera->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
					Camera->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.f;
					Controller->SetViewTarget(Camera.Get());
					if (AHUD* HUD = Controller->GetHUD())
					{
						HUD->bShowHUD = false;
					}
				}
				Place(*Guard, GuardMark, 180.f);
				Move.MaxAcceleration = 0.f;
				GroundFriction = Move.GroundFriction;
				Braking = Move.BrakingDecelerationWalking;
				Move.GroundFriction = 0.f;
				Move.BrakingDecelerationWalking = 0.f;
				View(GuardMark + FVector(0, 0, 48), FVector(-570, -145, 37));
				Test.TestEqual(TEXT("All six action clips are mapped"), Anim->Actions.Num(), 6);
				Test.TestTrue(TEXT("Fitted capsule and guard Physics Asset"), Guard->GetCapsuleComponent()->GetScaledCapsuleRadius() == 40.f
					&& Guard->GetMesh()->GetPhysicsAsset());
				Advance(EStage::Idle, Now);
				break;
			case EStage::Idle:
				if (bGripCapture && Age > .24 && !bSampled)
				{
					bSampled = true;
					CaptureGrip(*Guard, TEXT("01-idle-front.png"), FVector(100, 8, 24));
				}
				if (Age > .35)
				{
					Test.TestTrue(TEXT("Stopped guard uses idle"), Anim->GroundGait < .1f);
					CheckGrip(*Guard);
					Capture(TEXT("01-idle.png"));
					CaptureGrip(*Guard, TEXT("02-idle-side.png"), FVector(18, -106, 20));
					Advance(EStage::Walk, Now);
				}
				break;
			case EStage::Walk:
			case EStage::Run:
			{
				const bool bRun = Stage == EStage::Run;
				Move.Velocity = FVector(bRun ? -380 : -135, 0, 0);
				View(Guard->GetActorLocation() + FVector(0, 0, 48), FVector(-235, -530, 54));
				if (bGripCapture && Age > .31 && !bSampled)
				{
					bSampled = true;
					CaptureGrip(*Guard, bRun ? TEXT("04-run-grip.png") : TEXT("03-walk-grip.png"), FVector(80, -77, 21));
				}
				if (Age > .38)
				{
					Test.AddInfo(FString::Printf(TEXT("SG-23 gait %.2f at %.0f cm/s"), Anim->GroundGait, Guard->GetVelocity().Size2D()));
					Test.TestTrue(bRun ? TEXT("Pursuit speed reaches run") : TEXT("Patrol speed reaches walk"),
						bRun ? Anim->GroundGait > 1.8f : Anim->GroundGait >= .85f && Anim->GroundGait <= 1.15f);
					CheckGrip(*Guard);
					Capture(bRun ? TEXT("03-run.png") : TEXT("02-walk.png"));
					if (bRun)
					{
						Move.GroundFriction = GroundFriction;
						Move.BrakingDecelerationWalking = Braking;
					}
					Place(*Guard, GuardMark, 180.f);
					Advance(bRun ? EStage::Light : EStage::Run, Now);
				}
				break;
			}
			case EStage::Light:
				if (FiredAt < 0 && Age > .14)
				{
					Hit(*Mode, *Guard, *Goat, *Controller, false, Now);
				}
				if (Playing(EScapegoatGuardAction::LightHit) && !bSampled)
				{
					bSampled = true;
					Test.TestTrue(TEXT("Light horn contact animates without dropping the spear"),
						!Mode->IsCharacterDown(*Guard) && !Guard->IsSpearLoose());
					Test.TestTrue(TEXT("A light contact has a presentation cue"),
						Algo::AnyOf(Mode->GetFeedbackBursts(), [](const FScapegoatFeedbackBurst& Burst)
						{
							return Burst.Kind == EScapegoatBurst::Light;
						}));
					CaptureFeel(TEXT("01-light-contact.png"));
				}
				if (Age > .75)
				{
					Test.TestTrue(TEXT("Saw an animated light hit"), bSampled);
					Test.TestEqual(TEXT("One confirmed light hit uses armour in place of the generic impact"),
						Audio.GetEffectCount(EScapegoatCue::ArmorImpact), 1);
					Test.TestEqual(TEXT("Light hits do not play an armour fall"), Audio.GetEffectCount(EScapegoatCue::ArmorFall), 0);
					Advance(EStage::Heavy, Now);
				}
				break;
			case EStage::Heavy:
			case EStage::Covered:
			case EStage::Restart:
			{
				const bool bCovered = Stage == EStage::Covered;
				if (FiredAt < 0 && Age > .18)
				{
					Place(King, FVector(720, -670, 91), 0.f);
					if (bCovered)
					{
						Wall = World.SpawnActor<AStaticMeshActor>(GuardMark + FVector(81, 0, 15), FRotator::ZeroRotator);
						UStaticMeshComponent& Shape = *Wall->GetStaticMeshComponent();
						Shape.SetMobility(EComponentMobility::Movable);
						Shape.SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
						Shape.SetWorldScale3D(FVector(.15, 2.4, 2.1));
						Shape.SetCollisionProfileName(TEXT("BlockAll"));
					}
					Hit(*Mode, *Guard, *Goat, *Controller, true, Now);
				}
				const double SinceHit = Now - FiredAt;
				if (FiredAt >= 0. && (Guard->IsGuardRagdoll() || Playing(EScapegoatGuardAction::Knockdown)
					|| Playing(EScapegoatGuardAction::RecoveryFront) || Playing(EScapegoatGuardAction::RecoveryBack)))
				{
					MinimumFloorZ = FMath::Min(MinimumFloorZ, Guard->GetPresentedFloorZ());
				}
				if (Guard->IsGuardRagdoll())
				{
					const FVector Body = Guard->GetMesh()->GetSocketLocation(TEXT("pelvis"));
					const double JointGap = FVector::Dist(Body, Guard->GetMesh()->GetSocketLocation(TEXT("chest")));
					if (bBounded && (JointGap >= 67. || FVector::Dist2D(Body, GuardMark) >= 280. || Body.Z <= -12. || Body.Z >= 165.))
					{
						bBounded = false;
						Test.AddInfo(FString::Printf(TEXT("SG-23 body left the lane at %.3f: %s, joint gap %.1f"),
							SinceHit, *Body.ToCompactString(), JointGap));
					}
				}
				if (FiredAt >= 0. && SinceHit > .20 && !bSampled)
				{
					bSampled = true;
					Test.TestTrue(TEXT("Heavy contact sets the existing knockdown state"), Mode->IsCharacterDown(*Guard));
					if (bCovered)
					{
						Test.TestTrue(TEXT("Checked impact uses the animated knockdown"),
							!Guard->IsGuardRagdoll() && !Guard->IsSpearLoose() && Playing(EScapegoatGuardAction::Knockdown));
						Capture(TEXT("08-checked-fallback.png"));
					}
					else
					{
						const UCapsuleComponent& Spear = *Guard->GetSpearBody();
						Test.TestTrue(TEXT("An open heavy hit simulates both guard and loose spear"),
							Guard->IsGuardRagdoll() && Guard->IsSpearLoose() && !Spear.GetAttachParent());
						for (const FName Bone : { FName(TEXT("pelvis")), FName(TEXT("chest")), FName(TEXT("head")) })
						{
							const FBodyInstance* Body = Guard->GetMesh()->GetBodyInstance(Bone);
							const FBox Bounds = Body ? Body->GetBodyBounds() : FBox(ForceInit);
							Test.TestTrue(FString::Printf(TEXT("The simulated %s capsule has character-sized bounds"), *Bone.ToString()),
								Bounds.IsValid && Bounds.GetExtent().GetMax() < 100.);
						}
						const FVector Body = Guard->GetMesh()->GetSocketLocation(TEXT("pelvis"));
						const double JointGap = FVector::Dist(Body, Guard->GetMesh()->GetSocketLocation(TEXT("chest")));
						Test.AddInfo(FString::Printf(TEXT("SG-23 simulated pelvis %s, pelvis-to-chest %.1f cm"),
							*Body.ToCompactString(), JointGap));
						Test.TestTrue(TEXT("Ragdoll stays assembled and in the impact lane"),
							JointGap < 56. && FVector::Dist2D(Body, GuardMark) < 225. && Body.Z > 10.);
						Test.TestTrue(TEXT("Loose spear can only collide physically with static world"),
							Spear.GetCollisionEnabled() == ECollisionEnabled::PhysicsOnly
							&& Spear.GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Block
							&& Spear.GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore
							&& Spear.GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Ignore
							&& Spear.GetComponentVelocity().Size2D() < 360.
							&& Spear.GetPhysicsAngularVelocityInRadians().Size() < 8.);
						if (Stage == EStage::Restart)
						{
							PreviousRound = Mode;
							PreviousSpear = Guard->GetSpearBody();
							Mode->RestartRound();
							Advance(EStage::Done, Now);
							break;
						}
						Capture(TEXT("06-ragdoll-and-spear.png"));
						Test.TestTrue(TEXT("A heavy contact has its own presentation cue"),
							Algo::AnyOf(Mode->GetFeedbackBursts(), [](const FScapegoatFeedbackBurst& Burst)
							{
								return Burst.Kind == EScapegoatBurst::Heavy;
							}));
						CaptureFeel(TEXT("02-heavy-contact.png"));
					}
				}
				if (Stage == EStage::Heavy && bSampled && SinceHit > .25 && !bCapturedFall
					&& Algo::AnyOf(Mode->GetFeedbackBursts(), [](const FScapegoatFeedbackBurst& Burst)
					{
						return Burst.Kind == EScapegoatBurst::Fall;
					}))
				{
					bCapturedFall = true;
					CaptureFeel(TEXT("03-fall-dust.png"));
				}
				if (Stage == EStage::Heavy && FiredAt >= 0. && SinceHit > .30 && !Wall.IsValid() && !bRemovedCeiling)
				{
					Wall = World.SpawnActor<AStaticMeshActor>(GuardMark + FVector(80, 0, 62), FRotator::ZeroRotator);
					UStaticMeshComponent& Ceiling = *Wall->GetStaticMeshComponent();
					Ceiling.SetMobility(EComponentMobility::Movable);
					Ceiling.SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
					Ceiling.SetWorldScale3D(FVector(7.5, 6.0, .20));
					Ceiling.SetCollisionProfileName(TEXT("BlockAll"));
					Ceiling.SetCollisionObjectType(ECC_WorldDynamic);
					Ceiling.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				}
				if (Stage == EStage::Heavy && SinceHit > 1.04 && Wall.IsValid())
				{
					Test.TestTrue(TEXT("Blocked standing space delays recovery and keeps the spear loose"),
						Guard->IsGuardRagdoll() && Guard->IsSpearLoose()
						&& Guard->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
					bRemovedCeiling = true;
					Wall->Destroy();
				}
				if (RecoveryAt < 0 && (Playing(EScapegoatGuardAction::RecoveryFront) || Playing(EScapegoatGuardAction::RecoveryBack)))
				{
					RecoveryAt = Now;
				}
				if (RecoveryAt >= 0. && !bRecovery && Now - RecoveryAt > .18)
				{
					bRecovery = true;
					View(Guard->GetActorLocation() - FVector(0, 0, 15), FVector(-160, -405, 151));
					Capture(bCovered ? TEXT("09-checked-recovery.png") : TEXT("07-physical-recovery.png"));
				}
				if (Stage == EStage::Heavy && RecoveryAt >= 0. && !Guard->IsSpearLoose()
					&& !Guard->GetSpearBody()->GetAttachParent())
				{
					++ReturnFrames;
					if (ReturnFrames == 8)
					{
						Capture(TEXT("10-spear-return.png"));
					}
				}
				if (FiredAt >= 0. && SinceHit > 1.95)
				{
					Test.TestTrue(TEXT("Guard plays recovery, stands safely, and regrips the one existing spear"),
						bRecovery && Move.IsMovingOnGround() && !Mode->IsCharacterDown(*Guard) && !Guard->IsSpearLoose());
					Test.TestTrue(TEXT("Ragdoll remains bounded through standing clearance"), bBounded);
					Test.AddInfo(FString::Printf(TEXT("SG-23A minimum skinned floor clearance %.2f cm, spear return %d frames"),
						MinimumFloorZ, ReturnFrames));
					Test.TestTrue(TEXT("The displayed fall and get-up keep above the greybox floor"), MinimumFloorZ >= -1.5);
					if (!bCovered)
					{
						Test.TestTrue(TEXT("One spear returns visibly before reattaching"), ReturnFrames >= 6);
						Test.TestTrue(TEXT("A heavy fall creates a ground contact cue"), bCapturedFall);
						Test.TestEqual(TEXT("Heavy contact adds one armour impact"), Audio.GetEffectCount(EScapegoatCue::ArmorImpact), 2);
						Test.TestEqual(TEXT("One armour fall plays on landing"), Audio.GetEffectCount(EScapegoatCue::ArmorFall), 1);
						Test.TestEqual(TEXT("The loose spear plays one ground clatter through recovery"),
							Audio.GetEffectCount(EScapegoatCue::SpearClatter), 1);
					}
					Test.TestEqual(TEXT("Guard and loose spear impact transfer zero bond damage"), Goat->GetScapegoatHealth(), Health);
					CheckGrip(*Guard);
					if (Wall.IsValid())
					{
						Wall->Destroy();
					}
					Advance(bCovered ? EStage::Warning : EStage::Covered, Now);
				}
				break;
			}
			case EStage::Warning:
				if (Mode->GetFestivalDay() == 2 && !bSampled)
				{
					bSampled = true;
					const FVector Station = Mode->GetHazardLocation();
					Place(King, FVector(Station.X, Station.Y, 91), 0.f);
					Place(*Guard, FVector(Station.X, Station.Y + 171, 93), -90.f);
					if (bFeelCapture)
					{
						const FVector Offset(330, -215, 0);
						const FRotator TowardDuel = (-Offset).Rotation();
						Place(*Goat, FVector(Station.X, Station.Y, 52) + Offset, TowardDuel.Yaw);
						Controller->SetControlRotation(TowardDuel);
					}
					else
					{
						Place(*Goat, FVector(Station.X - 330, Station.Y + 240, 52), 0.f);
					}
					Health = Goat->GetScapegoatHealth();
					HitCount = Audio.GetEffectCount(EScapegoatCue::BondTransfer);
					View(Guard->GetActorLocation() + FVector(0, -85, 10), FVector(470, -175, 120));
				}
				if (Mode->IsGuardWindingUp(*Guard))
				{
					Test.TestTrue(TEXT("The existing telegraph starts the guard windup"), Playing(EScapegoatGuardAction::Windup));
					Advance(EStage::Strike, Now);
				}
				break;
			case EStage::Strike:
				if (!bSampled && Age > .9)
				{
					bSampled = true;
					CheckGrip(*Guard);
					Test.TestEqual(TEXT("Windup has not transferred damage"), Goat->GetScapegoatHealth(), Health);
					Capture(TEXT("04-windup.png"));
					CaptureGrip(*Guard, TEXT("05-windup-grip.png"), FVector(74, -86, 35));
				}
				if (Playing(EScapegoatGuardAction::Attack) && FiredAt < 0.)
				{
					FiredAt = Now;
					Test.TestTrue(TEXT("Existing strike resolves at the warning boundary"),
						FMath::Abs(Age - King.GetWarningDuration()) < .075);
					Test.TestTrue(TEXT("Exactly one original guard strike transfers damage"),
						Audio.GetEffectCount(EScapegoatCue::BondTransfer) - HitCount == 1 && Goat->GetScapegoatHealth() == Health - 11.f);
					CheckGrip(*Guard);
				}
				if (FiredAt >= 0. && Now - FiredAt > (bFeelCapture ? .12 : .045))
				{
					Capture(TEXT("05-attack.png"));
					CaptureGrip(*Guard, TEXT("06-attack-grip.png"), FVector(74, -86, 35));
					CaptureFeel(TEXT("04-damage-bond.png"));
					Advance(EStage::Restart, Now);
				}
				break;
			case EStage::Done:
			{
				int32 SpearOwners = 0;
				for (TActorIterator<AScapegoatGuard> It(&World); It; ++It)
				{
					++SpearOwners;
				}
				Test.TestTrue(TEXT("Restart destroys the detached body and opens with one fresh armed guard"),
					!PreviousSpear.IsValid() && SpearOwners == 1 && !Guard->IsSpearLoose() && !Guard->IsGuardRagdoll()
					&& Mode->GetFestivalDay() == 1 && Goat->GetScapegoatHealth() == 100.f);
				Test.TestEqual(TEXT("Restart clears spear clatter"), Audio.GetEffectCount(EScapegoatCue::SpearClatter), 0);
				CheckGrip(*Guard);
				View(Guard->GetActorLocation(), FVector(-365, -235, 88));
				return true;
			}
			}
			return false;
		}

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 85.;
		const bool bCapture = FParse::Param(FCommandLine::Get(), TEXT("SG23Capture"));
		const bool bFeelCapture = FParse::Param(FCommandLine::Get(), TEXT("SG25Capture"));
	const bool bGripCapture = FParse::Param(FCommandLine::Get(), TEXT("SG26Grip"));
		TWeakObjectPtr<AScapegoatFullGame> PreviousRound;
		TWeakObjectPtr<const UCapsuleComponent> PreviousSpear;
		TWeakObjectPtr<ACameraActor> Camera;
		TWeakObjectPtr<AStaticMeshActor> Wall;
		EStage Stage = EStage::Start;
		double StageAt = 0.;
		double FiredAt = -1.;
		double RecoveryAt = -1.;
		double MinimumFloorZ = TNumericLimits<double>::Max();
		int32 ReturnFrames = 0;
		float Health = 0.f;
		float GroundFriction = 0.f;
		float Braking = 0.f;
		int32 HitCount = 0;
		bool bSampled = false;
		bool bRecovery = false;
		bool bCapturedFall = false;
		bool bBounded = true;
		bool bRemovedCeiling = false;
	};
}

bool FScapegoatGuardCharacterTest::RunTest(const FString& Parameters)
{
	FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<ScapegoatGuardFixtures::FExerciseGuardCharacter>(*this));
	return true;
}

#endif
