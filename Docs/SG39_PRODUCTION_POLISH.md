# SG-39 production polish consolidation

This production merge has four parents. The original SG-36 checkpoint `7cb82f9` remains the first parent. The reviewed onboarding `76414e9`, physics and recovery `f816a0f`, and Goatcatcher `a82cdaa` checkpoints are direct merge parents.

## Integration decisions

- The unarmed Goatcatcher keeps the skeletal guard’s get-up and uses the same ring return routine as both royal guards. A return takes precedence over catcher patrol or pursuit. It interrupts an active catch attempt through the existing interruption cooldown.
- The tabletop exception applies to the goat’s movement queries and goat-specific shove. The physical mug, plate, bread, and chicken still use their original collision bodies. An actual mug hit interrupted a live catcher windup while the goat stayed in place.
- A royal strike, fire, finale guard pressure, or bond transfer has visual priority over catcher status. A catch warning or stun takes priority over ordinary control hints. Tactical bleat chooses a winding royal guard ahead of a closer winding catcher. With both warnings active, the captured frame shows the royal danger strip and the armed guard’s marker.

## Editor checks

| Check | Combined result |
|---|---|
| Opening and controls | Audio-enabled 720p run handed off at 11.000 s. The King’s intro and the bond caption tracked their original cues. The run checked Escape, R, movement, jumping, the optional controls, and option persistence. |
| Catcher return and get-up | A staged east ejection returned to clear floor in 1.90 s. The open west approach returned on foot in 1.13 s. The 30 FPS ragdoll test retained a 1.800 s Comedy handoff, with a 0.1 cm first-frame head change. |
| Catch and counterplay | The catcher inflicted no catch damage. The native input run measured 1 s of stun and 3 s of immunity. Movement resumed while held, a new stun request during immunity was rejected, and the catcher remained on cooldown when immunity expired. R during a live stun cleared the catcher and status timers while retaining the selected options. A regular headbutt, tactical bleat, Royal Fart, a crate and a mug each interrupted the catch. |
| Royal guards and props | An Act IV run confirmed the catcher and both original guards were distinct and active. Ordinary sprint and headbutt moved the downstream crate in the opening, fire-side, and Act IV relays. Both banquet experiments still scattered loose props and spoiled the toast. The four prop roles produced no upward goat velocity or idle sideways displacement in 12 matched impacts. |
| Water and catapult | Both water barrels doused the brazier in Acts III and IV. Center landed at 161.80 s for 0 damage and won at 180.00 s with 21 HP. The default left aim landed at 161.80 s for 38 damage and took the goat from 21 HP to defeat. Both routes restarted into a fresh Act I. |
| Independent options | The catcher-only, Air-Slam-only, Royal-Fart-only and all-disabled routes passed. |

The east launch, the recovery checks, and overlapping-warning tests use staged starting conditions. They exercise the real movement, animation, HUD and input paths. The two festival routes use the prior environmental input fixture to exercise the actual water barrels, controls, launch, landing and restart. Raw Editor logs are under `Saved/SG39`.

## Gameplay evidence

- [Opening bond transfer](SG39_Evidence/01_Opening_Bond.png) and [contextual controls with a live cooldown](SG39_Evidence/02_Gameplay_Controls.png).
- [Catch windup](SG39_Evidence/03_Catch_Windup.png) and [royal warning during the overlapping catch](SG39_Evidence/04_Royal_Warning_Priority.png).
- [Brazier doused](SG39_Evidence/05_Water_Douse.png), [safe center flight HUD](SG39_Evidence/06_Finale_Safe_Flight.png), and [unsafe left flight HUD](SG39_Evidence/07_Finale_Unsafe_Flight.png).

## Standalone Editor launch

Run the following PowerShell command after building the Editor target. It starts the real courtyard with the opening and all three experiments. Remove an experiment’s own token to run without it.

```powershell
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$project = 'C:\Users\KAAN BARTU BOZKURT\.codex\worktrees\sg-32-production\KingdomJam\KingdomJam.uproject'
$route = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart?SG38'
& $editor $project $route -game -AudioMixer -d3d11 -Windowed -ForceRes -ResX=1280 -ResY=720
```
