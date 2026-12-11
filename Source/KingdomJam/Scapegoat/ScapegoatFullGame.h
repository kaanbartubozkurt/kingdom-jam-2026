#pragma once

#include "ScapegoatCourtyard.h"
#include "ScapegoatFullGame.generated.h"

enum class EScapegoatFinaleStage : uint8
{
	Dormant,
	Approach,
	Boarding,
	Aiming,
	Flight,
	Landed,
	Ending
};

UCLASS()
class AScapegoatFullGame : public AScapegoatCourtyard
{
	GENERATED_BODY()

public:
	AScapegoatFullGame();

	virtual bool DrivesKingForSequence() const override;
	virtual const TCHAR* GetArenaPhaseName() const override;

	EScapegoatFinaleStage GetFinaleStage() const { return Stage; }
	int32 GetSelectedLanding() const { return Aim; }
	bool IsSafeLanding() const { return Aim == 1; }
	bool HasFinalHeadbutt() const { return bFinalHeadbutt; }
	float GetAimFraction() const;
	FString GetFinaleStatus() const;
	const AActor* GetAimControl(int32 Index) const;
	const AActor* GetLandingMarker(int32 Index) const;

protected:
	virtual void SpawnArena() override;
	virtual void UpdateGuards() override;
	virtual bool TryHeadbuttInteraction(AActor& Target) override;
	virtual void OnKingHeadbutted(bool bLaunched) override;
	virtual double GetCombinedEndTime() const override { return CatapultStartsAt; }
	virtual const TCHAR* GetArenaOptions() const override { return TEXT("game=ScapegoatFull"); }

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Timeline", meta=(ClampMin="1", Units="s"))
	float CatapultStartsAt = 135.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Timeline", meta=(ClampMin="1", Units="s"))
	float EndingStartsAt = 170.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="0", Units="s"))
	float BoardingTimeout = 8.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="s"))
	float LaunchOffset = 24.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="s"))
	float MinimumAimWindow = 12.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="0.5", Units="s"))
	float FlightDuration = 2.8f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="cm"))
	float FlightArcHeight = 490.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1", Units="cm"))
	float SeatHeight = 87.f;

	UPROPERTY(EditDefaultsOnly, Category="Full Game|Catapult", meta=(ClampMin="1"))
	float UnsafeLandingDamage = 38.f;

private:
	void RefreshAim();
	void BeginBoarding(double Now, bool bAssisted);
	void BeginAim(double Now);
	void BeginFlight(double Now);
	void ResolveLanding();
	void BeginEnding();
	FVector LandingPosition() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> SetPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> Controls;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AStaticMeshActor>> LandingMarkers;

	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> Arm;

	TArray<FVector, TInlineAllocator<2>> ControlRest;
	TArray<FVector, TInlineAllocator<3>> LandingAnchors;
	double ControlReturnAt[2] = {};
	FVector BaseAnchor = FVector::ZeroVector;
	FVector Pivot = FVector::ZeroVector;
	FVector Seat = FVector::ZeroVector;
	FVector BoardFrom = FVector::ZeroVector;
	FVector FlightEnd = FVector::ZeroVector;
	float KingHalfHeight = 89.f;
	double BoardingDeadline = 0.0;
	double StageStartedAt = 0.0;
	double StageEndsAt = 0.0;
	int32 Aim = 0;
	bool bFinalHeadbutt = false;
	EScapegoatFinaleStage Stage = EScapegoatFinaleStage::Dormant;
};
