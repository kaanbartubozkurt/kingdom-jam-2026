# SG-46 signature audio

Production baseline `81148667d9d91286c25ddd3a7fd643d7fe4164b1`. The [source manifest](SG46_AUDIO_SOURCES.json) records the approved candidate, exact mastered WAV paths, SHA-256 values for the masters and import files, provider, model, original prompts, and trim measurements. The original masters remain in `Desktop/SCAPEGOAT_Audio`.

| Event | SoundWave object path | Duration at native pitch |
| --- | --- | ---: |
| Manual Q, contextual bleats and yelps, bond damage, opening bond reaction | `/Game/Scapegoat/Audio/Signature/SFX_GoatSignature.SFX_GoatSignature` | 1.200 s |
| Royal Fart, alternate 1 | `/Game/Scapegoat/Audio/Signature/SFX_RoyalFart_01.SFX_RoyalFart_01` | 1.080 s |
| Royal Fart, alternate 2 | `/Game/Scapegoat/Audio/Signature/SFX_RoyalFart_02.SFX_RoyalFart_02` | 1.080 s |
| Confirmed guard surprise, original | `/Game/Scapegoat/Audio/Polish/SFX_Guard_Surprise.SFX_Guard_Surprise` | 1.000 s |
| Confirmed guard surprise, alternate 1 | `/Game/Scapegoat/Audio/Signature/SFX_Guard_Impact_01.SFX_Guard_Impact_01` | 0.800 s |
| Confirmed guard surprise, alternate 2 | `/Game/Scapegoat/Audio/Signature/SFX_Guard_Impact_02.SFX_Guard_Impact_02` | 0.800 s |
| Committed Goatcatcher windup, alternate 1 | `/Game/Scapegoat/Audio/Signature/SFX_Catcher_Windup_01.SFX_Catcher_Windup_01` | 0.550 s |
| Committed Goatcatcher windup, alternate 2 | `/Game/Scapegoat/Audio/Signature/SFX_Catcher_Windup_02.SFX_Catcher_Windup_02` | 0.620 s |

## Playback and source handling

- `Approved.json` selects `SFX_GoatSignature_01`. The approved WAV, candidate WAV and selected row in `GoatSignature/Generation.csv` agree on SHA-256. The three prior in-project goat SoundWaves are available in the baseline history. The unapproved candidates and the old FinalSFX bleat set remain in the source library.
- Manual Q plays at pitch 1.02, contextual neutral at 0.99, angry at 0.97, and bond damage at 0.96–1.04 with the existing health-based modulation. Contextual interruption and finale reactions share the same 1.5 s playback gate. Manual animation and tactical distraction still dispatch from the same accepted input. One goat voice plays at a time.
- The accepted F event sends its existing rear location to audio and Niagara. Successive recordings alternate at pitch 1.00 and play to natural completion. The generated clip and its 0.44 s stop schedule are used only if the recording bank is empty. The ability cooldown is 10 s.
- The confirmed guard surprise bank cycles through the original and the two additions. The existing per-effect and shared vocal gates run before changing takes, with at least 1.45 s of shared vocal spacing and priority for active or imminent King dialogue. Armour hit, armour fall and spear clatter use their existing paths.
- The catch tell starts on the committed windup and follows the catcher. The 0.70 s release and 0.82 s comparison windows both accommodate either recording. Cancellation or resolution fades the tell over 40 ms. Retirement, travel and restart also stop its playback. The tell is ducked under ordinary King dialogue. Royal warnings suppress it, and dialogue that starts mid-tell fades the tell out. A silence scan at −60 dBFS found leading spans of 99.04 ms and 25.40 ms. The cuts remove 4,320 and 960 samples (90 and 20 ms) respectively. The manifest gives the peak of each removed PCM prefix. All remaining PCM samples are unchanged.
- The opening uses the approved recording on the existing damage animation and bond impact at 3.10 s. The King V2 intro is 3.060 s. The original king impact and bond effects remain at gain 0.70 and 0.80, and the goat layer plays at 0.52, pitch 0.98. The 5.20 s animation still has no vocal cue. The scene keeps its 11.00 s duration and its existing music, ducking, captions, cameras and skip behavior.
- All seven additions are non-looping `ForceInline` SoundWaves held by the native audio component's constructor-loaded cue map and banks. Gameplay events select resident references and use the existing effects tracking, attenuation and mixer gains. There are no external audio dependencies.

## Asset and frame verification

The audio-enabled Editor reopened all seven SoundWaves. The WAV exporter returned the exact PCM for the approved goat, guard take 01 and both catcher takes. The other three exports differ from their import inputs by one PCM count at 29 samples total. Channel count, sample rate, frame counts, one-shot setup and `ForceInline` were verified on all seven.

The dry peak estimate at the existing bond cue gains was −8.04 dBFS for the king impact, −8.36 dBFS for the transfer, and −16.08 dBFS for the goat. Summing the aligned dry WAVs at native pitch peaked at −6.72 dBFS. This measures the effect stack before the runtime mixer.

Two audio-enabled 720p DX12 replays each sent 99 left clicks, logged 12 guard contact samples, and recovered from six physical knockdowns. The verbose replay confirmed the original surprise and both additions on real guard hits, with separate armour and spear events. The table uses linear percentiles on 1,797 wall-clock intervals per run, including 648 ragdoll intervals in each.

| Replay | All-frame p95 | Ragdoll p95 | Maximum |
| --- | ---: | ---: | ---: |
| SG-45 baseline | 12.030 ms | 12.088 ms | 43.713 ms |
| SG-46 with verbose audio logs | 11.604 ms | 11.888 ms | 45.761 ms |
| SG-46 with baseline logging | 13.203 ms | 13.199 ms | 59.438 ms |

The 59.438 ms interval was a light-attack trial. Unreal Insights shows 53.719 ms of game-thread task wait and 47.388 ms waiting inside render visibility work over the same interval. The longest captured audio mixer scope in that interval was 0.060 ms. The two replays did not reproduce the reported one-second hitch.

## Editor results

- The final UE 5.7.4 Win64 Development Editor build completed in 239.64 seconds. It created fresh project `Binaries` and `Intermediate/Build` outputs using `-ForceUnity -DisableAdaptiveUnity -StressTestUnity -NoArtifactReads -NoArtifactWrites` and compiled the project in `Module.KingdomJam.cpp`.
- `Scapegoat.SignatureAudio` passed on the final build. It observed the goat reaction with the two existing bond effects at 3.10 s, verified the King V2 intro was finished, and observed the transition at 11.00 s. It checked the shared goat identity and Q gate, both native F activations, the 10 s cooldown, guard take order and repeat rejection, both catcher assets, warning priority, music ducking and restart cleanup. The 1.080 s F recordings reached mixer completion at 1.154 and 1.135 wall seconds after submission, including device and callback latency.
- `Scapegoat.Goatcatcher` passed on the release and comparison routes. Native F and Q each cancelled a live windup, and both replays logged the catcher WAV at commitment and the fade on interruption. The comparison catch also resolved and restarted successfully. The catcher continues to use the 0.70 s release and 0.82 s comparison cadence.
- `Scapegoat.MenuIdentity` passed with audio enabled, including the opening skip, pause, restart, return to menu and replay routes. The two guard replays passed with the SG-46 physical-audio path.
