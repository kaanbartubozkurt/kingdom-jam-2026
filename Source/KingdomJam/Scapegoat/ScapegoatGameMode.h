#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ScapegoatGameMode.generated.h"

class AKingdomJamCharacter;
class AScapegoatKing;
class AStaticMeshActor;
class UMaterialInterface;
class UStaticMesh;

enum class EScapegoatRound : uint8
{
	Playing,
	Victory,
	Defeat,
	Restarting
};

UCLASS()
class AScapegoatGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AScapegoatGameMode();

	virtual void Tick(float DeltaSeconds) override;
	void TryHeadbutt();
	void RestartRound();

	EScapegoatRound GetRoundState() const { return RoundState; }
	float GetTimeRemaining() const;
	float GetHealthFraction() const;
	bool CanHeadbutt() const;
	const FString& GetFeedback() const { return Feedback; }
	FLinearColor GetFeedbackColor() const { return FeedbackColor; }
	const AScapegoatKing* GetKing() const { return King; }
	FVector GetHazardLocation() const;
	const TCHAR* GetHazardName() const;

protected:
	virtual void StartPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round", meta=(ClampMin="1"))
	float RoundDuration = 45.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round", meta=(ClampMin="1"))
	float StartingHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="1"))
	float HeadbuttRange = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="1"))
	float HeadbuttRadius = 56.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float PropImpulseStrength = 950.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float CharacterKnockback = 620.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Headbutt", meta=(ClampMin="0"))
	float HeadbuttCooldown = 0.65f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hazard", meta=(ClampMin="1"))
	float HazardDamage = 25.f;

	UPROPERTY(EditDefaultsOnly, Category="Arena")
	TSubclassOf<AScapegoatKing> KingClass;

private:
	friend class AScapegoatKing;

	void SpawnArena();
	AStaticMeshActor* SpawnShape(UStaticMesh* Mesh, const FVector& Location, const FVector& Scale,
		const FLinearColor& Color, bool bPhysics = false);
	void FireHazard(AScapegoatKing& Target);
	void AdvanceHazard();
	float TransferKingDamage(const AScapegoatKing& Target, float Amount, const AController* EventInstigator, const AActor* Causer);
	void FinishRound(EScapegoatRound Result);
	void ShowFeedback(const FString& Message, const FLinearColor& Color);

	UPROPERTY(Transient)
	TObjectPtr<AKingdomJamCharacter> Goat;

	UPROPERTY(Transient)
	TObjectPtr<AScapegoatKing> King;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> Hazards;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	EScapegoatRound RoundState = EScapegoatRound::Restarting;
	double RoundEndsAt = 0.0;
	float FinalTimeRemaining = 0.f;
	double NextHeadbuttAt = 0.0;
	double FeedbackEndsAt = 0.0;
	int32 ActiveHazard = 0;
	FString Feedback;
	FLinearColor FeedbackColor = FLinearColor::White;
};
