# SG-28B comedy physics comparison

`?SG28Comedy` enables the experiment on the production greybox route. Main Menu → Play starts the accepted festival. `R` keeps the active preset. `SG28Organic` is a separate switch and both comparison commands below leave it off.

## Tuning

| Launch option | Default | Range | Effect |
|---|---:|---:|---|
| `SG28Heavy` | 1.55 | 1.40–1.70 | Horizontal launch strength and ragdoll speed cap for a clean sprint knockdown |
| `SG28Down` | 1.80 s | 1.50–2.20 s | Hold before a physical or animated get-up can begin |
| `SG28Lift` | 1.40 | 1.00–1.50 | Vertical impulse multiplier on the eligible sprint launch |
| `SG28Spin` | 1.35 | 1.00–1.50 | Pitch impulse multiplier with a small yaw accent on the eligible ragdoll |

A longer capsule flight requires a clear swept path and floor at the destination. Detached bodies still use the existing wider clearance checks, bounded travel, safe standing-location tests, and spear recovery. The comedy preset uses the existing get-up clips with a slower rise. A blocked recovery can take longer than the configured hold, and a follow-up hit cannot extend the hold.

Standing and glancing hits use the original response. A hit on the king during a live fire warning uses the accepted launch and recovery so it still interacts with the existing burst. Guard attacks, festival timing, goat controls, and bond damage use the accepted values. Heavy contact and landings have larger dust bursts, and verified prop chains and guard relays get a short gold accent. Existing props and chain forces supply the contacts.

## Editor A/B launch

Run from the `KingdomJam` checkout after building its Editor target. Both commands skip the opening. Close one session before launching the other.

```powershell
$editor = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$project = (Resolve-Path .\KingdomJam.uproject).Path
$festival = '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22?SG27Story?SG27SkipOpening'

# A. Accepted festival
& $editor $project $festival -game -windowed -ResX=1280 -ResY=720

# B. Comedy physics
& $editor $project "${festival}?SG28Comedy?SG28Heavy=1.55?SG28Down=1.8?SG28Lift=1.4?SG28Spin=1.35" -game -windowed -ResX=1280 -ResY=720
```

## Rendered Editor comparison

The same player-input sprint and headbutt in an open lane produced these king ragdoll measurements at 1280 × 720.

| Measurement | Accepted | Comedy preset |
|---|---:|---:|
| Initial planar pelvis speed | 365 cm/s | 566 cm/s |
| Forward pelvis travel | 129 cm | 249 cm |
| Impact to recovery start | 0.63 s | 1.80 s |

The close-wall strike kept the accepted grounded 225 cm/s response. The targeted comparison also checked a standing hit, blocked guard recovery with spear restoration, a guard relay, a two-crate chain into one guard, restart, and a single 11 HP bond transfer. This was a matched contact test. The difficulty and frequency of chain reactions across a complete human-played festival still need A/B review.
