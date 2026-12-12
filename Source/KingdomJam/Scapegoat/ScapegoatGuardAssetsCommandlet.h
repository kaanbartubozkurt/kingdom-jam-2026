#pragma once

#include "Commandlets/Commandlet.h"
#include "ScapegoatGuardAssetsCommandlet.generated.h"

UCLASS()
class UScapegoatGuardAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
