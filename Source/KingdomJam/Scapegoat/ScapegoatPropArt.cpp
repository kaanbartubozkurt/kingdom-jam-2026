#include "ScapegoatPropArt.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "KingdomJam.h"

namespace
{
	const TCHAR* AssetPath(EScapegoatPropArt Art)
	{
		switch (Art)
		{
		case EScapegoatPropArt::Barrel: return TEXT("/Game/Scapegoat/Art/Environment/WoodenBarrel/SM_WoodenBarrel.SM_WoodenBarrel");
		case EScapegoatPropArt::Crate: return TEXT("/Game/Scapegoat/Art/Environment/WoodenCrate/SM_WoodenCrate.SM_WoodenCrate");
		case EScapegoatPropArt::Table: return TEXT("/Game/Scapegoat/Art/Environment/WoodenTable/SM_WoodenTable.SM_WoodenTable");
		case EScapegoatPropArt::Chair: return TEXT("/Game/Scapegoat/Art/Environment/WoodenChair/SM_WoodenChair.SM_WoodenChair");
		case EScapegoatPropArt::WaterBarrel: return TEXT("/Game/Scapegoat/Art/Environment/WaterBarrel/SM_WaterBarrel.SM_WaterBarrel");
		case EScapegoatPropArt::Mug: return TEXT("/Game/Scapegoat/Art/Environment/WoodenMug/SM_WoodenMug.SM_WoodenMug");
		case EScapegoatPropArt::Plate: return TEXT("/Game/Scapegoat/Art/Environment/WoodenPlate/SM_WoodenPlate.SM_WoodenPlate");
		case EScapegoatPropArt::Bread: return TEXT("/Game/Scapegoat/Art/Environment/bread/SM_Bread.SM_Bread");
		case EScapegoatPropArt::Chicken: return TEXT("/Game/Scapegoat/Art/Environment/RoastedChicken/SM_RoastedChicken.SM_RoastedChicken");
		}
		checkNoEntry();
		return nullptr;
	}

	UStaticMeshComponent& CreateVisual(AStaticMeshActor& Prop, UStaticMesh& Mesh, FName Name)
	{
		UStaticMeshComponent& Visual = *NewObject<UStaticMeshComponent>(&Prop, Name);
		Prop.AddInstanceComponent(&Visual);
		Visual.SetupAttachment(Prop.GetStaticMeshComponent());
		Visual.SetMobility(EComponentMobility::Movable);
		Visual.SetStaticMesh(&Mesh);
		Visual.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Visual.SetGenerateOverlapEvents(false);
		Visual.SetCanEverAffectNavigation(false);
		return Visual;
	}

	void AttachWaterBadge(AStaticMeshActor& Prop, const FBoxSphereBounds& Bounds)
	{
		UStaticMeshComponent& Body = *Prop.GetStaticMeshComponent();
		UStaticMesh* Disc = Body.GetStaticMesh();
		UStaticMeshComponent& Badge = CreateVisual(Prop, *Disc, TEXT("ScapegoatWaterBadge"));
		// Share the body material so the reserve activation and douse tint updates reach the badge.
		Badge.SetMaterial(0, Body.GetMaterial(0));
		Badge.SetRelativeLocation(Bounds.Origin + Bounds.BoxExtent * FVector(0.0, -0.975, 0.30));
		Badge.SetRelativeRotation(FRotator(0.0, 0.0, 90.0));
		Badge.SetRelativeScale3D(FVector(0.17, 0.17, 0.035));
		Badge.RegisterComponent();
	}
}

void ScapegoatPropArt::Attach(AStaticMeshActor& Prop, EScapegoatPropArt Art)
{
	const TCHAR* Path = AssetPath(Art);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
	if (!Mesh || Mesh->GetBounds().BoxExtent.GetMin() <= UE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogKingdomJam, Warning, TEXT("Unable to fit prop art %s on %s"), Path, *Prop.GetName());
		return;
	}

	UStaticMeshComponent& Body = *Prop.GetStaticMeshComponent();
	const FBoxSphereBounds BodyBounds = Body.GetStaticMesh()->GetBounds();
	const FBoxSphereBounds ArtBounds = Mesh->GetBounds();
	// The body keeps its transform and physics shape. Fit the art in body space, including its import pivot.
	const FVector Scale = BodyBounds.BoxExtent / ArtBounds.BoxExtent;
	UStaticMeshComponent& Visual = CreateVisual(Prop, *Mesh, TEXT("ScapegoatPropArt"));
	Visual.SetRelativeTransform(FTransform(FQuat::Identity, BodyBounds.Origin - ArtBounds.Origin * Scale, Scale));
	Visual.RegisterComponent();
	Body.SetVisibility(false, false);

	if (Art == EScapegoatPropArt::WaterBarrel)
	{
		AttachWaterBadge(Prop, BodyBounds);
	}
}
