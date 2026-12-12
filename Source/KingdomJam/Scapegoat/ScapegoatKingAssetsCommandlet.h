#pragma once

#include "Commandlets/Commandlet.h"
#include "ScapegoatKingAssetsCommandlet.generated.h"

UCLASS()
class UScapegoatKingAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
