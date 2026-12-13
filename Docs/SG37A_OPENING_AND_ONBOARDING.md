# SG-37A opening and onboarding review

Baseline `7cb82f9`. The candidate runs on the real courtyard with SG30B, Comedy, and SG33. The implementation changes presentation code only. Air Slam and Royal Fart retain their independent URL options.

## Opening

| Time | Caption | Existing cue |
|---|---|---|
| 0.00–3.10 s | “Behold! I am immortal!” | Verbatim approved VO_King_Intro short take, 3.06 s |
| 3.10–7.10 s | The king’s wounds pass to you, the goat. | Starts on the existing bond impact |
| 7.10–11.00 s | Sabotage the festival and survive. | Holds through the final shot and handoff |

The opening uses ivory captions on an opaque burgundy band, gold speaker and story labels, and a separate row for Escape and R. It follows the existing audio, bond, and camera sequence. Escape skips into the opening ceremony. R starts a fresh festival and follows the existing skip-on-restart route.

## In play

- Act I introduces movement and sprinting, then jumping and headbutting, then the toast and nearby relay opportunities. Act II introduces Q and LMB before the first warning, followed by cover guidance.
- With Air Slam enabled, the first descent in a safe moment before the finale shows its LMB hint for 3.5 seconds, long enough to finish reading after landing. With Royal Fart enabled, a lower-left F card displays “Ready” or whole seconds remaining.
- The hint and F card yield to threat warnings, the bond transfer, and finale guard pressure. The health and festival timer retain their existing placement and styling.

## Editor review

Audio-enabled Unreal Editor standalone game, D3D11, at 1280 × 720 and 1920 × 1080. The checks used the actual courtyard, normal key events, and unmodified game timing. The opening handed off at 11.000 s with full health and the full festival timer. The intro SoundWave was playing with the first caption, and the bond effect was active with the second. W and Left Shift moved the goat during the prompt. Space produced a jump, and F started a live cooldown when its option was enabled. Escape during the opening and R during the opening and gameplay reached fresh Act I. Both experimental settings survived restart.

Each experiment was also checked in isolation, along with a run with both disabled. The evidence below shows the rendered UI. Readability was reviewed from desktop screenshots at the two requested resolutions.

## Screenshots

| Scene | 720p | 1080p |
|---|---|---|
| King intro | [Immortality](SG37A_Evidence/720_01_Immortal_King.png) | [Immortality](SG37A_Evidence/1080_01_Immortal_King.png) |
| Bond impact | [Transfer](SG37A_Evidence/720_02_Bond_Transfer.png) | [Transfer](SG37A_Evidence/1080_02_Bond_Transfer.png) |
| Festival objective | [Objective](SG37A_Evidence/720_03_Festival_Objective.png) | [Objective](SG37A_Evidence/1080_03_Festival_Objective.png) |
| Opening controls | [Move and sprint](SG37A_Evidence/720_04_Move_Sprint.png) · [Jump and headbutt](SG37A_Evidence/720_05_Jump_Headbutt.png) | [Move and sprint](SG37A_Evidence/1080_04_Move_Sprint.png) |
| Optional controls | [Air Slam](SG37A_Evidence/720_06_Descending.png) · [F cooldown](SG37A_Evidence/720_07_Cooldown_Option.png) | [F cooldown](SG37A_Evidence/1080_07_Cooldown_Option.png) |
| Duel | [Q and LMB](SG37A_Evidence/720_09_Duel_Controls.png) · [Danger warning](SG37A_Evidence/720_10_Duel_Warning.png) | [Danger warning](SG37A_Evidence/1080_10_Duel_Warning.png) |

## Standalone review launch

Run from the SG-37A checkout after building its Editor target. This route includes the opening and both optional mechanics. Omit either experiment token to review it independently.

```powershell
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$project = (Resolve-Path .\KingdomJam.uproject).Path
$courtyard = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart'
& $editor $project $courtyard -game -AudioMixer -Windowed -ForceRes -ResX=1280 -ResY=720
```
