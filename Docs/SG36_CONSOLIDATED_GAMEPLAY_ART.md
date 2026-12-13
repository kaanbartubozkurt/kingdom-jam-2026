# SG-36 consolidated gameplay and art

The first parent is production `4e8a0dd`. The two reviewed tips are physical props `a7b8383` and comedy experiments `a6b751b`. Festival depth `8f67480` comes through the SG-35 parent. The original checkpoints remain available.

## Standalone Editor launch

Run this in PowerShell to open the real courtyard with SG-30B, Comedy, SG-33, the final prop visuals and both SG-35 experiments.

```powershell
& 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe' 'C:\Users\KAAN BARTU BOZKURT\.codex\worktrees\sg-32-production\KingdomJam\KingdomJam.uproject' '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart' -game
```

Omit either SG-35 option to disable its experiment. Omit both for the regular controls. The final prop visuals load in all three configurations.

## Semantic integration

- In `ScapegoatCourtyard.cpp`, SG-30B still selects the practice anchors and registers the physics roots before SG-34A fits the visual children. SG-33's guard routing, strike resolution and recovery windows still operate on the existing collision bodies.
- In `ScapegoatSabotage.cpp`, SG-34A adds the chair and four loose items to the existing toast displacement list. SG-33 still controls toast credit, the duel delay, douse rewards and the Act IV rekindle. The existing SG-30B positions, physics masses and collision envelopes are reused.
- Both SG-35 pulses query the simulated bodies. The attached art meshes and barrel badges remain collisionless, and the query-only catapult levers do not receive an impulse. All 58 incoming art payloads matched their Git LFS hashes and byte counts. The courtyard map still matches SHA-256 `22c426027c9586e0afe1c4ffa71fa119b9a46fa983092b6d12426bd77087d612`.

## Measured Editor checks

| Check | Result |
|---|---|
| Air Slam banquet | A descent click drove the table body at 3.05 s. The two final wooden plates travelled about 60 cm each and spoiled the toast. The goat stayed at full health. |
| Royal Fart banquet | One **F** input moved the chair 65.8 cm and the plates 58.2 and 58.1 cm. The resulting contacts spoiled the toast and awarded the SG-33 duel delay. |
| Crate relays | The opening, fire-side and Act IV pairs made downstream contacts at approximately 1,398, 1,374 and 801 cm/s with the final crate meshes. Grounded headbutt still worked with both experimental flags. |
| Water and duel cover | The primary barrel was reachable and doused at 55.62–55.67 s. The reserve doused at 90.55–90.58 s after the rekindle. A standing shove put the fitted table in the strike path and the guard strike resolved as blocked at 24.20 s. |
| Character contacts and recovery | Royal Fart produced controlled shoves on the King and guard, with no knockdown or bond damage in those checks. Both Comedy recoveries handed off at 1.800 s. The guard pose sample is noted below. |
| Finale | The existing guard interference was cleared by bleat. Air Slam and Royal Fart beside the right lever left the aim on left stone. A regular grounded lever hit selected hay, transferred zero damage and led to victory at 180 s with 21 HP. The deliberate unsafe run reached the same 161.80 s landing using the existing 38-damage rule. |
| Options, cooldown and restart | The disabled, Air Slam-only, Royal Fart-only and combined routes passed. Early repeat **F** input stayed on cooldown and a new cast worked after ten seconds. **R** during a slam or puff cleared the action, feedback and audio, restored the props, and kept the selected options. |

The focused banquet, prop and finale harnesses used ordinary player inputs. The recovery harness staged impacts to measure the handoff. Raw Editor logs are in `Saved/SG36` under the production worktree.

## Collision and presentation limitations

- The solid table root still fills the visible space between the legs. A PhysicsBody trace through the open-looking underside of the banquet table hit the root at Z=23 cm. The art fit suite verified root/mesh bounds, hit events, CCD and collisionless children. The retained basic shapes approximate the chair, barrel and other silhouettes.
- The guard recovered on schedule, but one rendered test sampled a **34.9 cm pelvis and 35.0 cm head change** across the physics-to-animation handoff. The timing assertion passed. Review the pose transition in human play, especially around props. The King's corresponding handoff deltas were 0.0 cm in the same run.

## Gameplay captures

- [Air Slam at the banquet](SG36_Evidence/01_Banquet_Air_Slam.png)
- [Royal Fart scatters the banquet](SG36_Evidence/02_Banquet_Royal_Fart.png)
- [Opening relay with final crates](SG36_Evidence/03_Opening_Relay.png)
- [Trial by Fire douse](SG36_Evidence/04_Water_Douse.png)
- [Hay selected after the grounded lever hit](SG36_Evidence/05_Finale_Hay.png)
