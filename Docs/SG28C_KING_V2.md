# SG-28C King V2 dialogue

This review commit is based on `406603c`, which includes SG-29A courtyard readiness and SG-28D festival VFX. Eight Candidate 2 takes replace their existing SoundWaves under `/Game/Scapegoat/Audio/`. Intro and Guards retain their baseline takes because the Candidate 2 takes exceed the gameplay windows. The unused `VO_King_Challenge` retains its original package. The prior recordings are available as Git LFS assets at `406603c`.

## Timing review

| SoundWave | Baseline (s) | V2 master (s) | Generation target (s) | Review result |
|---|---:|---:|---:|---|
| `VO_King_Intro` | 2.786 | 4.080 | 3.00 | Baseline retained. V2 exceeds the 3.10 s story impact by 0.980 s. |
| `VO_King_Guards` | 1.672 | 2.640 | 2.10 | Baseline retained. V2 exceeds the 2.15 s telegraph by 0.490 s. |
| `VO_King_Damage` | 2.276 | 3.200 | 2.50 | Imported. The 2.50 s pending timer governs how long the cue can wait to start. The 0.36 s festival delay, 3.20 s take and 0.16 s gap total 3.72 s with an available voice channel, within the 4.50 s request cooldown. |
| `VO_King_Headbutted` | 1.579 | 2.240 | 2.20 | Imported. The master exceeds its generation target by 0.040 s and fits within the shared 6.00 s quip cooldown. |
| `VO_King_Insult` | 1.765 | 2.240 | 2.30 | Imported at 2.240 s. |
| `VO_King_Recover` | 1.207 | 1.680 | 1.60 | Imported. The master exceeds its generation target by 0.080 s. The line is requested when recovery ends and the next warning is scheduled separately. |
| `VO_King_Catapult` | 1.486 | 2.320 | 2.40 | Imported at 2.320 s. |
| `VO_King_Launch` | 1.161 | 2.240 | 2.50 | Imported with 0.560 s of margin in the normal 2.80 s flight. |
| `VO_King_Final` | 0.836 | 2.320 | 1.80 | Imported. The master exceeds its generation target by 0.520 s and fits the 10.00 s playable ending phase. |
| `VO_King_Victory` | 2.508 | 2.880 | 2.80 | Imported at 2.800 s with 0.050 s of margin in the 2.85 s story result shot. |

Intro and Guards still have audible material past their limits. The Victory import removes only the first 3,840 samples (80 ms) from the 48 kHz mono master. The removed samples peaked at −56.5 dBFS. The remaining 134,400 PCM samples match the supplied master sample for sample.

## Provenance and mix

Candidate 2 was verified against `voice_candidates.json` and `King_V2_VoiceId.txt`. The supplied generation record lists ElevenLabs `eleven_v3`, the voice ID, exact inputs and SHA-256 hashes for all ten masters. Each hash matched its 48 kHz, 16-bit mono master. Seven imports use the supplied WAVs byte for byte. [Generation log](SG28C_KING_V2_GENERATION.csv)

- The supplied `KingV2/KingV2_Generation.csv` has SHA-256 `0835193569d489bcf1e7bcfc3edfe82a6a7acf0eabfd855cd2a79817c6b94e59`. Git normalizes the CSV line endings to LF. The committed blob has SHA-256 `7d7bb24a90cbb324653c1a81b7a8b35f7a09d2d5467c44b545701d52d55b9942`.
- SHA-256 of the reference `KingV2/King_Lines.csv` is `a659af7fc07ab486442d56ff2166224de83e100778919786958f2f4524d88ddc`.
- SHA-256 of the 2.800 s Victory import WAV is `8b971d9e6c00a1a87fd9368d4cbd51ff9674e7a77a8a099cf0f5f776ef24a509`.
- The retained `VO_King_Challenge.uasset` has SHA-256 `2d1551f707e90a0f5dc0773c05702f36517a4761bd532ace55cb17ea27ab4599`.

Imported dialogue measures −21.0 to −20.7 LUFS integrated, with true peaks from −9.3 to −5.9 dBTP. Reference music masters measure −19.9 to −19.7 LUFS before in-game gain and ducking. The existing mix uses unity voice gain and applies a 0.72 music multiplier under important dialogue. Festival ambience ducks under speech and physical reaction vocals yield to scripted dialogue. The reimport retained the SoundWave playback settings and the project uses the existing cue priorities, cooldowns and ducking. [Audio implementation](../Source/KingdomJam/Scapegoat/ScapegoatAudio.cpp)

## Editor validation

The Unreal 5.7.4 reimport verified each existing object path, the imported duration and mono non-looping playback. Audio-enabled `Scapegoat.FullGame` passed with `-ScapegoatFestivalAudioSmoke -SG25BAudio -SG25CMusic`, and `Scapegoat.PlayableRound` passed. The two logs show successful submission to the hardware audio device for all ten active King cues. The full-game fixture exercised ducking, the two catapult outcomes and restart and menu cleanup. Local logs are under `Saved/SG28C/`.
