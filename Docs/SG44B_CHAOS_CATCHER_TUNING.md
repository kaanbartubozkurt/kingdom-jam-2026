# SG-44B Final Chaos and catcher tuning

This candidate branches from `d71c139`. Add `?SG44B` to the real courtyard launch with `?SG29A?SG30B`. `?SG38` continues to enable the catcher independently. Remove `?SG44B` for the baseline cadence and prop layout. Restart preserves the selected options.

Run from the SG-44B worktree in PowerShell.

```powershell
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$project = (Resolve-Path .\KingdomJam.uproject).Path
$route = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart?SG38?SG44B'
& $editor $project $route -game
```

## Catch cadence

| Tuning | Acts II and III baseline → candidate | Act IV baseline → candidate |
| --- | ---: | ---: |
| Windup | 0.82 → 0.70 s | 0.82 → 0.70 s |
| Acquisition radius | 6.60 → 7.40 m | 8.50 → 9.15 m |
| Pursuit speed | 3.00 → 3.35 m/s | 3.85 → 4.15 m/s |
| Pursuit limit | 3.30 → 3.90 s | 4.50 → 4.90 s |
| Retry after pursuit ends | 3.00 → 2.15 s | 1.80 → 1.65 s |
| Retry after missed catch | 7.00 → 3.40 s | 5.00 → 2.80 s |
| Cooldown after successful catch | 7.00 → 5.00 s | 5.00 → 4.40 s |

First deployment waits 0.85 s, down from 1.40 s. Pursuits still break at the 10.60 m leash or time limit and return toward the post between attempts. Catch facing commits at windup. Threat priority, cover, reach and counters continue to determine whether contact succeeds. A catch deals zero direct damage, takes control for 1.00 s, and gives 3.00 s of immunity after movement resumes. Counter interruptions retain their 2.40 s cooldown.

## Act IV props

Five runtime bodies reuse the final wooden barrel and crate meshes. The existing Day IV group checks the footprints before activating them and disables simulation and collision when the act ends. Coordinates are body spawn centers in Unreal centimetres, before settling.

| Lane and role | X | Y | Z | Mass |
| --- | ---: | ---: | ---: | ---: |
| West lead barrel | −490 | 1120 | 43 | 18 kg |
| West relay crate | −428 | 968 | 35 | 14 kg |
| West end crate | −366 | 816 | 35 | 14 kg |
| East lead barrel | 460 | 935 | 43 | 18 kg |
| East relay crate | 460 | 1090 | 35 | 14 kg |

The western approach runs inside the fence and aims southeast along the lane. The eastern approach runs north from the lower side of the fire station, clear of the reserve barrel's douse line. In the rendered candidate run, ordinary sprint headbutts produced a 1,038 cm/s west relay and a 1,513 cm/s east relay.

## Matched Editor results

The same Editor build ran each route with and without `?SG44B`. The environmental route used cover, both water barrels, and the same two Act IV run-ups. The direct route responded to threats with headbutts. Both used the normal player input path. Act HP is sampled on entry. Attempts are started catch windups. Lost control is the total time spent in the catcher stun.

| Route | Mode | Pursuits | Attempts | Catches | Lost control | HP at Acts I / II / III / IV / V | Result |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- |
| Environmental | Baseline | 3 | 3 | 0 | 0 s | 100 / 100 / 67 / 79 / 21 | Victory, 21 HP |
| Environmental | Candidate | 9 | 8 | 4 | 4 s | 100 / 100 / 67 / 79 / 21 | Victory, 21 HP |
| Direct | Baseline | 15 | 13 | 11 | 11 s | 100 / 100 / 100 / 100 / 88 | Victory, 88 HP |
| Direct | Candidate | 18 | 17 | 15 | 15 s | 100 / 100 / 100 / 100 / 100 | Victory, 100 HP |

All four runs reached the safe hay landing and won at 180.00 s. The longest single control loss was 1.00 s. Successive candidate catches were at least 7.78 s apart on the environmental route and 5.75 s apart on the direct route.

In Act IV, environmental windups rose from 2 to 7, with catches rising from 0 to 4. Direct windups rose from 6 to 7, with catches rising from 4 to 6. The environmental route produced 2 reported Act IV relays with the candidate and 0 at baseline. The direct route did not report a relay. Neither route recorded a qualifying Act IV prop-to-character hit. The relay count uses the game's feedback events, which are rate limited. Both guards continued moving in Act IV. The environmental candidate logged 18.00 m and 20.81 m of guard travel.

### Frame time

The environmental pair used the same offscreen 720p D3D11 viewport with VSync off. Each run captured 2,520 wall-clock frame intervals between 92 and 134 simulated seconds. The direct pair used NullRHI for gameplay checks.

| Act IV frame interval | Baseline | Candidate |
| --- | ---: | ---: |
| Median | 8.015 ms | 8.305 ms |
| 95th percentile | 10.652 ms | 11.030 ms |
| 99th percentile | 12.011 ms | 11.968 ms |

The median and 95th percentile rose by 0.29 and 0.38 ms in this pair. The 99th percentile was nearly flat. These measurements cover one machine and one rendered pair.

### Focused checks

A catch at 89 HP left health at 89. Movement, jump and attacks locked for one second. Held movement resumed, and the next three seconds rejected another stun. A sidestep beat the committed facing while still in reach. Sprint escaped reach. A crate blocked the sweep while the goat remained in reach and aligned. Headbutt, tactical bleat, Royal Fart, and a moving crate each interrupted a live windup. Restart during the live stun restored Act I at 100 HP and cleared the catcher and timers. Round restart also restored the selected prop state.

Local Editor logs and the temporary comparison fixture are in `Saved/SG44B` in the review worktree.
