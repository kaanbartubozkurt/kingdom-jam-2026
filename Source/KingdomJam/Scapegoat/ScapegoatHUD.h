#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ScapegoatHUD.generated.h"

UCLASS()
class AScapegoatHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
