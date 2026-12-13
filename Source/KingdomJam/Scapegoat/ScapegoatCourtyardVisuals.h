#pragma once

#include "CoreMinimal.h"

class AStaticMeshActor;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

struct FScapegoatBrazierVisuals
{
	void Attach(AStaticMeshActor& Station, UStaticMesh& Cube, UStaticMesh& Cylinder,
		UStaticMesh& Cone, UMaterialInterface& TintMaterial, float HazardRadius);
	void Update(bool bLit, bool bDoused, bool bWarning, double Now);
	bool IsPresent() const { return EmberBed.IsValid(); }

	static constexpr double FlameOriginHeight = 75.;

private:
	TWeakObjectPtr<UStaticMeshComponent> EmberBed;
	TWeakObjectPtr<UStaticMeshComponent> ColdBed;
	TArray<TWeakObjectPtr<UStaticMeshComponent>, TInlineAllocator<5>> Flames;
	bool bWet = false;
};

namespace ScapegoatCourtyardVisuals
{
	void BalanceLighting(UWorld& World);
	void PopulateGrandstands(UWorld& World);
}
