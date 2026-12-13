#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ScapegoatAudio.generated.h"

class UAudioComponent;
class USceneComponent;
class USoundAttenuation;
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
	FinalBeat,
	FestivalBell,
	RoyalFanfare,
	CrowdCheer,
	CrowdGasp,
	CatapultLaunch,
	CatapultCrank,
	HayLanding,
	KingFall,
	GoatAngry,
	ArmorImpact,
	ArmorFall,
	SpearClatter,
	KingGrunt,
	GuardSurprise,
	WaterSplash,
	FireExtinguish,
	WoodCollapse,
	FestivalAmbience,
	MenuMusic,
	CeremonyMusic,
	ChaosMusic,
	RoyalPuff,
	AirSlamImpact
};

UCLASS()
class UScapegoatAudio : public UActorComponent
{
	GENERATED_BODY()

public:
	UScapegoatAudio();

	void PlayEffect(EScapegoatCue Cue, float Gain = 1.f, float Pitch = 1.f);
	bool PlayPhysicalEffect(EScapegoatCue Cue, const FVector& Location, float Gain, float Pitch = 1.f);
	void PlayRoyalPuff(const FVector& Location);
	void PlayCatchAnticipation(USceneComponent& Source);
	void StopCatchAnticipation();
	void PlayAirSlamImpact(const FVector& Location);
	void EnableFestivalAudio(float CrowdGain);
	bool IsFestivalAudioEnabled() const { return bFestivalAudio; }
	void PlayFestivalDay(int32 Day, USoundBase* BellOverride, float BellGain);
	void PlayMenuMusic();
	void FadeFestivalMusic(bool bVictory);
	bool PlayFestivalEffect(EScapegoatCue Cue, float Gain = 1.f);
	void ReactToBondDamage(float Damage, bool bFatal);
	void PlayCrowdReaction(float Gain);
	bool TryBleat(float Gain = 1.f, bool bContextual = false);
	void RequestVoice(EScapegoatCue Cue, float Delay = 0.f);
	void RequestBondVoice();
	void PlayInterruption(bool bGuard);
	void NoteKingHeadbutt(bool bBraced);
	bool TryPlayKingFrustration();
	void StopRound();

#if WITH_DEV_AUTOMATION_TESTS
	int32 GetLoadedCueCount() const;
	bool HasCue(EScapegoatCue Cue) const { return IsValid(Cues.FindRef(Cue).Get()); }
	int32 GetEffectCount(EScapegoatCue Cue) const { return EffectCounts.FindRef(Cue); }
	int32 GetVoiceCount(EScapegoatCue Cue) const { return VoiceCounts.FindRef(Cue); }
	EScapegoatCue GetActiveVoice() const { return ActiveVoice; }
	EScapegoatCue GetPendingVoice() const { return PendingVoice; }
	const UAudioComponent* GetVoicePlayer() const { return VoicePlayer; }
	const UAudioComponent* GetGoatVoicePlayer() const { return GoatVoicePlayer.Get(); }
	UAudioComponent* GetRecordedPuffPlayer() const { return RecordedPuffPlayer.Get(); }
	const UAudioComponent* GetPhysicalVoicePlayer() const { return PhysicalVoice.Get(); }
	UAudioComponent* GetCatchAnticipationPlayer() const { return CatchAnticipationPlayer.Get(); }
	const UAudioComponent* GetAmbiencePlayer() const { return Ambience.Player.Get(); }
	const UAudioComponent* GetMusicPlayer() const { return Music.Player.Get(); }
	const UAudioComponent* GetOutgoingMusicPlayer() const { return OutgoingMusic.Player.Get(); }
	EScapegoatCue GetMusicCue() const { return Music.Cue; }
	float GetMusicDuck() const { return MusicDuck; }
	bool IsOpeningFanfarePending() const { return OpeningFanfareAt >= 0.0; }
	bool IsStopped() const
	{
		return bStopped && ActiveVoice == EScapegoatCue::None && PendingVoice == EScapegoatCue::None
			&& Effects.IsEmpty() && !IsOpeningFanfarePending()
			&& FestivalAccent.Cue == EScapegoatCue::None && FestivalCrowd.Cue == EScapegoatCue::None
			&& Ambience.Cue == EScapegoatCue::None && Music.Cue == EScapegoatCue::None
			&& OutgoingMusic.Cue == EScapegoatCue::None;
	}
#endif

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FFestivalPlayback
	{
		TWeakObjectPtr<UAudioComponent> Player;
		EScapegoatCue Cue = EScapegoatCue::None;
		double EndsAt = 0.0;
		float UnduckedVolume = 0.f;
	};

	UAudioComponent* PlaySound(USoundBase& Wave, float Volume, float Pitch, const FVector* Location = nullptr,
		float FadeIn = 0.f, USceneComponent* AttachTo = nullptr);
	UAudioComponent* PlayGoatVoice(USoundBase& Wave, float Volume, float Pitch);
	bool HasDialoguePriority(double Now) const;
	void PlayMusic(EScapegoatCue Cue, float Volume, float FadeSeconds);
	void UpdateMusicMix(float DeltaTime);
	bool PlayFestivalEffect(EScapegoatCue Cue, float Gain, USoundBase* Override);
	void UpdateFestivalMix();
	void StartVoice(EScapegoatCue Cue, double Now);
	void RequestHitQuip(EScapegoatCue Preferred, double Now);

	UPROPERTY(EditDefaultsOnly, Category="Audio")
	TMap<EScapegoatCue, TObjectPtr<USoundBase>> Cues;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> RoyalPuffVariants;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> GuardSurpriseVariants;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> CatchAnticipationVariants;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0"))
	float EffectsVolume = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0"))
	float VoiceVolume = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float VoiceGap = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float InterruptionVoiceCooldown = 6.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|King Reactions", meta=(ClampMin="2", ClampMax="8"))
	int32 KingHitsForQuip = 3;

	UPROPERTY(EditDefaultsOnly, Category="Audio|King Reactions", meta=(ClampMin="0.7", Units="s"))
	float KingHitChainWindow = 2.7f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float CrowdCooldown = 6.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio", meta=(ClampMin="0", Units="s"))
	float BleatCooldown = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0", ClampMax="1"))
	float FestivalEffectsVolume = 0.9f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0", ClampMax="1"))
	float FestivalDialogueGain = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0", Units="s"))
	float FestivalCheerCooldown = 4.5f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0", Units="s"))
	float FestivalGaspCooldown = 3.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0", Units="s"))
	float FestivalHeavyImpactCooldown = 1.8f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="0"))
	float FestivalMajorDamage = 14.f;

	UPROPERTY(EditDefaultsOnly, Category="Audio|Festival", meta=(ClampMin="1"))
	int32 AngryBleatEvery = 3;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoicePlayer;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> PhysicalAttenuation;

	TArray<TWeakObjectPtr<UAudioComponent>> Effects;
	TMap<EScapegoatCue, double> NextPhysicalEffectAt;
	TWeakObjectPtr<UAudioComponent> GoatVoicePlayer;
	TWeakObjectPtr<UAudioComponent> CatchAnticipationPlayer;
	TWeakObjectPtr<UAudioComponent> ProceduralPuffPlayer;
	double ProceduralPuffEndsAt = 0.0;
	int32 NextRoyalPuffVariant = 0;
	int32 NextGuardSurpriseVariant = 0;
	int32 NextCatchAnticipationVariant = 0;
	TWeakObjectPtr<UAudioComponent> PhysicalVoice;
	double NextPhysicalVoiceAt = 0.0;
	EScapegoatCue ActiveVoice = EScapegoatCue::None;
	EScapegoatCue PendingVoice = EScapegoatCue::None;
	double VoiceEndsAt = 0.0;
	double NextVoiceAt = 0.0;
	double PendingExpiresAt = 0.0;
	double PendingEarliestAt = 0.0;
	double NextBondVoiceAt = 0.0;
	double NextInterruptionVoiceAt = 0.0;
	double NextCrowdAt = 0.0;
	double NextBleatAt = 0.0;
	double LastKingHitAt = -1.0;
	double OpeningFanfareAt = -1.0;
	double NextFestivalCheerAt = 0.0;
	double NextFestivalGaspAt = 0.0;
	double NextKingFallAt = 0.0;
	FFestivalPlayback FestivalAccent;
	FFestivalPlayback FestivalCrowd;
	FFestivalPlayback Ambience;
	FFestivalPlayback Music;
	FFestivalPlayback OutgoingMusic;
	float MusicDuck = 1.f;
	float FestivalCrowdGain = 0.5f;
	int32 Interruptions = 0;
	int32 KingHits = 0;
	int32 ContextualBleats = 0;
	EScapegoatCue LastHitQuip = EScapegoatCue::None;
	bool bStopped = false;
	bool bFestivalAudio = false;
	bool bFestivalDucked = false;

#if WITH_DEV_AUTOMATION_TESTS
	TWeakObjectPtr<UAudioComponent> RecordedPuffPlayer;
	TMap<EScapegoatCue, int32> EffectCounts;
	TMap<EScapegoatCue, int32> VoiceCounts;
#endif
};
