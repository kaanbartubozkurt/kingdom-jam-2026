#include "ScapegoatFullGame.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "KingdomJam.h"
#include "ScapegoatAudio.h"
#include "ScapegoatPropArt.h"

namespace
{
	const FLinearColor WaterBlue(0.06f, 0.68f, 0.94f);
	const FLinearColor ReserveBlue(0.10f, 0.36f, 0.56f);
	const FLinearColor DryBlue(0.14f, 0.25f, 0.31f);
	const FLinearColor BanquetRed(0.73f, 0.17f, 0.24f);
	const FLinearColor GobletGold(1.f, 0.74f, 0.12f);
	const FLinearColor CoverGreen(0.13f, 0.64f, 0.38f);
	const FName SabotageTintParameter(TEXT("Color"));
	constexpr float DouseRadius = 148.f;
	constexpr float SteamDuration = 1.15f;
}

void AScapegoatFullGame::SpawnSabotageProps()
{
	const auto Place = [this](EScapegoatPropArt Art, UStaticMesh* Mesh, const FVector& Position, const FVector& Scale,
		const FLinearColor& Color, float Mass, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		AStaticMeshActor* Prop = SpawnShape(Mesh, Position, Scale, Color, true, Rotation);
		if (Prop)
		{
			if (Art == EScapegoatPropArt::Table || Art == EScapegoatPropArt::Crate)
			{
				Prop->Tags.Add(TEXT("ScapegoatWoodenProp"));
			}
			else if (Art == EScapegoatPropArt::Mug || Art == EScapegoatPropArt::Plate
				|| Art == EScapegoatPropArt::Bread || Art == EScapegoatPropArt::Chicken)
			{
				Prop->Tags.Add(LooseTabletopTag);
			}
			UStaticMeshComponent* Body = Prop->GetStaticMeshComponent();
			Body->SetMassOverrideInKg(NAME_None, Mass, true);
			Body->SetLinearDamping(0.19f);
			Body->SetAngularDamping(0.52f);
			RegisterImpactProp(*Prop);
			ScapegoatPropArt::Attach(*Prop, Art);
		}
		return Prop;
	};

	const auto AddCeremonyProp = [&](EScapegoatPropArt Art, UStaticMesh* Mesh, const FVector& Position, const FVector& Scale,
		const FLinearColor& Color, float Mass, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		AStaticMeshActor* Prop = Place(Art, Mesh, Position, Scale, Color, Mass, Rotation);
		if (Prop)
		{
			CeremonyProps.Add(Prop);
			CeremonyStarts.Add(Position);
		}
		return Prop;
	};

	const FVector Offering = AtFloor(FindAnchor(TEXT("GoatStart")) + FVector(125.f, 345.f, 0.f), 0.f);
	AStaticMeshActor* Table = AddCeremonyProp(EScapegoatPropArt::Table, CubeMesh, Offering + FVector(0.f, 0.f, 31.f),
		FVector(1.20f, 0.69f, 0.58f), BanquetRed, 22.f);
	for (const float X : { -34.f, 34.f })
	{
		AddCeremonyProp(EScapegoatPropArt::Mug, CylinderMesh, Offering + FVector(X, 0.f, 78.f),
			FVector(0.29f, 0.29f, 0.33f), GobletGold, 6.f);
	}

	if (Table)
	{
		// One chair and four loose items share the toast's existing displacement check.
		// Keep the tabletop pieces separate so a resting arrangement doesn't spoil the toast.
		AddCeremonyProp(EScapegoatPropArt::Chair, CubeMesh, AtFloor(Offering + FVector(-102.f, 2.f, 0.f), 43.f),
			FVector(0.50f, 0.49f, 0.82f), BanquetRed, 9.f, FRotator(0.f, -90.f, 0.f));
		for (const float X : { -42.f, 42.f })
		{
			AddCeremonyProp(EScapegoatPropArt::Plate, CylinderMesh, Offering + FVector(X, -24.f, 63.f),
				FVector(0.23f, 0.17f, 0.04f), GobletGold, 1.25f);
		}
		AddCeremonyProp(EScapegoatPropArt::Bread, CubeMesh, Offering + FVector(0.f, 20.f, 67.f),
			FVector(0.23f, 0.17f, 0.12f), GobletGold, 1.25f);
		AddCeremonyProp(EScapegoatPropArt::Chicken, CubeMesh, Offering + FVector(0.f, -11.f, 71.f),
			FVector(0.22f, 0.29f, 0.20f), BanquetRed, 2.f);
	}

	const FVector Duel = FindAnchor(TEXT("GuardStation"));
	const FVector CoverOffset = bIntentionalPropLayout ? FVector(-87.f, -202.f, 0.f) : FVector(194.f, -222.f, 0.f);
	const FRotator CoverRotation(0.f, bIntentionalPropLayout ? 90.f : 0.f, 0.f);
	if (AStaticMeshActor* Cover = Place(EScapegoatPropArt::Table, CubeMesh, AtFloor(Duel + CoverOffset, 39.f),
		FVector(1.36f, 0.68f, 0.73f), CoverGreen, 28.f, CoverRotation))
	{
		Cover->Tags.Add(TEXT("ScapegoatTable"));
		Cover->Tags.Add(TEXT("ScapegoatDuelCover"));
	}

	const FVector Fire = FindAnchor(TEXT("FireStation"));
	const FVector PrimaryBarrel = bIntentionalPropLayout ? FVector(-245.f, -190.f, 0.f) : FVector(-288.f, -270.f, 0.f);
	for (const FVector Offset : { PrimaryBarrel, FVector(255.f, -260.f, 0.f) })
	{
		const bool bSpare = !bOrganicFestival && !WaterBarrels.IsEmpty();
		WaterBarrels.Add(Place(EScapegoatPropArt::WaterBarrel, CylinderMesh, AtFloor(Fire + Offset, 43.f), FVector(0.66f, 0.66f, 0.80f),
			bSpare ? ReserveBlue : WaterBlue, 18.f));
	}
	const FVector LeadCrate = bIntentionalPropLayout ? FVector(-520.f, 0.f, 0.f) : FVector(-415.f, 98.f, 0.f);
	const FVector RelayCrate = bIntentionalPropLayout ? FVector(-355.f, 0.f, 0.f) : FVector(-318.f, 119.f, 0.f);
	for (const FVector Offset : { LeadCrate, RelayCrate })
	{
		Place(EScapegoatPropArt::Crate, CubeMesh, AtFloor(Fire + Offset, 35.f), FVector(0.64f), CoverGreen, 14.f);
	}
}

void AScapegoatFullGame::SpawnChaosProps()
{
	struct FChaosPlacement
	{
		FVector Offset;
		FName Role;
		bool bBarrel;
	};
	const FChaosPlacement Placements[] = {
		{ FVector(-740, 410, 0), TEXT("SG44BWestLead"), true },
		{ FVector(-678, 258, 0), TEXT("SG44BWestRelay"), false },
		{ FVector(-616, 106, 0), TEXT("SG44BWestEnd"), false },
		{ FVector(210, 225, 0), TEXT("SG44BEastLead"), true },
		{ FVector(210, 380, 0), TEXT("SG44BEastRelay"), false },
	};
	const FVector Fire = FindAnchor(TEXT("FireStation"));
	const FLinearColor WoodFallback(0.39f, 0.20f, 0.08f);
	for (const FChaosPlacement& Placement : Placements)
	{
		const bool bBarrel = Placement.bBarrel;
		const FVector Size = bBarrel ? FVector(0.66f, 0.66f, 0.80f) : FVector(0.64f);
		AStaticMeshActor* Prop = SpawnShape(bBarrel ? CylinderMesh : CubeMesh,
			AtFloor(Fire + Placement.Offset, bBarrel ? 43.f : 35.f), Size, WoodFallback, true);
		if (!Prop)
		{
			continue;
		}
		Prop->Tags.Append({TEXT("Day04"), TEXT("SG44BChaosProp"), TEXT("ScapegoatWoodenProp"), Placement.Role});
		UStaticMeshComponent& Body = *Prop->GetStaticMeshComponent();
		Body.SetMassOverrideInKg(NAME_None, bBarrel ? 18.f : 14.f, true);
		Body.SetLinearDamping(0.19f);
		Body.SetAngularDamping(0.52f);
		Body.SetNotifyRigidBodyCollision(true);
		Body.SetUseCCD(true);
		ScapegoatPropArt::Attach(*Prop, bBarrel ? EScapegoatPropArt::Barrel : EScapegoatPropArt::Crate);
	}
}

const AActor* AScapegoatFullGame::GetCeremonyTable() const
{
	return CeremonyProps.IsEmpty() ? nullptr : CeremonyProps[0].Get();
}

const AActor* AScapegoatFullGame::GetWaterBarrel() const
{
	if (bOrganicFestival)
	{
		for (const AActor* Barrel : WaterBarrels)
		{
			if (IsValid(Barrel) && !UsedWaterBarrels.Contains(Barrel))
			{
				return Barrel;
			}
		}
		return nullptr;
	}
	const int32 Index = bSpareWaterActive ? 1 : 0;
	return WaterBarrels.IsValidIndex(Index) ? WaterBarrels[Index].Get() : nullptr;
}

const AActor* AScapegoatFullGame::GetReserveWaterBarrel() const
{
	if (bOrganicFestival)
	{
		const AActor* Primary = GetWaterBarrel();
		for (const AActor* Barrel : WaterBarrels)
		{
			if (IsValid(Barrel) && Barrel != Primary && !UsedWaterBarrels.Contains(Barrel))
			{
				return Barrel;
			}
		}
		return nullptr;
	}
	return !bSpareWaterActive && WaterBarrels.IsValidIndex(1) ? WaterBarrels[1].Get() : nullptr;
}

void AScapegoatFullGame::UpdateSabotage()
{
	if (FestivalDay == 1 && !bCeremonySpoiled)
	{
		for (int32 Index = 0; Index < CeremonyProps.Num(); ++Index)
		{
			const AStaticMeshActor* Piece = CeremonyProps[Index];
			if (IsValid(Piece) && FVector::DistSquared(Piece->GetActorLocation(), CeremonyStarts[Index]) > FMath::Square(52.f))
			{
				bCeremonySpoiled = true;
				if (!AcknowledgeFestivalSabotage(TEXT("royal toast spoiled")))
				{
					NoteKingSetback(TEXT("the royal toast"));
					RoundAudio->PlayCrowdReaction(0.9f);
				}
				if (bFestivalDepth)
				{
					DelayDuelForSpoiledToast();
					ShowFeedback(TEXT("TOAST RUINED! DUEL DELAYED"), GobletGold);
				}
				else
				{
					ShowFeedback(TEXT("THE ROYAL TOAST IS TOAST"), GobletGold);
				}
				UE_LOG(LogKingdomJam, Display, TEXT("SG17 royal toast spoiled by a displaced prop at %.2fs"), GetElapsed());
				break;
			}
		}
	}

	if (FestivalDay == 4 && !bSpareWaterActive)
	{
		bSpareWaterActive = true;
		SetFireDoused(false);
		if (!bOrganicFestival && WaterBarrels.IsValidIndex(1) && IsValid(WaterBarrels[1]))
		{
			WaterBarrels[1]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(SabotageTintParameter, FVector(WaterBlue));
		}
		ShowFeedback(TEXT("THE BRAZIER IS LIT FOR ROYAL CHAOS"), GobletGold);
	}

	if (bFestivalDepth && (FestivalDay < 3 || FestivalDay > 4))
	{
		return;
	}
	const AActor* Brazier = GetBrazier();
	if (IsFireDoused() || !IsValid(Brazier))
	{
		return;
	}
	const int32 First = bOrganicFestival ? 0 : bSpareWaterActive ? 1 : 0;
	const int32 End = bOrganicFestival ? WaterBarrels.Num() : FMath::Min(First + 1, WaterBarrels.Num());
	for (int32 Index = First; Index < End; ++Index)
	{
		AStaticMeshActor* Barrel = WaterBarrels[Index];
		if (!IsValid(Barrel) || !Barrel->GetStaticMeshComponent()->IsSimulatingPhysics()
			|| (bOrganicFestival && UsedWaterBarrels.Contains(Barrel)))
		{
			continue;
		}
		const FVector Delta = Barrel->GetActorLocation() - Brazier->GetActorLocation();
		if (Delta.SizeSquared2D() > FMath::Square(DouseRadius) || FMath::Abs(Delta.Z) > 95.f)
		{
			continue;
		}
		if (bOrganicFestival)
		{
			UsedWaterBarrels.Add(Barrel);
			UE_LOG(LogKingdomJam, Display, TEXT("SG28A water barrel %d used in Act %d"), Index + 1, FestivalDay);
		}
		const bool bWasFireWindingUp = IsFireWindingUp();
		SetFireDoused(true);
		FireDousedAt = GetWorld()->GetTimeSeconds();
		PresentBurst(EScapegoatBurst::Quench, GetBrazierEffectOrigin(26.f), -Delta);
		Barrel->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(SabotageTintParameter, FVector(DryBlue));
		RoundAudio->PlayPhysicalEffect(EScapegoatCue::WaterSplash, Barrel->GetActorLocation(), .78f);
		RoundAudio->PlayPhysicalEffect(EScapegoatCue::FireExtinguish, Brazier->GetActorLocation(), .56f);
		const bool bGuardWarning = (IsValid(Guard) && IsGuardWindingUp(*Guard))
			|| (IsValid(PatrolGuard) && IsGuardWindingUp(*PatrolGuard));
		if (bWasFireWindingUp && bGuardWarning)
		{
			ReportPartialFestivalSave(TEXT("Fire doused"));
		}
		const bool bAcknowledged = !bGuardWarning && (FestivalDay == 3 || bWasFireWindingUp)
			&& AcknowledgeFestivalSabotage(FestivalDay == 3 ? TEXT("brazier doused") : TEXT("final royal threat doused"));
		if (!bAcknowledged)
		{
			RoundAudio->PlayCrowdReaction(0.85f);
			NoteKingSetback(TEXT("a flooded brazier"));
		}
		if (bFestivalDepth)
		{
			const float Restored = RecordFestivalSave(EScapegoatFestivalSave::Douse, !bGuardWarning);
			const FString Reward = Restored > 0.f ? FString::Printf(TEXT("BRAZIER OUT! +%.0f HP"), Restored)
				: FestivalDay == 3 ? TEXT("BRAZIER OUT UNTIL ROYAL CHAOS") : TEXT("BRAZIER OUT FOR GOOD");
			ShowFeedback(Reward, WaterBlue);
		}
		else
		{
			ShowFeedback(TEXT("BRAZIER OUT!"), WaterBlue);
		}
		UE_LOG(LogKingdomJam, Display, TEXT("SG17 water barrel doused the brazier at %.2fs on Day %d; guards remain independent"),
			GetElapsed(), FestivalDay);
		return;
	}
}

bool AScapegoatFullGame::GetSteam(FVector& Origin, float& Progress) const
{
	const AActor* Brazier = GetBrazier();
	const double Age = GetWorld()->GetTimeSeconds() - FireDousedAt;
	if (!IsValid(Brazier) || FireDousedAt < 0.0 || Age >= SteamDuration)
	{
		return false;
	}
	Origin = Brazier->GetActorLocation();
	Progress = static_cast<float>(Age / SteamDuration);
	return true;
}
