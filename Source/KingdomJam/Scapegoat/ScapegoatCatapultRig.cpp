#include "ScapegoatFullGame.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "KingdomJam.h"
#include "ScapegoatKing.h"

namespace
{
	// Unreal assets retain Blender's +X arm and +Z up, with Y reflected on import.
	const FVector FinalHinge(-8.02, 0.03, 59.);
	const FVector FinalSeatPivot(232.76, 0.10, -2.87);
	const FVector RoyalSeatPoint(-4.20, -1.20, 18.91);
	const FName SeatPelvisBone(TEXT("pelvis"));
	constexpr float FinalLaunchPitch = 60.f;
	constexpr double ControlReturnSeconds = 0.24;
	constexpr float LegacyControlTravel = 19.f;
	constexpr float ControlRockDegrees = 18.f;
}

bool AScapegoatFullGame::SpawnFinalCatapult()
{
	const TCHAR* Parts[] = {
		TEXT("Base"), TEXT("Arm"), TEXT("Seat"),
		TEXT("Control_L"), TEXT("Control_R"), TEXT("ControlBase_L"), TEXT("ControlBase_R")
	};
	UStaticMesh* Meshes[UE_ARRAY_COUNT(Parts)] = {};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Parts); ++Index)
	{
		const FString Name = FString::Printf(TEXT("SM_Catapult_%s"), Parts[Index]);
		const FString Path = FString::Printf(TEXT("/Game/Scapegoat/Art/Environment/Catapult/%s.%s"), *Name, *Name);
		Meshes[Index] = LoadObject<UStaticMesh>(nullptr, *Path);
		if (!Meshes[Index])
		{
			UE_LOG(LogKingdomJam, Error, TEXT("SG43 missing catapult mesh %s"), *Path);
			return false;
		}
	}

	const FVector Center = FindAnchor(TEXT("CatapultSafeLanding"));
	const FVector Forward = (Center - BaseAnchor).GetSafeNormal2D();
	CatapultYaw = (-Forward).Rotation().Quaternion();
	ControlYaw = Forward.Rotation().Quaternion();
	// The resting throne faces back along the arm. Turn the chassis so the stroke
	// brings the throne forward and the King already faces down the corridor.
	const FVector RaisedSeat = FinalHinge + FRotator(FinalLaunchPitch, 0.f, 0.f).RotateVector(FinalSeatPivot + RoyalSeatPoint);
	const FVector ControlOrigin = BaseAnchor - Forward * RaisedSeat.X;
	BaseAnchor = AtFloor(BaseAnchor + Forward * RaisedSeat.X, 0.f);
	Pivot = BaseAnchor + CatapultYaw.RotateVector(FinalHinge);

	const auto AddMesh = [&](int32 Index, const FVector& Position, const FQuat& Orientation)
	{
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Position, Orientation.Rotator());
		UStaticMeshComponent* Visual = Actor->GetStaticMeshComponent();
		Visual->SetMobility(EComponentMobility::Movable);
		Visual->SetCollisionProfileName(TEXT("NoCollision"));
		Visual->SetStaticMesh(Meshes[Index]);
		Actor->SetActorHiddenInGame(true);
		SetPieces.Add(Actor);
		return Actor;
	};

	AddMesh(0, BaseAnchor, CatapultYaw);
	Arm = AddMesh(1, Pivot, CatapultYaw);
	FinalSeat = AddMesh(2, Pivot, CatapultYaw);
	FinalSeat->AttachToActor(Arm, FAttachmentTransformRules::KeepWorldTransform);
	FinalSeat->SetActorRelativeLocation(FinalSeatPivot);
	Seat = FinalSeat->GetActorTransform().TransformPosition(RoyalSeatPoint);

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const double Side = Index == 0 ? -184. : 184.;
		// The stations stay on their original world sides when the chassis turns.
		const FVector Pedestal = AtFloor(ControlOrigin + ControlYaw.RotateVector(FVector(-100., Side, 0.)), 0.f);
		const FVector Rest = Pedestal + FVector(0., 0., 66.);
		AddMesh(5 + Index, Pedestal, ControlYaw);
		// The right-hand FBX already carries its half-turn in the vertex data.
		ControlVisuals.Add(AddMesh(3 + Index, Rest, ControlYaw));

		AStaticMeshActor* HitRegion = SpawnShape(CubeMesh, Rest, FVector(0.77f, 0.66f, 0.29f), FLinearColor::White);
		HitRegion->SetActorHiddenInGame(true);
		Controls.Add(HitRegion);
		ControlRest.Add(Rest);
	}
	return true;
}

FVector AScapegoatFullGame::GetBoardingAccess() const
{
	if (FinalSeat)
	{
		return Seat + CatapultYaw.GetRightVector() * BoardingSideClearance;
	}
	return BaseAnchor - CatapultForward() * 108.;
}

FQuat AScapegoatFullGame::GetSeatFacing() const
{
	// The backrest occupies the +X edge of the imported throne.
	return CatapultYaw * FRotator(0.f, 180.f, 0.f).Quaternion();
}

FVector AScapegoatFullGame::GetSeatedKingLocation(const FQuat& Facing, const FQuat& Tilt) const
{
	const USkeletalMeshComponent* Mesh = King->GetMesh();
	const FVector PelvisInPresentation = Mesh->DoesSocketExist(SeatPelvisBone)
		? King->GetPresentationRoot()->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(SeatPelvisBone))
		: FVector(0., 0., -12.);
	const FVector PelvisOffset = (Facing * Tilt * FlightVisualRest).RotateVector(PelvisInPresentation);
	return FinalSeat->GetActorTransform().TransformPosition(RoyalSeatPoint) - PelvisOffset;
}

void AScapegoatFullGame::UpdateControls(double Now)
{
	for (int32 Index = 0; Index < Controls.Num(); ++Index)
	{
		const double Kick = FMath::Clamp((ControlReturnAt[Index] - Now) / ControlReturnSeconds, 0., 1.);
		if (ControlVisuals.IsValidIndex(Index))
		{
			const double Side = Index == 0 ? 1. : -1.;
			const FQuat Rock = FRotator(Side * ControlRockDegrees * Kick, 0.f, 0.f).Quaternion();
			// Rock around the lower body where it meets the stand. The separate aim volume stays fixed.
			const FVector Foot(Side * 23., 0., -22.);
			const FVector Offset = ControlYaw.RotateVector(Foot - Rock.RotateVector(Foot));
			ControlVisuals[Index]->SetActorLocationAndRotation(ControlRest[Index] + Offset, ControlYaw * Rock);
		}
		else if (Controls[Index])
		{
			Controls[Index]->SetActorLocation(ControlRest[Index] - FVector(0.f, 0.f, LegacyControlTravel * Kick));
		}
	}
}

void AScapegoatFullGame::StartThrow(double Now)
{
	if (!FinalSeat)
	{
		BeginFlight(Now);
		return;
	}

	Stage = EScapegoatFinaleStage::Throwing;
	StageStartedAt = Now;
	StageEndsAt = Now + ThrowSeconds;
	for (AStaticMeshActor* Control : Controls)
	{
		if (Control)
		{
			Control->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void AScapegoatFullGame::UpdateThrow(float Progress)
{
	// Keep the arm moving at release so the start of flight continues the stroke.
	const float Pitch = FMath::InterpEaseIn(0.f, FinalLaunchPitch, Progress, 1.5f);
	const FQuat ArmTilt = FRotator(Pitch, 0.f, 0.f).Quaternion();
	Arm->SetActorRotation(CatapultYaw * ArmTilt);
	const FQuat Facing = GetSeatFacing();
	const FQuat KingTilt = Facing.Inverse() * Arm->GetActorQuat() * CatapultYaw.Inverse() * Facing;
	King->SetActorLocationAndRotation(GetSeatedKingLocation(Facing, KingTilt), Facing, false, nullptr, ETeleportType::TeleportPhysics);
	King->GetPresentationRoot()->SetRelativeRotation(KingTilt * FlightVisualRest);
}
