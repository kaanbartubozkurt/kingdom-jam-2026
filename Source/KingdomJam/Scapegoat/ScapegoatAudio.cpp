#include "ScapegoatAudio.h"
#include "ScapegoatGameMode.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float MusicDialogueGain = .72f;

	USoundBase* TakeNextVariant(const TArray<TObjectPtr<USoundBase>>& Variants, int32& Next)
	{
		if (Variants.IsEmpty())
		{
			return nullptr;
		}
		USoundBase* Wave = Variants[Next];
		Next = (Next + 1) % Variants.Num();
		return Wave;
	}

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

	int32 FestivalAccentPriority(EScapegoatCue Cue)
	{
		switch (Cue)
		{
		case EScapegoatCue::FestivalBell:    return 100;
		case EScapegoatCue::CatapultLaunch:
		case EScapegoatCue::HayLanding:      return 95;
		case EScapegoatCue::RoyalFanfare:    return 85;
		case EScapegoatCue::KingFall:        return 75;
		case EScapegoatCue::CatapultCrank:   return 50;
		default:                           return 0;
		}
	}
}

UScapegoatAudio::UScapegoatAudio()
{
	PrimaryComponentTick.bCanEverTick = true;

	PhysicalAttenuation = CreateDefaultSubobject<USoundAttenuation>(TEXT("PhysicalSoundAttenuation"));
	FSoundAttenuationSettings& Attenuation = PhysicalAttenuation->Attenuation;
	Attenuation.AttenuationShapeExtents = FVector(400.f, 0.f, 0.f);
	Attenuation.FalloffDistance = 1150.f;

	const auto AddCue = [&](EScapegoatCue Cue, const TCHAR* Name)
	{
		const TCHAR* Folder = Cue >= EScapegoatCue::MenuMusic ? TEXT("Music/")
			: Cue >= EScapegoatCue::ArmorImpact ? TEXT("Polish/")
			: Cue >= EScapegoatCue::FestivalBell ? TEXT("Festival/") : TEXT("");
		const FString Path = FString::Printf(TEXT("/Game/Scapegoat/Audio/%s%s.%s"), Folder, Name, Name);
		Cues.Add(Cue, ConstructorHelpers::FObjectFinder<USoundWave>(*Path).Object);
	};
	AddCue(EScapegoatCue::Headbutt, TEXT("SFX_Headbutt"));
	AddCue(EScapegoatCue::KingImpact, TEXT("SFX_King_Impact"));
	AddCue(EScapegoatCue::PropCrash, TEXT("SFX_Barrel_Crash"));
	AddCue(EScapegoatCue::BondTransfer, TEXT("SFX_Bond_Transfer"));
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
	AddCue(EScapegoatCue::FestivalBell, TEXT("SFX_Festival_Bell"));
	AddCue(EScapegoatCue::RoyalFanfare, TEXT("SFX_Royal_Fanfare"));
	AddCue(EScapegoatCue::CrowdCheer, TEXT("SFX_Crowd_Cheer"));
	AddCue(EScapegoatCue::CrowdGasp, TEXT("SFX_Crowd_Gasp"));
	AddCue(EScapegoatCue::CatapultLaunch, TEXT("SFX_Catapult_Launch"));
	AddCue(EScapegoatCue::CatapultCrank, TEXT("SFX_Catapult_Crank"));
	AddCue(EScapegoatCue::HayLanding, TEXT("SFX_Hay_Landing"));
	AddCue(EScapegoatCue::KingFall, TEXT("SFX_King_Fall"));
	AddCue(EScapegoatCue::ArmorImpact, TEXT("SFX_Armor_Impact"));
	AddCue(EScapegoatCue::ArmorFall, TEXT("SFX_Armor_Fall"));
	AddCue(EScapegoatCue::SpearClatter, TEXT("SFX_Spear_Clatter"));
	AddCue(EScapegoatCue::KingGrunt, TEXT("SFX_King_Grunt"));
	AddCue(EScapegoatCue::GuardSurprise, TEXT("SFX_Guard_Surprise"));
	AddCue(EScapegoatCue::WaterSplash, TEXT("SFX_Water_Splash"));
	AddCue(EScapegoatCue::FireExtinguish, TEXT("SFX_Fire_Extinguish"));
	AddCue(EScapegoatCue::WoodCollapse, TEXT("SFX_Wood_Collapse"));
	AddCue(EScapegoatCue::FestivalAmbience, TEXT("SFX_Festival_Ambience"));
	AddCue(EScapegoatCue::MenuMusic, TEXT("MUS_Royal_Festival"));
	AddCue(EScapegoatCue::CeremonyMusic, TEXT("MUS_Royal_Ceremony"));
	AddCue(EScapegoatCue::ChaosMusic, TEXT("MUS_Courtyard_Chaos"));

	const auto LoadSignature = [](const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Scapegoat/Audio/Signature/%s.%s"), Name, Name);
		return ConstructorHelpers::FObjectFinderOptional<USoundWave>(*Path).Get();
	};
	USoundWave* GoatSignature = LoadSignature(TEXT("SFX_GoatSignature"));
	Cues.Add(EScapegoatCue::GoatBleat, GoatSignature);
	Cues.Add(EScapegoatCue::GoatAngry, GoatSignature);
	Cues.Add(EScapegoatCue::GoatPain, GoatSignature);

	const auto AddRecording = [](TArray<TObjectPtr<USoundBase>>& Variants, USoundBase* Wave)
	{
		if (Wave)
		{
			Variants.Add(Wave);
		}
	};
	AddRecording(RoyalPuffVariants, LoadSignature(TEXT("SFX_RoyalFart_01")));
	AddRecording(RoyalPuffVariants, LoadSignature(TEXT("SFX_RoyalFart_02")));
	AddRecording(GuardSurpriseVariants, Cues.FindRef(EScapegoatCue::GuardSurprise));
	AddRecording(GuardSurpriseVariants, LoadSignature(TEXT("SFX_Guard_Impact_01")));
	AddRecording(GuardSurpriseVariants, LoadSignature(TEXT("SFX_Guard_Impact_02")));
	AddRecording(CatchAnticipationVariants, LoadSignature(TEXT("SFX_Catcher_Windup_01")));
	AddRecording(CatchAnticipationVariants, LoadSignature(TEXT("SFX_Catcher_Windup_02")));
}

void UScapegoatAudio::PlayEffect(EScapegoatCue Cue, float Gain, float Pitch)
{
	USoundBase* Wave = Cues.FindRef(Cue);
	if (bStopped || !Wave || Cue >= EScapegoatCue::MenuMusic || VoicePriority(Cue) > 0)
	{
		return;
	}

#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(Cue);
#endif
	const bool bGoatVoice = Cue == EScapegoatCue::GoatBleat || Cue == EScapegoatCue::GoatPain;
	UAudioComponent* Player = bGoatVoice ? PlayGoatVoice(*Wave, EffectsVolume * Gain, Pitch)
		: PlaySound(*Wave, EffectsVolume * Gain, Pitch);
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG05 AUDIO SFX %s submitted=%d"), *Wave->GetName(), Player != nullptr);
}

UAudioComponent* UScapegoatAudio::PlayGoatVoice(USoundBase& Wave, float Volume, float Pitch)
{
	if (UAudioComponent* Previous = GoatVoicePlayer.Get())
	{
		Previous->Stop();
	}
	UAudioComponent* Player = PlaySound(Wave, Volume, FMath::Clamp(Pitch, .96f, 1.04f));
	GoatVoicePlayer = Player;
	return Player;
}

bool UScapegoatAudio::HasDialoguePriority(double Now) const
{
	return ActiveVoice != EScapegoatCue::None
		|| (PendingVoice != EScapegoatCue::None && PendingEarliestAt <= Now + .22);
}

bool UScapegoatAudio::PlayPhysicalEffect(EScapegoatCue Cue, const FVector& Location, float Gain, float Pitch)
{
	const bool bSurprise = Cue == EScapegoatCue::GuardSurprise;
	USoundBase* Wave = Cues.FindRef(Cue);
	if (!bFestivalAudio || bStopped || (bSurprise ? GuardSurpriseVariants.IsEmpty() : !Wave)
		|| Cue < EScapegoatCue::ArmorImpact || Cue >= EScapegoatCue::FestivalAmbience
		|| UGameplayStatics::IsGamePaused(this))
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bVocal = Cue == EScapegoatCue::KingGrunt || bSurprise;
	const bool bDialogue = HasDialoguePriority(Now);
	if (Now < NextPhysicalEffectAt.FindRef(Cue) || (bVocal && (bDialogue || Now < NextPhysicalVoiceAt)))
	{
		return false;
	}

	if (bSurprise)
	{
		Wave = TakeNextVariant(GuardSurpriseVariants, NextGuardSurpriseVariant);
	}
	// Contact classes have independent gates. Leave room for an armour fall and the spear in the same beat.
	const float Duration = Wave->GetDuration() / Pitch;
	NextPhysicalEffectAt.FindOrAdd(Cue) = Now + (Cue == EScapegoatCue::ArmorImpact ? .20f : Duration * .78f);
	const float Volume = EffectsVolume * Gain * (bDialogue ? .68f : 1.f);
	UAudioComponent* Player = PlaySound(*Wave, Volume, Pitch, &Location);
	if (bVocal)
	{
		NextPhysicalVoiceAt = Now + FMath::Max(1.45f, Duration);
		PhysicalVoice = Player;
	}
#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(Cue);
#endif
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG25B PHYSICAL SFX %s submitted=%d volume=%.2f pitch=%.2f at %s"),
		*Wave->GetName(), Player != nullptr, Volume, Pitch, *Location.ToCompactString());
	return true;
}

void UScapegoatAudio::PlayAirSlamImpact(const FVector& Location)
{
	if (bStopped || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}
	const float Gain = EffectsVolume * (ActiveVoice == EScapegoatCue::None ? 1.f : .68f);
	const auto Layer = [&](EScapegoatCue Cue, float Volume, float Pitch)
	{
		USoundBase* Wave = Cues.FindRef(Cue);
		return Wave && PlaySound(*Wave, Gain * Volume, Pitch, &Location);
	};
	const bool bThump = Layer(EScapegoatCue::KingImpact, .66f, .82f);
	const bool bGrit = Layer(EScapegoatCue::HayLanding, .26f, 1.14f);
#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(EScapegoatCue::AirSlamImpact);
#endif
	UE_LOG(LogKingdomJam, Verbose, TEXT("Air Slam spatial impact thump=%d grit=%d"), bThump, bGrit);
}

void UScapegoatAudio::PlayRoyalPuff(const FVector& Location)
{
	if (bStopped || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}
#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(EScapegoatCue::RoyalPuff);
#endif
	const float Volume = .52f * EffectsVolume * (ActiveVoice == EScapegoatCue::None ? 1.f : .65f);
	if (USoundBase* Recording = TakeNextVariant(RoyalPuffVariants, NextRoyalPuffVariant))
	{
		UAudioComponent* Player = PlaySound(*Recording, Volume, 1.f, &Location);
#if WITH_DEV_AUTOMATION_TESTS
		RecordedPuffPlayer = Player;
#endif
		UE_LOG(LogKingdomJam, Verbose, TEXT("Royal Fart recording %s submitted=%d duration=%.2f at %s"),
			*Recording->GetName(), Player != nullptr, Recording->GetDuration(), *Location.ToCompactString());
		return;
	}

	constexpr int32 SampleRate = 24000;
	constexpr float Duration = .38f;
	constexpr int32 SampleCount = static_cast<int32>(Duration * SampleRate);
	TArray<int16> Samples;
	Samples.SetNumUninitialized(SampleCount);
	FRandomStream Noise(3518);
	float Phase = 0.f;
	float Breath = 0.f;
	for (int32 Index = 0; Index < SampleCount; ++Index)
	{
		const float T = static_cast<float>(Index) / SampleRate;
		const float Tail = 1.f - T / Duration;
		Phase += (62.f + 46.f * Tail + 12.f * FMath::Sin(2.f * PI * 22.f * T)) * 2.f * PI / SampleRate;
		Breath = FMath::Lerp(Breath, Noise.FRandRange(-1.f, 1.f), .095f);
		const float Envelope = FMath::SmoothStep(0.f, .027f, T) * Tail * Tail;
		const float Sample = (.51f * FMath::Sin(Phase) + .21f * FMath::Sin(Phase * 2.f) + .28f * Breath) * Envelope;
		Samples[Index] = static_cast<int16>(Sample * 28000.f);
	}
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Duration;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
	ProceduralPuffPlayer = PlaySound(*Wave, Volume, 1.f, &Location);
	ProceduralPuffEndsAt = GetWorld()->GetTimeSeconds() + Duration + .06;
	UE_LOG(LogKingdomJam, Verbose, TEXT("Royal Fart procedural fallback submitted=%d"), ProceduralPuffPlayer.IsValid());
}

void UScapegoatAudio::PlayCatchAnticipation(USceneComponent& Source)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bRoyalWarning = ActiveVoice == EScapegoatCue::Guards
		|| (PendingVoice == EScapegoatCue::Guards && PendingEarliestAt <= Now + .22);
	if (bStopped || CatchAnticipationPlayer.IsValid() || bRoyalWarning)
	{
		return;
	}
	if (USoundBase* Recording = TakeNextVariant(CatchAnticipationVariants, NextCatchAnticipationVariant))
	{
		const float Duck = HasDialoguePriority(Now) ? FestivalDialogueGain : 1.f;
		CatchAnticipationPlayer = PlaySound(*Recording, .58f * EffectsVolume * Duck, 1.f, nullptr, 0.f, &Source);
		UE_LOG(LogKingdomJam, Verbose, TEXT("Catcher windup recording %s submitted=%d duration=%.2f"),
			*Recording->GetName(), CatchAnticipationPlayer.IsValid(), Recording->GetDuration());
	}
}

void UScapegoatAudio::StopCatchAnticipation()
{
	if (UAudioComponent* Player = CatchAnticipationPlayer.Get())
	{
		Player->FadeOut(.04f, 0.f);
		UE_LOG(LogKingdomJam, Verbose, TEXT("Catcher windup audio fading out"));
	}
	CatchAnticipationPlayer.Reset();
}

UAudioComponent* UScapegoatAudio::PlaySound(USoundBase& Wave, float Volume, float Pitch, const FVector* Location,
	float FadeIn, USceneComponent* AttachTo)
{
	Effects.RemoveAllSwap([](const TWeakObjectPtr<UAudioComponent>& Effect) { return !Effect.IsValid(); });
	UAudioComponent* Player = nullptr;
	if (Volume > 0.f)
	{
		if (AttachTo)
		{
			Player = UGameplayStatics::SpawnSoundAttached(&Wave, AttachTo, NAME_None, FVector(0, 0, 46),
				EAttachLocation::KeepRelativeOffset, true, Volume, Pitch, 0.f, PhysicalAttenuation);
		}
		else
		{
			Player = Location
				? UGameplayStatics::SpawnSoundAtLocation(GetOwner(), &Wave, *Location, FRotator::ZeroRotator,
					Volume, Pitch, 0.f, PhysicalAttenuation)
				: UGameplayStatics::CreateSound2D(GetOwner(), &Wave, Volume, Pitch);
		}
		if (Player)
		{
			Player->bStopWhenOwnerDestroyed = true;
			Effects.Add(Player);
			if (!Location && !AttachTo)
			{
				// CreateSound2D defaults to UI playback, which bypasses world pause.
				Player->bIsUISound = false;
				if (FadeIn > 0.f)
				{
					Player->FadeIn(FadeIn, 1.f, 0.f, EAudioFaderCurve::Sin);
				}
				else
				{
					Player->Play();
				}
			}
		}
	}
	return Player;
}

void UScapegoatAudio::PlayMenuMusic()
{
	PlayMusic(EScapegoatCue::MenuMusic, .29f, .4f);
}

void UScapegoatAudio::PlayMusic(EScapegoatCue Cue, float Volume, float FadeSeconds)
{
	USoundBase* Wave = Cues.FindRef(Cue);
	if (bStopped || !Wave || Cue == Music.Cue)
	{
		return;
	}

	if (Music.Cue == EScapegoatCue::None && VoicePriority(ActiveVoice) >= VoicePriority(EScapegoatCue::Damage))
	{
		MusicDuck = MusicDialogueGain;
	}
	UAudioComponent* Player = PlaySound(*Wave, Volume * MusicDuck, 1.f, nullptr, FadeSeconds);
	if (!Player)
	{
		return;
	}

	OutgoingMusic = Music;
	if (UAudioComponent* Previous = OutgoingMusic.Player.Get())
	{
		Previous->FadeOut(FadeSeconds, 0.f, EAudioFaderCurve::Sin);
	}
	Music = { Player, Cue, 0.0, Volume };
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG25C MUSIC %s from %s fade=%.2fs gain=%.2f"),
		*Wave->GetName(), *GetNameSafe(Cues.FindRef(OutgoingMusic.Cue).Get()), FadeSeconds, Volume * MusicDuck);
}

void UScapegoatAudio::UpdateMusicMix(float DeltaTime)
{
	const bool bDuck = VoicePriority(ActiveVoice) >= VoicePriority(EScapegoatCue::Damage);
	const float Target = bDuck ? MusicDialogueGain : 1.f;
	const float NextDuck = FMath::FInterpTo(MusicDuck, Target, DeltaTime, bDuck ? 18.f : 5.f);
	if (MusicDuck == NextDuck)
	{
		return;
	}
	MusicDuck = NextDuck;
	for (const FFestivalPlayback* Channel : { &Music, &OutgoingMusic })
	{
		if (UAudioComponent* Player = Channel->Player.Get())
		{
			Player->SetVolumeMultiplier(Channel->UnduckedVolume * MusicDuck);
		}
	}
}

void UScapegoatAudio::FadeFestivalMusic(bool bVictory)
{
	if (Music.Cue == EScapegoatCue::None)
	{
		return;
	}

	const float FadeSeconds = bVictory ? 1.2f : .65f;
	for (const FFestivalPlayback* Channel : { &Music, &OutgoingMusic })
	{
		if (UAudioComponent* Player = Channel->Player.Get(); Player && Player->IsPlaying())
		{
			Player->FadeOut(FadeSeconds, 0.f, EAudioFaderCurve::SCurve);
		}
	}
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG25C MUSIC result=%s fade=%.2fs"), bVictory ? TEXT("victory") : TEXT("defeat"), FadeSeconds);
	Music = {};
	OutgoingMusic = {};
}

void UScapegoatAudio::EnableFestivalAudio(float CrowdGain)
{
	bFestivalAudio = true;
	FestivalCrowdGain = CrowdGain;
}

void UScapegoatAudio::PlayFestivalDay(int32 Day, USoundBase* BellOverride, float BellGain)
{
	if (bFestivalAudio && Day == 1)
	{
		PlayMusic(EScapegoatCue::CeremonyMusic, .27f, .45f);
	}
	else if (bFestivalAudio && Day == 2)
	{
		PlayMusic(EScapegoatCue::ChaosMusic, .24f, .9f);
	}

	if (Day == 1 && bFestivalAudio && !bStopped && Ambience.Cue == EScapegoatCue::None)
	{
		if (USoundBase* Wave = Cues.FindRef(EScapegoatCue::FestivalAmbience))
		{
			const float Volume = EffectsVolume * .21f;
			const float Duck = ActiveVoice != EScapegoatCue::None ? FestivalDialogueGain : 1.f;
			UAudioComponent* Player = PlaySound(*Wave, Volume * Duck, 1.f);
			Ambience = { Player, EScapegoatCue::FestivalAmbience, 0.0, Volume };
#if WITH_DEV_AUTOMATION_TESTS
			++EffectCounts.FindOrAdd(Ambience.Cue);
#endif
			UE_LOG(LogKingdomJam, Verbose, TEXT("SG25B FESTIVAL SFX %s submitted=%d volume=%.2f"),
				*Wave->GetName(), Player != nullptr, Volume * Duck);
		}
	}
	OpeningFanfareAt = -1.0;
	PlayFestivalEffect(EScapegoatCue::FestivalBell, BellGain, BellOverride);
	if (Day == 1 && !bStopped && bFestivalAudio)
	{
		OpeningFanfareAt = FMath::Max(GetWorld()->GetTimeSeconds(), FestivalAccent.EndsAt);
	}
}

bool UScapegoatAudio::PlayFestivalEffect(EScapegoatCue Cue, float Gain)
{
	return PlayFestivalEffect(Cue, Gain, nullptr);
}

bool UScapegoatAudio::PlayFestivalEffect(EScapegoatCue Cue, float Gain, USoundBase* Override)
{
	USoundBase* Wave = Override ? Override : Cues.FindRef(Cue).Get();
	if (!bFestivalAudio || bStopped || !Wave || Cue < EScapegoatCue::FestivalBell || Cue > EScapegoatCue::GoatAngry)
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bCheer = Cue == EScapegoatCue::CrowdCheer;
	const bool bGasp = Cue == EScapegoatCue::CrowdGasp;
	const bool bCrowd = bCheer || bGasp;
	const bool bAngry = Cue == EScapegoatCue::GoatAngry;
	const bool bHeavy = Cue == EScapegoatCue::KingFall;
	FFestivalPlayback& Channel = bCrowd ? FestivalCrowd : FestivalAccent;
	const bool bRepeatedCrank = Channel.Cue == Cue && Cue == EScapegoatCue::CatapultCrank;
	const bool bAccentBusy = !bCrowd && !bAngry && Now < Channel.EndsAt
		&& !bRepeatedCrank && FestivalAccentPriority(Cue) <= FestivalAccentPriority(Channel.Cue);
	if (bAccentBusy || (bCheer && Now < FMath::Max(NextFestivalCheerAt, Channel.EndsAt))
		|| (bGasp && Now < FMath::Max(NextFestivalGaspAt, Channel.Cue == Cue ? Channel.EndsAt : 0.0))
		|| (bHeavy && Now < NextKingFallAt))
	{
		return false;
	}

	const float Volume = EffectsVolume * FestivalEffectsVolume * Gain * (bCrowd ? FestivalCrowdGain : 1.f);
	const float Duck = ActiveVoice != EScapegoatCue::None ? FestivalDialogueGain : 1.f;
	bool bReplaced = false;
	if (!bAngry)
	{
		if (UAudioComponent* Previous = Channel.Player.Get(); Previous && Previous->IsPlaying())
		{
			Previous->Stop();
			bReplaced = true;
		}
	}
	UAudioComponent* Player = bAngry ? PlayGoatVoice(*Wave, Volume * Duck, .97f) : PlaySound(*Wave, Volume * Duck, 1.f);
	// Angry bleats share the existing goat bleat gate and leave festival accents on their own channel.
	if (!bAngry)
	{
		Channel = { Player, Cue, Now + Wave->GetDuration(), Volume };
	}
	if (bCheer)
	{
		NextFestivalCheerAt = Now + FestivalCheerCooldown;
	}
	if (bGasp)
	{
		NextFestivalGaspAt = Now + FestivalGaspCooldown;
	}
	if (bHeavy)
	{
		NextKingFallAt = Now + FestivalHeavyImpactCooldown;
	}
#if WITH_DEV_AUTOMATION_TESTS
	++EffectCounts.FindOrAdd(Cue);
#endif
	UE_LOG(LogKingdomJam, Verbose, TEXT("SG12C FESTIVAL SFX %s submitted=%d replaced=%d volume=%.2f"),
		*Wave->GetName(), Player != nullptr, bReplaced, Volume * Duck);
	return true;
}

void UScapegoatAudio::ReactToBondDamage(float Damage, bool bFatal)
{
	if (bFatal || Damage >= FestivalMajorDamage)
	{
		PlayFestivalEffect(EScapegoatCue::CrowdGasp);
	}
}

void UScapegoatAudio::UpdateFestivalMix()
{
	const bool bDucked = ActiveVoice != EScapegoatCue::None;
	if (bDucked != bFestivalDucked)
	{
		bFestivalDucked = bDucked;
		const float Gain = bDucked ? FestivalDialogueGain : 1.f;
		for (const FFestivalPlayback* Channel : { &FestivalAccent, &FestivalCrowd, &Ambience })
		{
			if (UAudioComponent* Player = Channel->Player.Get())
			{
				Player->SetVolumeMultiplier(Channel->UnduckedVolume * Gain);
			}
		}
	}
}

void UScapegoatAudio::PlayCrowdReaction(float Gain)
{
	if (bFestivalAudio)
	{
		PlayFestivalEffect(EScapegoatCue::CrowdCheer, Gain);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bStopped && Now >= NextCrowdAt)
	{
		PlayEffect(EScapegoatCue::Crowd, Gain);
		NextCrowdAt = Now + CrowdCooldown;
	}
}

bool UScapegoatAudio::TryBleat(float Gain, bool bContextual)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bStopped || Now < NextBleatAt)
	{
		return false;
	}
	NextBleatAt = Now + BleatCooldown;
	if (bFestivalAudio && bContextual && ContextualBleats++ % FMath::Max(1, AngryBleatEvery) == 0
		&& PlayFestivalEffect(EScapegoatCue::GoatAngry, Gain))
	{
		return true;
	}
	PlayEffect(EScapegoatCue::GoatBleat, Gain, bContextual ? .99f : 1.02f);
	return true;
}

void UScapegoatAudio::RequestBondVoice()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bFestivalAudio)
	{
		RequestVoice(EScapegoatCue::Damage);
	}
	else if (Now >= NextBondVoiceAt)
	{
		// Give the goat's yelp the beat before the king answers.
		NextBondVoiceAt = Now + 4.5;
		RequestVoice(EScapegoatCue::Damage, .36f);
	}
}

void UScapegoatAudio::RequestVoice(EScapegoatCue Cue, float Delay)
{
	const int32 Priority = VoicePriority(Cue);
	if (bStopped || Priority == 0 || !Cues.FindRef(Cue) || Cue == ActiveVoice || ActiveVoice == EScapegoatCue::Victory)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	// Interruptions and recovery wait their turn. Commands, damage, and victory can cut in over lower priorities.
	const bool bCanInterrupt = Priority >= VoicePriority(EScapegoatCue::Damage) && Priority > VoicePriority(ActiveVoice);
	const bool bIdle = ActiveVoice == EScapegoatCue::None && PendingVoice == EScapegoatCue::None && Now >= NextVoiceAt;
	if (Cue == EScapegoatCue::Victory || (Delay <= 0.f && (bCanInterrupt || bIdle)))
	{
		PendingVoice = EScapegoatCue::None;
		StartVoice(Cue, Now);
	}
	else if (Priority >= VoicePriority(PendingVoice))
	{
		PendingVoice = Cue;
		PendingExpiresAt = Now + (Cue == EScapegoatCue::Damage ? 2.5 : 1.4);
		PendingEarliestAt = Now + Delay;
	}
}

void UScapegoatAudio::StartVoice(EScapegoatCue Cue, double Now)
{
	USoundBase* Wave = Cues.FindRef(Cue);
	const EScapegoatCue PreviousVoice = ActiveVoice;
	StopCatchAnticipation();
	if (UAudioComponent* Reaction = PhysicalVoice.Get())
	{
		Reaction->FadeOut(.06f, 0.f);
		PhysicalVoice.Reset();
	}
	if (!VoicePlayer && VoiceVolume > 0.f)
	{
		VoicePlayer = UGameplayStatics::CreateSound2D(GetOwner(), Wave, VoiceVolume, 1.f, 0.f, nullptr, false, false);
		if (VoicePlayer)
		{
			VoicePlayer->bStopWhenOwnerDestroyed = true;
			VoicePlayer->bIsUISound = false;
		}
	}
	if (VoicePlayer)
	{
		VoicePlayer->Stop();
		VoicePlayer->SetSound(Wave);
		VoicePlayer->Play();
	}
	ActiveVoice = Cue;
	if (AScapegoatGameMode* Mode = Cast<AScapegoatGameMode>(GetOwner()))
	{
		Mode->PresentKingVoice(Cue);
	}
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
	if (ProceduralPuffPlayer.IsValid() && Now >= ProceduralPuffEndsAt)
	{
		ProceduralPuffPlayer->Stop();
		ProceduralPuffPlayer.Reset();
	}
	if (Now >= VoiceEndsAt)
	{
		ActiveVoice = EScapegoatCue::None;
	}
	if (PendingVoice != EScapegoatCue::None && (Now >= PendingExpiresAt || Now >= FMath::Max(NextVoiceAt, PendingEarliestAt)))
	{
		const EScapegoatCue Queued = PendingVoice;
		PendingVoice = EScapegoatCue::None;
		if (Now < PendingExpiresAt)
		{
			StartVoice(Queued, Now);
		}
	}
	if (bFestivalAudio)
	{
		if (Music.Cue != EScapegoatCue::None)
		{
			UpdateMusicMix(DeltaTime);
		}
		UpdateFestivalMix();
		if (OpeningFanfareAt >= 0.0 && Now >= OpeningFanfareAt)
		{
			if (Now > OpeningFanfareAt + 9.0)
			{
				OpeningFanfareAt = -1.0;
			}
			else if (Now >= NextVoiceAt && PendingVoice == EScapegoatCue::None && Now >= FestivalAccent.EndsAt)
			{
				OpeningFanfareAt = -1.0;
				PlayFestivalEffect(EScapegoatCue::RoyalFanfare, 0.86f);
			}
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
		TryBleat(0.65f, true);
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

bool UScapegoatAudio::TryPlayKingFrustration()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bStopped || Now < NextInterruptionVoiceAt || NextVoiceAt - Now > 1.0
		|| ActiveVoice == EScapegoatCue::Victory || PendingVoice != EScapegoatCue::None)
	{
		return false;
	}
	RequestHitQuip(EScapegoatCue::Insult, Now);
	return true;
}

void UScapegoatAudio::RequestHitQuip(EScapegoatCue Preferred, double Now)
{
	const EScapegoatCue Alternate = Preferred == EScapegoatCue::Insult ? EScapegoatCue::Headbutted : EScapegoatCue::Insult;
	LastHitQuip = Preferred == LastHitQuip ? Alternate : Preferred;
	RequestVoice(LastHitQuip, bFestivalAudio ? .22f : 0.f);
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
	OpeningFanfareAt = -1.0;
	FestivalAccent = {};
	FestivalCrowd = {};
	Ambience = {};
	Music = {};
	OutgoingMusic = {};
	PhysicalVoice.Reset();
	GoatVoicePlayer.Reset();
	CatchAnticipationPlayer.Reset();
	ProceduralPuffPlayer.Reset();
	NextPhysicalEffectAt.Reset();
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
