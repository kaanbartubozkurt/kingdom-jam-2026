#include "ScapegoatCourtyardVisuals.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "KingdomJam.h"

namespace
{
	struct FBrazierFlame
	{
		FVector Base;
		FVector Size;
		FLinearColor Color;
	};

	const FBrazierFlame FlameShapes[] = {
		{{-16, -10, 70}, {.27, .23, .42}, {1.f, .17f, .022f}},
		{{14, 5, 72}, {.28, .23, .51}, {1.f, .24f, .029f}},
		{{0, -4, 73}, {.31, .29, .67}, {1.f, .35f, .04f}},
		{{3, 10, 71}, {.24, .20, .41}, {1.f, .46f, .06f}},
		{{-5, -12, 72}, {.16, .15, .41}, {1.f, .75f, .21f}}
	};

	const FName BrazierTintParameter(TEXT("Color"));
	const FLinearColor Iron(.049f, .045f, .037f);
	const FLinearColor Stone(.26f, .20f, .135f);
	const FLinearColor Bronze(.26f, .125f, .045f);
}

void FScapegoatBrazierVisuals::Attach(AStaticMeshActor& Station, UStaticMesh& Cube, UStaticMesh& Cylinder,
	UStaticMesh& Cone, UMaterialInterface& TintMaterial, float HazardRadius)
{
	UStaticMeshComponent& Disc = *Station.GetStaticMeshComponent();
	Disc.SetVisibility(false, false);

	USceneComponent* Root = NewObject<USceneComponent>(&Station);
	Station.AddInstanceComponent(Root);
	Root->SetupAttachment(&Disc);
	// The station's flattened hazard mesh keeps its original transform.
	Root->SetAbsolute(false, false, true);
	Root->RegisterComponent();

	const auto Configure = [&](UStaticMeshComponent& Part, UStaticMesh& Mesh, UMaterialInterface& Material,
		const FLinearColor& Color, bool bShadow = true)
	{
		Station.AddInstanceComponent(&Part);
		Part.SetupAttachment(Root);
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
		Part.SetCastShadow(bShadow);
		Part.SetStaticMesh(&Mesh);
		Part.SetMaterial(0, &Material);
		if (UMaterialInstanceDynamic* Tint = Part.CreateAndSetMaterialInstanceDynamic(0))
		{
			Tint->SetVectorParameterValue(BrazierTintParameter, Color);
		}
	};
	const auto Piece = [&](UStaticMesh& Mesh, const FVector& Position, const FVector& Scale,
		const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator,
		UMaterialInterface* Material = nullptr, bool bShadow = true)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Station);
		Configure(*Part, Mesh, Material ? *Material : TintMaterial, Color, bShadow);
		Part->SetRelativeTransform(FTransform(Rotation, Position, Scale));
		Part->RegisterComponent();
		return Part;
	};

	Piece(Cylinder, FVector(0, 0, 4), FVector(1.33, 1.33, .13), Stone);
	Piece(Cylinder, FVector(0, 0, 12), FVector(1.17, 1.17, .06), Stone * .80f);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const double Angle = (Index + .20) * (2. * PI / 3.);
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0);
		const FVector Foot = Radial * 49. + FVector(0, 0, 14);
		const FVector Top = Radial * 25. + FVector(0, 0, 59);
		const FVector Leg = Top - Foot;
		Piece(Cube, (Foot + Top) * .5, FVector(.12, .13, Leg.Size() / 100.),
			Iron, FRotationMatrix::MakeFromZ(Leg).Rotator());
		Piece(Cube, Foot + FVector(0, 0, 1), FVector(.23, .20, .09), Iron, Radial.Rotation());
	}
	Piece(Cylinder, FVector(0, 0, 39), FVector(.56, .56, .07), Bronze);
	Piece(Cone, FVector(0, 0, 52), FVector(1.12, 1.12, .40), Iron, FRotator(180, 0, 0));
	Piece(Cylinder, FVector(0, 0, 69), FVector(1.07, 1.07, .14), Iron);
	Piece(Cylinder, FVector(0, 0, 74), FVector(1.19, 1.19, .07), Bronze);
	Piece(Cylinder, FVector(0, 0, 78), FVector(1.08, 1.08, .045), Iron);

	constexpr TCHAR PlatePath[] = TEXT("/Game/Scapegoat/Art/Environment/WoodenPlate/SM_WoodenPlate.SM_WoodenPlate");
	if (UStaticMesh* Plate = LoadObject<UStaticMesh>(nullptr, PlatePath))
	{
		const FBoxSphereBounds Bounds = Plate->GetBounds();
		const FVector Scale = FVector(100, 100, 10) / (Bounds.BoxExtent * 2.);
		Piece(*Plate, FVector(0, 0, 76) - Bounds.Origin * Scale, Scale, Iron * .72f);
	}

	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr,
		TEXT("/Game/Scapegoat/VFX/Materials/M_BrazierGlow.M_BrazierGlow"));
	EmberBed = Piece(Cylinder, FVector(0, 0, 80), FVector(.82, .82, .027), FLinearColor(.61f, .115f, .018f), {}, Glow, false);
	ColdBed = Piece(Cylinder, FVector(0, 0, 80), FVector(.82, .82, .027), FLinearColor(.047f, .039f, .035f));
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const double Angle = Index * (2. * PI / 5.);
		const FVector Log(FMath::Cos(Angle) * 22., FMath::Sin(Angle) * 24., 84. + (Index % 2) * 3.);
		Piece(Cube, Log, FVector(.44, .12, .10), FLinearColor(.040f, .027f, .019f),
			FRotator(Index % 2 ? 9 : -12, 18 + Index * 57, 8));
	}

	UInstancedStaticMeshComponent* Pavers = NewObject<UInstancedStaticMeshComponent>(&Station);
	Configure(*Pavers, Cube, TintMaterial, Stone * .66f, false);
	Pavers->RegisterComponent();
	constexpr int32 PaverCount = 18;
	for (int32 Index = 0; Index < PaverCount; ++Index)
	{
		const double Angle = Index * (2. * PI / PaverCount);
		const FVector Radial(FMath::Cos(Angle), FMath::Sin(Angle), 0);
		Pavers->AddInstance(FTransform(Radial.Rotation(), Radial * HazardRadius + FVector(0, 0, -.5),
			FVector(.14, .29, .06)));
	}

	for (const FBrazierFlame& Shape : FlameShapes)
	{
		Flames.Add(Piece(Cone, Shape.Base, Shape.Size, Shape.Color, {}, Glow, false));
	}
	Update(false, false, false, 0.);
}

void FScapegoatBrazierVisuals::Update(bool bLit, bool bDoused, bool bWarning, double Now)
{
	if (!IsPresent())
	{
		return;
	}
	if (EmberBed->GetVisibleFlag() != bLit)
	{
		EmberBed->SetVisibility(bLit);
		ColdBed->SetVisibility(!bLit);
		for (const TWeakObjectPtr<UStaticMeshComponent>& Flame : Flames)
		{
			Flame->SetVisibility(bLit);
		}
	}
	if (bDoused != bWet)
	{
		ColdBed->SetVectorParameterValueOnMaterials(BrazierTintParameter,
			bDoused ? FVector(.078, .119, .132) : FVector(.047, .039, .035));
		bWet = bDoused;
	}
	if (!bLit)
	{
		return;
	}

	for (int32 Index = 0; Index < Flames.Num(); ++Index)
	{
		UStaticMeshComponent* Flame = Flames[Index].Get();
		const FBrazierFlame& Shape = FlameShapes[Index];
		const double Beat = Now * (8.5 + Index * .56) + Index * 2.24;
		const double Height = Shape.Size.Z * (1. + .17 * FMath::Sin(Beat) + (bWarning ? .23 : 0.));
		const FVector Scale(Shape.Size.X, Shape.Size.Y, Height);
		const FRotator Lean(-8. + 10. * FMath::Sin(Beat), Index * 72., 10. * FMath::Cos(Beat * .71));
		Flame->SetRelativeTransform(FTransform(Lean, Shape.Base + FVector(0, 0, Height * 50.), Scale));
	}
}

void ScapegoatCourtyardVisuals::PopulateGrandstands(UWorld& World)
{
	TArray<UStaticMeshComponent*> Stands;
	for (TActorIterator<AStaticMeshActor> Actor(&World); Actor; ++Actor)
	{
		UStaticMeshComponent* Stand = Actor->GetStaticMeshComponent();
		if (Stand && Stand->GetStaticMesh() && Stand->GetStaticMesh()->GetFName() == TEXT("SM_SpectatorGrandstand"))
		{
			Stands.Add(Stand);
		}
	}
	Stands.Sort([](const UStaticMeshComponent& A, const UStaticMeshComponent& B)
	{
		const FVector First = A.GetComponentLocation();
		const FVector Second = B.GetComponentLocation();
		return First.X == Second.X ? First.Y < Second.Y : First.X < Second.X;
	});

	struct FLook
	{
		UStaticMesh* Mesh;
		UMaterialInterface* Material;
	};
	const struct FLookSet
	{
		const TCHAR* Role;
		const TCHAR* Colors[3];
	} LookSets[] = {
		{TEXT("Male"), {TEXT("Blue"), TEXT("Mustard"), TEXT("Red")}},
		{TEXT("Female"), {TEXT("Brown"), TEXT("Burgundy"), TEXT("Olive")}},
	};
	TArray<FLook, TInlineAllocator<8>> Looks;
	for (const FLookSet& Set : LookSets)
	{
		const FString Folder = FString::Printf(TEXT("/Game/Scapegoat/Art/Characters/%sSpectator/"), Set.Role);
		const FString Name = FString::Printf(TEXT("SM_%sSpectator"), Set.Role);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Folder + Name + TEXT(".") + Name));
		if (!Mesh)
		{
			continue;
		}
		Looks.Add({Mesh, Mesh->GetMaterial(0)});
		for (const TCHAR* Color : Set.Colors)
		{
			const FString Variant = FString::Printf(TEXT("T_Spectator_%s_%s_Mat"), Set.Role, Color);
			if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *(Folder + Variant + TEXT(".") + Variant)))
			{
				Looks.Add({Mesh, Material});
			}
		}
	}
	if (Looks.IsEmpty() || Stands.IsEmpty())
	{
		return;
	}

	AActor* Crowd = World.SpawnActor<AActor>();
	if (!Crowd)
	{
		return;
	}
	Crowd->Tags.Add(TEXT("ScapegoatGrandstandCrowd"));
	Crowd->SetActorEnableCollision(false);
	USceneComponent* Root = NewObject<USceneComponent>(Crowd);
	Crowd->AddInstanceComponent(Root);
	Crowd->SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Static);
	Root->RegisterComponent();

	// Stand-local tread positions measured on the imported mesh. Both assets face local +Y.
	const FVector Treads[] = {{-128., 83., 72.7}, {111., -104., 162.2}, {148., 88., 72.7}};
	FRandomStream Variation(5012);
	int32 SpectatorCount = 0;
	for (int32 StandIndex = 0; StandIndex < Stands.Num(); ++StandIndex)
	{
		const FTransform StandTransform = Stands[StandIndex]->GetComponentTransform();
		const int32 Seats = StandIndex % 3 == 0 ? 3 : 2;
		const float Side = StandIndex % 2 == 0 ? 1.f : -1.f;
		for (int32 SeatIndex = 0; SeatIndex < Seats; ++SeatIndex)
		{
			const FLook& Look = Looks[(SpectatorCount * 5 + StandIndex / 3) % Looks.Num()];
			const FVector Tread = Treads[SeatIndex];
			const FVector Foot = StandTransform.TransformPosition(
				FVector(Side * Tread.X + Variation.FRandRange(-10.f, 10.f), Tread.Y, Tread.Z));
			const FQuat Facing = StandTransform.GetRotation()
				* FRotator(0.f, Variation.FRandRange(-17.f, 17.f), 0.f).Quaternion();
			const float Scale = Variation.FRandRange(.94f, 1.02f);
			UStaticMeshComponent* Spectator = NewObject<UStaticMeshComponent>(Crowd);
			Crowd->AddInstanceComponent(Spectator);
			Spectator->SetupAttachment(Root);
			Spectator->SetMobility(EComponentMobility::Static);
			Spectator->SetStaticMesh(Look.Mesh);
			Spectator->SetMaterial(0, Look.Material);
			Spectator->SetCollisionProfileName(TEXT("NoCollision"));
			Spectator->SetCanEverAffectNavigation(false);
			Spectator->SetGenerateOverlapEvents(false);
			Spectator->ComponentTags.Add(TEXT("ScapegoatGrandstandSpectator"));
			Spectator->SetWorldTransform(FTransform(Facing, Foot, FVector(Scale)));
			Spectator->RegisterComponent();
			++SpectatorCount;
		}
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG50B grandstands: %d stands, %d static spectators, %d appearances"),
		Stands.Num(), SpectatorCount, Looks.Num());
}

void ScapegoatCourtyardVisuals::BalanceLighting(UWorld& World)
{
	if (!FApp::CanEverRender())
	{
		return;
	}
	for (TActorIterator<ADirectionalLight> Light(&World); Light; ++Light)
	{
		ULightComponent* Sun = Light->GetLightComponent();
		Sun->SetIntensity(Sun->Intensity * .82f);
		Sun->SetLightColor(FLinearColor(1.f, .97f, .91f));
	}
	for (TActorIterator<ASkyLight> Light(&World); Light; ++Light)
	{
		USkyLightComponent* Sky = Light->GetLightComponent();
		Sky->SetIntensity(Sky->Intensity * 1.17f);
	}
	if (APostProcessVolume* Volume = World.SpawnActor<APostProcessVolume>())
	{
		Volume->bUnbound = true;
		Volume->Settings.bOverride_MotionBlurAmount = true;
		Volume->Settings.MotionBlurAmount = 0.f;
	}
}
