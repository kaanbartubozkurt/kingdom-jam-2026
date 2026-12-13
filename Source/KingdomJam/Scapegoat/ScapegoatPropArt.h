#pragma once

#include "CoreMinimal.h"

class AStaticMeshActor;

enum class EScapegoatPropArt : uint8
{
	Barrel,
	Crate,
	Table,
	Chair,
	WaterBarrel,
	Mug,
	Plate,
	Bread,
	Chicken
};

namespace ScapegoatPropArt
{
	void Attach(AStaticMeshActor& Prop, EScapegoatPropArt Art);
}
