# SCAPEGOAT SG-21C comparison playtest

Open `SG21C-Win64-Development/Windows/KingdomJam.exe` in the Desktop's `SCAPEGOAT_Builds` folder. Choose **Play** for the dynamic festival or **Play SG-21B** for the previous festival rules. **Esc → Main Menu** returns to the selector. **Restart** and **R** keep the selected ruleset. The original SG-21B package is still available in its own folder.

## What to compare

1. Aim at a nearby prop or character in the Opening Ceremony. SG-21C brackets the selected target and names it by the reticle. Turn away or put a wall in the way to clear the preview. The actual hit follows the animated horns, brow, or muzzle and resolves the first physical contact.
2. Compare a stationary hit, a sprint head-on, and a sprint past the side of a target. A direct hit at high closing speed can knock a character down. An angled hit or a target moving away reduces the effect. Compare the same sprint near a wall to see the shorter, grounded reaction.
3. Aim at a knocked-down character and watch the gold brackets as they get up and brace. The character becomes vulnerable again after the brief grace period. A headbutt itself causes no bond damage.
4. On Day 2, watch the guard follow the king before winding up. Use a table as cover or headbutt a crate across the guard's path. A fast prop can knock the guard down and stop the strike. Try a nearby bleat during another windup.
5. In Royal Chaos, line up the two guards and sprint into the nearer one. A launched guard can shove the second guard once. Watch for both the fire and guard warnings, then douse the brazier with the water barrel.
6. On Day 5, use the same headbutt controls to select the center hay or an unsafe side landing. Restart during flight and check that the new Opening Ceremony starts at full health with a fresh clock.

## Impact tuning and scope

SG-21C shares the SG-20 resolver with the Heavy playground. A clean open knockdown has up to 1,050 cm/s of horizontal launch and 175 cm/s of lift. A hit checked by a nearby obstacle has up to 225 cm/s of grounded shove. Knockdown lasts 0.78 seconds with a further 0.95 seconds of bracing. Momentum and alignment also govern prop impulses, with the SG-20 cap of 2,050 cm/s for a full-weight prop before its direction is applied. Tables take a reduced impulse. A guard relay passes a smaller hit to a single receiver.

The five festival days, damage bond, and catapult sequence use the existing festival rules. Day 5 keeps the king's scripted movement and resolves the catapult controls before physical impacts. The greybox supplies the king and guard placeholders. The DevB courtyard and licensed StylizedProvencal content are outside the internal package.

## Direct launch options

From the package's `Windows` folder, run either command in PowerShell.

```powershell
& .\KingdomJam.exe '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C'
& .\KingdomJam.exe '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21B'
```

The existing `ScapegoatPlayground?SG20?SG21` comparison and the [SG-21B playtest instructions](SG21B_PLAYTEST.md) still apply.

## Verification

The Win64 Development executable opened both festival variants from the main menu. A positioned DX12 check displayed focus brackets and labels for the king and royal toast. The SG-21C package passed the targeted dynamic-festival test for selection, single animated contact, closing-speed-dependent knockdown and recovery, a prop interruption in the duel, and one guard relay in Royal Chaos. The full-round, festival lifecycle, and SG-17 sabotage tests passed. The SG-21B full round and both SG-20 and SG-19 Heavy playground regressions passed on the same package.

The rendered SG-21A contact suite ran in the SG-21C full festival. All 14 standing and sprint fixtures recorded a single hit cue and zero measured mesh penetration. The goat animation test also passed. The manifest contains all 27 existing audio packages and excludes the DevB courtyard and StylizedProvencal assets. The archived SG-21B game binary's checksum matched its pre-build value.
