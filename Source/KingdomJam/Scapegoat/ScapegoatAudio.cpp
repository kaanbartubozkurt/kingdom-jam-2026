#include "ScapegoatAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	int32 VoicePriority(EScapegoatCue Cue)
	{
		switch (Cue)
		{
		case EScapegoatCue::Victory:   return 100;
		case EScapegoatCue::Launch:    return 85;
		case EScapegoatCue::FinalBeat: return 75;
		case EScapegoatCue::Catapult:  return 70;
		case EScapegoatCue::Guards:    return 60;
		case EScapegoatCue::Intro:     return 50;
		case EScapegoatCue::Damage:    return 40;
		case EScapegoatCue::Headbutted:
		case EScapegoatCue::Insult:    return 20;
		case EScapegoatCue::Recover:   return 10;
		default:                      return 0;
		}
	}
}

UScapegoatAudio::UScapegoatAudio()
{
	PrimaryComponentTick.bCanEverTick = true;

	const auto AddCue = [&](EScapegoatCue Cue, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Scapegoat/Audio/%s.%s"), Name, Name);
		Cues.Add(Cue, ConstructorHelpers::FObjectFinder<USoundWave>(*Path).Object);
	};
	AddCue(EScapegoatCue::Headbutt, TEXT("SFX_Headbutt"));
	AddCue(EScapegoatCue::KingImpact, TEXT("SFX_King_Impact"));
	AddCue(EScapegoatCue::PropCrash, TEXT("SFX_Barrel_Crash"));
	AddCue(EScapegoatCue::BondTransfer, TEXT("SFX_Bond_Transfer"));
	AddCue(EScapegoatCue::GoatPain, TEXT("SFX_Goat_Pain"));
	AddCue(EScapegoatCue::GoatBleat, TEXT("SFX_Goat_Bleat"));
	AddCue(EScapegoatCue::Crowd, TEXT("SFX_Crowd_Laugh"));
	AddCue(EScapegoatCue::Intro, TEXT("VO_King_Intro"));
	AddCue(EScapegoatCue::Guards, TEXT("VO_King_Guards"));
	AddCue(EScapegoatCue::Damage, TEXT("VO_King_Damage"));
	AddCue(EScapegoatCue::Headbutted, TEXT("VO_King_Headbutted"));
	AddCue(EScapegoatCue::Insult, TEXT("VO_King_Insult"));
	AddCue(EScapegoatCue::Recover, TEXT("VO_King_Recover"));
	AddCue(EScapegoatCue::Victory, TEXT("VO_King_Victory"));
	AddCue(EScapegoatCue::Catapult, TEXT("VO_King_Catapult"));
	AddCue(EScapegoatCue::Launch, TEXT("VO_King_Launch"));
	AddCue(EScapegoatCue::FinalBeat, TEXT("VO_King_Final"));
}

void UScapegoatAudio::PlayEffect(EScapegoatCue Cue, float Gain, float Pitch)
{
	USoundBase* Wave = Cues.FindRef(Cue);
	if (bStopped || !Wave || VoicePriority(Cue) > 0)
	{
		return;
	}

#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(Cue);
#endif
	PlayEffect(Wave, Gain, Pitch);
}

void UScapegoatAudio::PlayEffect(USoundBase* Wave, float Gain, float Pitch)
{
	if (bStopped || !Wave)
	{
		return;
	}

	Effects.RemoveAllSwap([](const TWeakObjectPtr<UAudioComponent>& Effect) { return !Effect.IsValid(); });
	UAudioComponent* Player = nullptr;
	if (EffectsVolume * Gain > 0.f)
	{
		Player = UGameplayStatics::SpawnSound2D(GetOwner(), Wave, EffectsVolume * Gain, Pitch);
		if (Player)
		{
			Player->bStopWhenOwnerDestroyed = true;
			Effects.Add(Player);
		}
	}
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG05 AUDIO SFX %s submitted=%d"), *Wave->GetName(), Player != nullptr);
}

void UScapegoatAudio::PlayCrowdReaction(float Gain)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bStopped && Now >= NextCrowdAt)
	{
		PlayEffect(EScapegoatCue::Crowd, Gain);
		NextCrowdAt = Now + CrowdCooldown;
	}
}

bool UScapegoatAudio::TryBleat(float Gain)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bStopped || Now < NextBleatAt)
	{
		return false;
	}
	NextBleatAt = Now + BleatCooldown;
	PlayEffect(EScapegoatCue::GoatBleat, Gain);
	return true;
}

void UScapegoatAudio::RequestVoice(EScapegoatCue Cue)
{
	const int32 Priority = VoicePriority(Cue);
	if (bStopped || Priority == 0 || !Cues.FindRef(Cue) || Cue == ActiveVoice || ActiveVoice == EScapegoatCue::Victory)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	// Interruptions and recovery wait their turn. Commands, damage, and victory can cut in over lower priorities.
	if (Cue == EScapegoatCue::Victory || (Priority >= VoicePriority(EScapegoatCue::Damage)
		&& Priority > VoicePriority(ActiveVoice))
		|| (ActiveVoice == EScapegoatCue::None && PendingVoice == EScapegoatCue::None && Now >= NextVoiceAt))
	{
		PendingVoice = EScapegoatCue::None;
		StartVoice(Cue, Now);
	}
	else if (Priority >= VoicePriority(PendingVoice))
	{
		PendingVoice = Cue;
		PendingExpiresAt = Now + (Cue == EScapegoatCue::Damage ? 2.5 : 1.4);
	}
}

void UScapegoatAudio::StartVoice(EScapegoatCue Cue, double Now)
{
	USoundBase* Wave = Cues.FindRef(Cue);
	const EScapegoatCue PreviousVoice = ActiveVoice;
	if (!VoicePlayer && VoiceVolume > 0.f)
	{
		VoicePlayer = UGameplayStatics::CreateSound2D(GetOwner(), Wave, VoiceVolume, 1.f, 0.f, nullptr, false, false);
		if (VoicePlayer)
		{
			VoicePlayer->bStopWhenOwnerDestroyed = true;
		}
	}
	if (VoicePlayer)
	{
		VoicePlayer->Stop();
		VoicePlayer->SetSound(Wave);
		VoicePlayer->Play();
	}
	ActiveVoice = Cue;
#if WITH_DEV_AUTOMATION_TESTS
	++VoiceCounts.FindOrAdd(Cue);
#endif
	VoiceEndsAt = Now + Wave->GetDuration();
	NextVoiceAt = VoiceEndsAt + VoiceGap;
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG05 AUDIO VO %s submitted=%d replaced=%s"), *Wave->GetName(),
		VoicePlayer != nullptr, *GetNameSafe(Cues.FindRef(PreviousVoice).Get()));
}

void UScapegoatAudio::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (bStopped)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= VoiceEndsAt)
	{
		ActiveVoice = EScapegoatCue::None;
	}
	if (PendingVoice != EScapegoatCue::None && (Now >= PendingExpiresAt || Now >= NextVoiceAt))
	{
		const EScapegoatCue Queued = PendingVoice;
		PendingVoice = EScapegoatCue::None;
		if (Now < PendingExpiresAt)
		{
			StartVoice(Queued, Now);
		}
	}
}

void UScapegoatAudio::PlayInterruption(bool bGuard)
{
	if (bStopped)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bComedyBeat = Interruptions++ % 3 == 0;
	if (bComedyBeat)
	{
		TryBleat(0.65f);
	}
	if (bGuard || bComedyBeat)
	{
		PlayCrowdReaction(0.55f);
	}
	if (Now >= NextInterruptionVoiceAt)
	{
		RequestHitQuip(EScapegoatCue::Headbutted, Now);
	}
}

void UScapegoatAudio::NoteKingHeadbutt(bool bBraced)
{
	if (bStopped)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	KingHits = Now - LastKingHitAt > KingHitChainWindow ? 1 : FMath::Min(KingHits + 1, KingHitsForQuip);
	LastKingHitAt = Now;
	if (KingHits >= KingHitsForQuip && Now >= NextInterruptionVoiceAt && Now >= NextVoiceAt
		&& ActiveVoice == EScapegoatCue::None && PendingVoice == EScapegoatCue::None)
	{
		RequestHitQuip(bBraced ? EScapegoatCue::Insult : EScapegoatCue::Headbutted, Now);
	}
}

void UScapegoatAudio::RequestHitQuip(EScapegoatCue Preferred, double Now)
{
	const EScapegoatCue Alternate = Preferred == EScapegoatCue::Insult ? EScapegoatCue::Headbutted : EScapegoatCue::Insult;
	LastHitQuip = Preferred == LastHitQuip ? Alternate : Preferred;
	RequestVoice(LastHitQuip);
	NextInterruptionVoiceAt = Now + InterruptionVoiceCooldown;
	KingHits = 0;
}

void UScapegoatAudio::StopRound()
{
	if (bStopped)
	{
		return;
	}
	bStopped = true;
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG05 AUDIO STOP voice=%s pending=%s effects=%d"),
		*GetNameSafe(Cues.FindRef(ActiveVoice).Get()), *GetNameSafe(Cues.FindRef(PendingVoice).Get()), Effects.Num());
	PendingVoice = EScapegoatCue::None;
	ActiveVoice = EScapegoatCue::None;
	if (VoicePlayer)
	{
		VoicePlayer->Stop();
		VoicePlayer->SetSound(nullptr);
	}
	for (const TWeakObjectPtr<UAudioComponent>& Effect : Effects)
	{
		if (UAudioComponent* Player = Effect.Get())
		{
			Player->Stop();
		}
	}
	Effects.Reset();
}

void UScapegoatAudio::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopRound();
	Super::EndPlay(EndPlayReason);
}

#if WITH_DEV_AUTOMATION_TESTS
int32 UScapegoatAudio::GetLoadedCueCount() const
{
	int32 Loaded = 0;
	for (const auto& Entry : Cues)
	{
		Loaded += IsValid(Entry.Value) && Entry.Value->GetDuration() > 0.f ? 1 : 0;
	}
	return Loaded;
}
#endif
