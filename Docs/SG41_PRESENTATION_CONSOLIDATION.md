# SG-41 final presentation consolidation

Production starts at `54a5859`. This merge records `17ff718` and `0027fc0` as direct parents. The courtyard package, catapult runtime and scene-capture implementation match SG-40A. The integrated HUD carries the tracking inset and SG-40B’s world and fallback impact cues.

## Standalone Unreal Editor

Build `KingdomJamEditor Win64 Development`. Run this PowerShell command to play the real courtyard from the opening.

```powershell
$editor = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$project = 'C:/Users/KAAN BARTU BOZKURT/.codex/worktrees/sg-32-production/KingdomJam/KingdomJam.uproject'
$route = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart?SG38'
& $editor $project $route -game -AudioMixer -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720
```

Air Slam, Royal Fart and the Royal Goatcatcher use their own URL tokens (`SG35AirSlam`, `SG35Fart` and `SG38`). Remove any of those individually. SG-28 Comedy, Organic Festival and SG-33 retain their existing option dependencies. The long finale follows the map’s anchor geometry.

## Combined Editor evidence

| Check | Evidence |
| --- | --- |
| Warm courtyard sand and readable characters | [Courtyard](SG41_Evidence/01_Courtyard.jpg) |
| Rear-emitted green Royal Fart plume | [Royal Fart](SG41_Evidence/02_Royal_Fart.jpg) |
| Tucked Air Slam descent and compressed impact | [Air Slam](SG41_Evidence/03_Air_Slam.jpg) |
| Lit bowl and doused coal bed | [Brazier](SG41_Evidence/04_Brazier.jpg) |
| Moving crates and compact light and chain cues | [Relay and impact](SG41_Evidence/05_Relay_and_Impact.jpg) |
| Goatcatcher windup | [Goatcatcher](SG41_Evidence/06_Goatcatcher.jpg) |
| Tracking inset alongside the playable goat view | [Finale tracking](SG41_Evidence/07_Finale_Tracking.jpg) |
| Aim, full flight, and landing hold for each lane | [Center hay](SG41_Evidence/08_Center_Hay.mp4), [Left stone](SG41_Evidence/09_Left_Stone.mp4), [Right stone](SG41_Evidence/10_Right_Stone.mp4) |

The standalone Editor sessions ran at 1280 × 720 with audio enabled. The clips contain 30 fps viewport frames and are silent. Fixtures used player movement, lever headbutts, bleat and restart. The visual review staged the camera, a water barrel and the comparison impact cues. A separate relay fixture exercised actual prop contacts.

## Finale and rig

The DevB rig keeps the original hierarchy, 242 × 195 cm chassis footprint, 59 cm hinge, 226 cm arm, 87 cm seat and 66 cm lever rest height. Lever input still changes aim one step in its named direction. The fixture checks at least 15 cm of movement against the rig’s existing 19 cm lever travel.

The merged courtyard package matches SG-40A’s SHA-256 `3d4f4fdda496439dba6016effd7eb05007768ff840dce4594c2affaaeec9245d`. The base is at (345, 1300) and all three touchdowns are at Y = −2090 cm. The fixture swept 80 segments per path against static, dynamic and physics bodies using the King’s standing capsule at the endpoints and a 145 cm tumble envelope. The tracking inset held through touchdown while the goat retained movement and the main camera.

| Lane | Horizontal travel | Launch to touchdown | Goat HP | Outcome |
| --- | ---: | --- | --- | --- |
| Center hay | 33.90 m | 159.00 → 162.65 s | 21 → 21 | Victory at 180.00 s |
| Left stone | 34.10 m | 159.00 → 162.65 s | 21 → 0 | Defeat at 162.65 s |
| Right stone | 34.10 m | 159.00 → 162.65 s | 88 → 50 | Victory at 180.00 s |

Each stone impact requested 38 HP once. The left route capped the actual bond loss at 21 HP. The inset shows the nominal stone cost and the goat’s damage receipt shows the applied loss. The right route took a 12 HP fire hit before launch, then applied the full 38 HP at touchdown. The center route drove off the lever guard with a bleat at 141.17 s. The right route used both lever directions and reached LEFT → CENTER → LEFT → CENTER → RIGHT. Restart after victory or defeat restored Act I, the environment, 100 HP and the selected options. Restart also passed during boarding at 136.43 s, aiming at 137.60 s and flight at 160.28 s. The flight restart cleared the active inset.

## Inset performance

Measured end-to-end frame intervals in two uncapped 1280 × 720 D3D11 Editor runs on the RTX 4050 Laptop GPU. Both used the same right-stone route and fixed 60 Hz simulation, without screenshot recording. The fixture sampled the middle 22–78% of flight. In the comparison run it paused the scene capture and kept the goat view, inset draw and flight logic active.

| Tracking capture | Frames | Median | 95th percentile |
| --- | ---: | ---: | ---: |
| Paused | 122 | 8.01 ms | 10.06 ms |
| Active | 122 | 9.87 ms | 13.80 ms |

The active inset added 1.86 ms at the median. Its 13.80 ms 95th percentile fit the 16.67 ms frame budget in this offscreen Editor sample.

## Gameplay checks

- The center run used the primary and reserve barrels at 55.60 and 90.58 s. The brazier relit between those douses and the armed guards stayed active.
- Opening, fire-side and Act IV crate relays passed. Their downstream crates moved 841.4, 973.8 and 543.8 cm in the respective staged routes. The rendered impact comparison shows the chain cue without covering the goat's silhouette.
- The Air-Slam-only, Royal-Fart-only, Goatcatcher-only and all-three-disabled routes passed. Air Slam registered one landing impact and moved the lead crate 63.2 cm. The rendered contact submitted both spatial sound layers. The first Royal Fart moved the lead crate at 323 cm/s and the ability accepted another cast after ten seconds.
- The Goatcatcher dealt zero damage, applied a one-second stun and allowed movement after it expired. Three seconds of immunity prevented immediate recapture. Headbutt, bleat, Royal Fart and a tabletop prop each interrupted a live windup. The Act IV fixture found the catcher and both original royal guards.
- The legacy sabotage fixture passed its toast, cover, douse and re-douse checks.

## Pre-existing failures

The legacy `Scapegoat.DynamicImpact` fixture fails its off-axis glancing-hit and wall-check assertions on `54a5859` and on SG-41. Both runs still recorded the prop hit and the guard-to-guard relay, with the second guard moving 182 cm. The original baseline run is saved alongside the SG-41 log.

Raw Editor logs, source frames and the temporary review fixtures are under `Saved/SG41` in the production worktree. The visual and Goatcatcher fixtures also write to their original folders under `Saved`.
