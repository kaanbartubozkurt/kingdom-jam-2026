#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScapegoatAudio.generated.h"

class UAudioComponent;
class USoundBase;

UENUM()
enum class EScapegoatCue : uint8
{
	None,
	Headbutt,
	KingImpact,
	PropCrash,
	BondTransfer,
	GoatPain,
	GoatBleat,
	Crowd,
	Intro,
	Guards,
	Damage,
	Headbutted,
	Insult,
	Recover,
	Victory,
	Catapult,
	Launch,
	FinalBeat
};

UCLASS()
class UScapegoatAudio : public UActorComponent
{
	GENERATED_BODY()

public:
	UScapegoatAudio();

	void PlayEffect(EScapegoatCue Cue, float Gain = 1.f, float Pitch = 1.f);
	void PlayEffect(USoundBase* Sound, float Gain, float Pitch = 1.f);
	void PlayCrowdReaction(float Gain);
	bool TryBleat(float Gain = 1.f);
	void RequestVoice(EScapegoatCue Cue);
	void PlayInterruption(bool bGuard);
	void StopRound();

#if WITH_DEV_AUTOMATION_TESTS
	int32 GetLoadedCueCount() const;
	int32 GetEffectCount(EScapegoatCue Cue) const { return EffectCounts.FindRef(Cue); }
	EScapegoatCue GetActiveVoice() const { return ActiveVoice; }
	EScapegoatCue GetPendingVoice() const { return PendingVoice; }
	const UAudioComponent* GetVoicePlayer() const { return VoicePlayer; }
	bool IsStopped() const { return bStopped && ActiveVoice == EScapegoatCue::None && PendingVoice == EScapegoatCue::None && Effects.IsEmpty(); }
#endif

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void StartVoice(EScapegoatCue Cue, double Now);

	UPROPERTY(EditDefaultsOnly, Category="Audio")
	TMap<EScapegoatCue, TObjectPtr<USoundBase>> Cues;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0"))
	float EffectsVolume = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0"))
	float VoiceVolume = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float VoiceGap = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float InterruptionVoiceCooldown = 6.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float CrowdCooldown = 6.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float BleatCooldown = 1.5f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoicePlayer;

	TArray<TWeakObjectPtr<UAudioComponent>> Effects;
	EScapegoatCue ActiveVoice = EScapegoatCue::None;
	EScapegoatCue PendingVoice = EScapegoatCue::None;
	double VoiceEndsAt = 0.0;
	double NextVoiceAt = 0.0;
	double PendingExpiresAt = 0.0;
	double NextInterruptionVoiceAt = 0.0;
	double NextCrowdAt = 0.0;
	double NextBleatAt = 0.0;
	int32 Interruptions = 0;
	bool bUseInsult = false;
	bool bStopped = false;

#if WITH_DEV_AUTOMATION_TESTS
	TMap<EScapegoatCue, int32> EffectCounts;
#endif
};
