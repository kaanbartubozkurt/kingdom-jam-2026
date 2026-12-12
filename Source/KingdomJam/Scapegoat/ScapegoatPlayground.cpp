#include "ScapegoatPlayground.h"
#include "ScapegoatPropArt.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "ScapegoatAudio.h"
#include "ScapegoatKing.h"

namespace
{
	const FVector GoatMark(0.f, -700.f, 0.f);
	const FVector KingMark(0.f, -245.f, 0.f);
	const FVector GuardMark(-324.f, -225.f, 0.f);
	const FVector SecondGuardMark(-324.f, -13.f, 0.f);
	const FVector CrateMark(320.f, -274.f, 0.f);
	const FLinearColor BaseSlate(0.10f, 0.15f, 0.22f);
	const FLinearColor RelayColor(0.38f, 0.96f, 0.78f);
	const FName PlaygroundTintParameter(TEXT("Color"));
	constexpr double GuardLaunchCooldown = 1.30;
}

AScapegoatPlayground::AScapegoatPlayground()
{
	RoundDuration = 30.f;
}

void AScapegoatPlayground::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Requested = UGameplayStatics::ParseOption(Options, TEXT("Impact"));
	bFocusedHeadbutt = UGameplayStatics::HasOption(Options, TEXT("SG20"));
	if (bFocusedHeadbutt || Requested.Equals(TEXT("Heavy"), ESearchCase::IgnoreCase))
	{
		Preset = EScapegoatImpactPreset::Heavy;
	}
	else if (Requested.Equals(TEXT("Arcade"), ESearchCase::IgnoreCase))
	{
		Preset = EScapegoatImpactPreset::Arcade;
	}

	// Classic reproduces the SG-17 greybox's impact tuning for the same playground fixture.
	bPropChainReactions = true;
	GuardFreeShoveScale = 0.46f;
	StrongImpactThreshold = 0.66f;
	ImpactTiltDegrees = 28.f;
	ImpactStumbleDistance = 13.f;
	MaxMomentumKnockback = 1010.f;
	MaxMomentumPropImpulse = 1450.f;
	PropImpulseLift = 0.15f;
	if (Preset != EScapegoatImpactPreset::Classic)
	{
		const bool bArcade = Preset == EScapegoatImpactPreset::Arcade;
		MaxMomentumKnockback = bArcade ? 1950.f : 1330.f;
		SprintImpactLift = bArcade ? 590.f : 390.f;
		AirborneImpactSpin = bArcade ? 360.f : 160.f;
		MaxMomentumPropImpulse = bArcade ? 2600.f : 2050.f;
		PropImpulseLift = bArcade ? 0.13f : 0.10f;
		bShowPropRelay = true;
	}
	if (bFocusedHeadbutt)
	{
		ConfigureDynamicImpacts();
		PracticeEndsAt = 0.f;
		GuardEndsAt = RoundDuration + 1.f;
		GuardPursuitDelay = 0.f;
		AirborneImpactSpin = 0.f;
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG19 physical playground preset: %s"), GetImpactPresetName());
}

const TCHAR* AScapegoatPlayground::GetImpactPresetName() const
{
	switch (Preset)
	{
	case EScapegoatImpactPreset::Heavy: return TEXT("Heavy");
	case EScapegoatImpactPreset::Arcade: return TEXT("Arcade");
	default: return TEXT("Classic");
	}
}

const AActor* AScapegoatPlayground::GetCrateLead() const
{
	return CrateLead.Get();
}

const AActor* AScapegoatPlayground::GetPursuitCover() const
{
	return PursuitCover.Get();
}

FString AScapegoatPlayground::GetArenaOptions() const
{
	return FString::Printf(TEXT("game=ScapegoatPlayground?Impact=%s%s"), GetImpactPresetName(), bFocusedHeadbutt ? TEXT("?SG20") : TEXT(""));
}

void AScapegoatPlayground::OnKingPhaseChanged()
{
	if (bFocusedHeadbutt)
	{
		Super::OnKingPhaseChanged();
	}
}

FTransform AScapegoatPlayground::GetGoatStart() const
{
	const float HalfHeight = Goat->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return FTransform(FRotator(0.f, 90.f, 0.f), AtFloor(FindAnchor(TEXT("ArenaOrigin")) + GoatMark, HalfHeight + 2.f));
}

void AScapegoatPlayground::SpawnArena()
{
	const FVector Origin = FindAnchor(TEXT("ArenaOrigin"));
	// Flat markers reuse the courtyard's two-station startup contract without enabling demonstrations.
	Hazards.Add(SpawnShape(CylinderMesh, AtFloor(Origin + KingMark, 2.f), FVector(1.7f, 1.7f, 0.04f), BaseSlate));
	Hazards.Add(SpawnShape(CylinderMesh, AtFloor(Origin + GuardMark, 2.f), FVector(1.7f, 1.7f, 0.04f), BaseSlate));
	SpawnShape(CylinderMesh, AtFloor(Origin + CrateMark, 2.f), FVector(1.8f, 1.8f, 0.04f), BaseSlate);

	const float KingHeight = KingClass.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	King = GetWorld()->SpawnActor<AScapegoatKing>(KingClass, AtFloor(Origin + KingMark, KingHeight + 2.f),
		FRotator(0.f, -90.f, 0.f));
	const float GuardHeight = GetDefault<ACharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
	UStaticMeshComponent* Armor = nullptr;
	Guard = SpawnGuard(AtFloor(Origin + GuardMark, GuardHeight), Armor);
	GuardArmor = Armor;
	UStaticMeshComponent* SecondArmor = nullptr;
	const FVector Flank = bFocusedHeadbutt ? FVector(-425.f, -8.f, 0.f) : SecondGuardMark;
	PatrolGuard = SpawnGuard(AtFloor(Origin + Flank, GuardHeight), SecondArmor);
	PatrolArmor = SecondArmor;
	if (SecondArmor)
	{
		SecondArmor->SetVectorParameterValueOnMaterials(PlaygroundTintParameter, FVector(0.75f, 0.28f, 0.50f));
	}
	for (ACharacter* Fighter : { static_cast<ACharacter*>(King.Get()), Guard.Get(), PatrolGuard.Get() })
	{
		if (IsValid(Fighter))
		{
			EnablePropContacts(*Fighter);
			if (bFocusedHeadbutt && Fighter != King)
			{
				Fighter->GetCharacterMovement()->bOrientRotationToMovement = true;
			}
		}
	}

	const auto Place = [&](UStaticMesh* Mesh, const FVector& Point, const FVector& Scale,
		const FLinearColor& Color, float Mass, FName Tag, EScapegoatPropArt Art)
	{
		const float HalfHeight = Mesh->GetBounds().BoxExtent.Z * Scale.Z;
		AStaticMeshActor* Prop = SpawnShape(Mesh, AtFloor(Origin + Point, HalfHeight + 2.f), Scale, Color, true);
		if (Prop)
		{
			Prop->Tags.Add(Tag);
			UStaticMeshComponent* Body = Prop->GetStaticMeshComponent();
			Body->SetMassOverrideInKg(NAME_None, Mass, true);
			Body->SetLinearDamping(0.17f);
			Body->SetAngularDamping(0.46f);
			RegisterImpactProp(*Prop);
			ScapegoatPropArt::Attach(*Prop, Art);
		}
		return Prop;
	};
	CrateLead = Place(CubeMesh, CrateMark, FVector(0.66f), FLinearColor(0.14f, 0.88f, 0.48f), 14.f,
		TEXT("PlaygroundLead"), EScapegoatPropArt::Crate);
	Place(CubeMesh, CrateMark + FVector(0.f, 103.f, 0.f), FVector(0.64f), FLinearColor(0.06f, 0.68f, 0.75f), 12.f,
		TEXT("PlaygroundRelay"), EScapegoatPropArt::Crate);
	Place(CubeMesh, CrateMark + FVector(5.f, 203.f, 0.f), FVector(0.62f), FLinearColor(0.06f, 0.68f, 0.75f), 12.f,
		TEXT("PlaygroundEnd"), EScapegoatPropArt::Crate);
	Place(CylinderMesh, FVector(500.f, -265.f, 0.f), FVector(0.66f, 0.66f, 0.79f), FLinearColor(0.94f, 0.48f, 0.12f), 16.f,
		TEXT("PlaygroundBarrel"), EScapegoatPropArt::Barrel);
	Place(CubeMesh, FVector(321.f, 93.f, 0.f), FVector(1.46f, 0.74f, 0.67f), FLinearColor(0.63f, 0.32f, 0.13f), 29.f,
		TEXT("ScapegoatTable"), EScapegoatPropArt::Table);
	if (bFocusedHeadbutt)
	{
		PursuitCover = Place(CubeMesh, FVector(-160.f, -420.f, 0.f), FVector(0.73f, 1.36f, 0.73f),
			FLinearColor(0.14f, 0.63f, 0.37f), 24.f, TEXT("PlaygroundCover"), EScapegoatPropArt::Table);
		if (PursuitCover)
		{
			PursuitCover->Tags.Add(TEXT("ScapegoatTable"));
		}
	}
}

int32 AScapegoatPlayground::GetGuardIndex(const ACharacter& Fighter) const
{
	return &Fighter == Guard.Get() ? 0 : &Fighter == PatrolGuard.Get() ? 1 : INDEX_NONE;
}

bool AScapegoatPlayground::TryLaunchGuard(ACharacter& GuardTarget, const FVector& LaunchVelocity)
{
	const int32 Index = GetGuardIndex(GuardTarget);
	const double Now = GetWorld()->GetTimeSeconds();
	if (Index == INDEX_NONE || Now < NextLaunchAt[Index] || !GuardTarget.GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	NextLaunchAt[Index] = Now + GuardLaunchCooldown;
	TrackGuardFlight(GuardTarget);
	GuardTarget.LaunchCharacter(LaunchVelocity, true, true);
	return true;
}

void AScapegoatPlayground::UpdateGuards()
{
	if (bFocusedHeadbutt)
	{
		Super::UpdateGuards();
	}
}

bool AScapegoatPlayground::ResolveGuardRelay(ACharacter& Source, ACharacter& Receiver, const FVector& Direction)
{
	if (bFocusedHeadbutt)
	{
		return Super::ResolveGuardRelay(Source, Receiver, Direction);
	}
	const int32 ReceiverIndex = GetGuardIndex(Receiver);
	const double Now = GetWorld()->GetTimeSeconds();
	if (ReceiverIndex == INDEX_NONE || Now < NextLaunchAt[ReceiverIndex])
	{
		return false;
	}
	const float Speed = Source.GetVelocity().Size2D();
	const bool bArcade = Preset == EScapegoatImpactPreset::Arcade;
	const float Carry = FMath::Min(Speed * 0.55f, bArcade ? 1020.f : 790.f);
	const float Lift = bArcade ? 315.f : 235.f;
	NextLaunchAt[ReceiverIndex] = Now + GuardLaunchCooldown;
	Receiver.LaunchCharacter(Direction * Carry + FVector(0.f, 0.f, Lift), true, true);
	Source.GetCharacterMovement()->Velocity *= FVector(0.65f, 0.65f, 1.f);
	PlayVisualImpact(Receiver, Direction, 0.84f, Lift);
	ShowFeedback(TEXT("GUARD CHAIN!"), RelayColor);
	RoundAudio->PlayEffect(EScapegoatCue::PropCrash, 0.72f, 0.89f);
	UE_LOG(LogKingdomJam, Display, TEXT("SG19 guard relay: %s to %s at %.0f cm/s"), *Source.GetName(), *Receiver.GetName(), Carry);
	return true;
}
