#pragma once

#include "Commandlets/Commandlet.h"
#include "ScapegoatGoatAssetsCommandlet.generated.h"

UCLASS()
class UScapegoatGoatAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
