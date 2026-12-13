# SG-45 audio inventory

The production cue registry and the local source-audio library were inspected read-only. The six masters in the first table are mono 48 kHz, 16-bit PCM WAVs. Durations are measured from those mastered files. The source library root is `C:UsersKAAN BARTU BOZKURTDesktopSCAPEGOAT_Audio`.

| Cue | Unreal SoundWave object path | Source master relative to the library | Duration |
| --- | --- | --- | ---: |
| Goat bleat | `/Game/Scapegoat/Audio/SFX_Goat_Bleat.SFX_Goat_Bleat` | `Mastered/SFX_Goat_Bleat.wav` | 1.480 s |
| Contextual angry bleat | `/Game/Scapegoat/Audio/Festival/SFX_Goat_Angry.SFX_Goat_Angry` | `FestivalMastered/SFX_Goat_Angry.wav` | 1.480 s |
| Armour impact | `/Game/Scapegoat/Audio/Polish/SFX_Armor_Impact.SFX_Armor_Impact` | `Polish/Mastered/SFX_Armor_Impact.wav` | 0.800 s |
| Armour fall | `/Game/Scapegoat/Audio/Polish/SFX_Armor_Fall.SFX_Armor_Fall` | `Polish/Mastered/SFX_Armor_Fall.wav` | 1.600 s |
| Guard surprise | `/Game/Scapegoat/Audio/Polish/SFX_Guard_Surprise.SFX_Guard_Surprise` | `Polish/Mastered/SFX_Guard_Surprise.wav` | 1.000 s |
| Spear clatter | `/Game/Scapegoat/Audio/Polish/SFX_Spear_Clatter.SFX_Spear_Clatter` | `Polish/Mastered/SFX_Spear_Clatter.wav` | 1.200 s |

The standard bleat has a raw MP3 in `Raw`. The angry variant has a raw take in `FestivalRaw`. Their original entries are in `generation_log.csv` and `festival_generation_log.csv` respectively. The four guard takes have raw MP3s in `Polish/Raw` and a generation record in `Polish/generation_log.csv`. [Guard cue choices and provenance](SG25B_AUDIO.md) · [Guard source hashes](SG25B_AUDIO_SHA256.txt)

## Cue triggers and timing

- **Royal Fart.** Playback exists as `UScapegoatAudio::PlayRoyalPuff`, a mono 24 kHz procedural one-shot with a 27 ms attack, a 0.38 s duration and a stop scheduled at 0.44 s. An accepted F activation starts it at the goat's rear, on the same update as the green plume and physical pulse. The ability cooldown is 10 s. A recorded replacement would need an immediate onset at that same event and would need to fit the current playback window if it reuses the current stop schedule. Two 1.080 s recorded takes are present in FinalSFX. Both exceed the current 0.44 s stop window. Their trailing silence begins at 0.870 s and 0.839 s respectively at the same −45 dBFS threshold, so removing that silence alone would still leave both too long. The project has no imported Royal Fart SoundWave. [Ability trigger](../Source/KingdomJam/Scapegoat/ScapegoatPhysicalComedy.cpp) · [Playback](../Source/KingdomJam/Scapegoat/ScapegoatAudio.cpp)
- **Goat bleat.** Q starts playback and animation on the same accepted input. The standard and angry takes share a 1.5 s playback gate. A manual bleat within 2.4 s of bond damage qualifies for the contextual bank, which selects the angry take on the first eligible call and every third eligible call thereafter. Tactical distraction has a separate 8.5 s cooldown, with a 1.4 s distraction when it succeeds. Both takes exist. [Manual input](../Source/KingdomJam/Scapegoat/ScapegoatGameMode.cpp) · [Playback gate](../Source/KingdomJam/Scapegoat/ScapegoatAudio.cpp) · [Tactical distraction](../Source/KingdomJam/Scapegoat/ScapegoatCourtyard.cpp)
- **Guard reactions.** Armour impact fires on confirmed contact and has a 0.20 s repeat gate. Light and heavy contacts use pitch 1.09 and 0.94 respectively. Guard surprise fires on eligible interruptions or knockdowns, shares at least 1.45 s of vocal spacing with the king grunt, and yields to active or imminent dialogue. Armour fall follows the floor-contact presentation and dust. Comedy schedules its earliest check 0.15 s after knockdown. Spear clatter fires once on the detached spear's first qualifying upward-facing static contact with a solver impulse. These four effects have separate repeat gates so a hit, fall and spear clatter can share one beat. There is no separate guard get-up vocal in the current bank. [Contact and floor events](../Source/KingdomJam/Scapegoat/ScapegoatGameMode.cpp) · [Focused guard reaction](../Source/KingdomJam/Scapegoat/ScapegoatDynamicImpact.cpp) · [Fall and spear timing](../Source/KingdomJam/Scapegoat/ScapegoatGuard.cpp)
- **Goatcatcher anticipation.** The current tell uses animation and the HUD. There is no dedicated audio call at the windup event and no imported SoundWave. Two 0.640 s windup masters are present in FinalSFX. Their file lengths leave 60 ms before the release catch resolves. A silence scan at −45 dBFS with a 20 ms minimum interval found 108 ms of leading silence in take 01 and 46 ms in take 02. An audible tell aligned to the windup needs that onset brought forward. The audible tell would need to start with the committed facing and windup, leave the player the full **0.70 s** reaction window on the release route, and end or fade immediately if the attempt is interrupted, resolved, or retired. The comparison cadence allows 0.82 s. The tell applies to every eligible windup, including attempted catches that later miss, and is separate from the 1.00 s stun on a successful catch. [Windup and interruption events](../Source/KingdomJam/Scapegoat/ScapegoatGoatcatcher.cpp)


## Supplied FinalSFX recordings awaiting import

These WAVs already exist under the same source library. All nine are mono 48 kHz, 16-bit PCM, and match the SHA-256 values in `FinalSFX/Generation.csv`. The adjacent `FinalSFX/Raw` folder holds the corresponding MP3 take for each name. The generation record lists ElevenLabs `eleven_text_to_sound_v3`. These files have no Unreal object paths because they are outside the project Content tree.

| Intended cue | Exact source master relative to the library | Duration |
| --- | --- | ---: |
| Royal Fart | `FinalSFX/Mastered/SFX_RoyalFart_01.wav` | 1.080 s |
| Royal Fart | `FinalSFX/Mastered/SFX_RoyalFart_02.wav` | 1.080 s |
| Goat bleat | `FinalSFX/Mastered/SFX_GoatBleat_01.wav` | 0.880 s |
| Goat bleat | `FinalSFX/Mastered/SFX_GoatBleat_02.wav` | 0.880 s |
| Goat bleat | `FinalSFX/Mastered/SFX_GoatBleat_03.wav` | 0.880 s |
| Guard impact vocal | `FinalSFX/Mastered/SFX_Guard_Impact_01.wav` | 0.800 s |
| Guard impact vocal | `FinalSFX/Mastered/SFX_Guard_Impact_02.wav` | 0.800 s |
| Goatcatcher anticipation | `FinalSFX/Mastered/SFX_Catcher_Windup_01.wav` | 0.640 s |
| Goatcatcher anticipation | `FinalSFX/Mastered/SFX_Catcher_Windup_02.wav` | 0.640 s |

The supplied bleats fit the existing 1.5 s replay gate. The supplied guard takes are vocal alternatives for the surprise slot. The existing armour hit, fall and spear effects cover separate events. The production gaps are the recorded Royal Fart import and the catcher anticipation import and runtime hookup.