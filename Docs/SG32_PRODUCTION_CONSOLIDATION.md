# SG-32 production consolidation

The baseline is `c508967`. The integration retains level design `496dfc9` and character behavior `0373f16` as merge parents. Both original branches and the SG-29B rollback branch remain available.

## Standalone Editor

Run this in PowerShell. It opens the real courtyard with the SG-30B layout, Comedy and the story opening.

```powershell
& 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe' 'C:\Users\KAAN BARTU BOZKURT\.codex\worktrees\sg-32-production\KingdomJam\KingdomJam.uproject' '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy' -game
```

## Courtyard integration review

- `SpawnArena` still selects the SG-30B crate markers at spawn and registers the physical bodies through the existing impact path. The marker tags select the layout at spawn. Character targeting and pathing use the live actors and collision.
- `UpdateGuards` and `WalkToKing` retain SG-31A's skeletal patrol, bounded pursuit and facing. The pursuit sweep still checks collision and the strike sweep still recognizes a movable PhysicsBody as cover. The guard wound up at (236.00, 42.80) cm and the King was at (416.03, −23.34) cm in the combined cover run. The standing shove put the table at (332.15, −22.03) cm, where it blocked the strike.
- `GetArenaOptions` retains the real-courtyard route, SG-30B and the selected variants on restart. The staged courtyard asset matched SG-30B's Git LFS SHA-256 `22c426027c9586e0afe1c4ffa71fa119b9a46fa983092b6d12426bd77087d612`. The gameplay and content changes are the two reviewed deltas. See [SG-30B placements and layout](SG30B_INTENTIONAL_PHYSICS.md).

## Combined Editor results

The SG-30B contact, SG-31A recovery and real-courtyard festival fixtures ran with their original assertions. The prop checks used movement, sprint, headbutt and restart input. The open-floor recovery check set up the impacts directly and observed the skeletal handoff. The finale fixture stages repeatable hazard encounters, then uses ordinary movement and headbutt input on the levers. The existing greybox guard-character suite also passed.

| Check | Observed result |
|---|---|
| Opening relay | Downstream contact at about 1,398 cm/s after the 2.22 s sprint headbutt. |
| Fire-side relay | Downstream contact at about 1,374 cm/s in Act III. |
| Act IV relay | Downstream contact at about 801 cm/s after the 90.33 s headbutt. |
| Duel cover | The player moved the table 1.60 m. The guard's strike resolved as blocked by physical cover at 24.20 s. |
| Water | Primary douse at 55.67 s, before the first Act III burst. Reserve douse at 90.57 s after the Act IV rekindle. |
| Character movement | The King travelled 4.86 m in the duel test and reached the pad. The primary guard travelled 8.04 m before the test ended. By the end of the Act IV relay observation, cumulative paths were 13.96 m for the King and 33.56 m for the primary guard. |
| Recovery and Comedy down time | Both characters recovered at 1.800 s on open floor. At the handoff frame the King's pelvis and head deltas were 0.0 cm. The guard's were 11.5 cm and 11.4 cm. The guard used a 0 cm capsule clearance offset. These are frame-to-frame observations from one recovery per character. |
| Catapult | Centre hay dealt 0 damage. Right and left stone each dealt 38 damage once. The full fixture passed the survivable results, the low-health defeat and the mid-flight restart with landing and damage events cleared. |
| Restart and options | The full route restarted into Act I with fresh health, timer and default aim. The prop fixture restored the candidate bodies, fire state and layout, retained Comedy with or without Organic, and verified the original layout without SG-30B. |

## Baseline failures tracked separately

| Earlier baseline result | Combined result |
|---|---|
| `Scapegoat.RoyalCharacter` on the greybox playground missed the controlled clip on a checked or glancing hit and failed the centered-sprint-only simulation count. | Both failures reproduced with the unchanged assertions. Reference logs `RoyalCharacterBaseline.log` and `characters-royal-playground.log`. |
| Organic-only full festival on the prior courtyard failed the 180-second survival, final headbutt and victory VO assertions after the unsafe landing. | The SG-30B plus Organic route passed the same two-run festival assertions, including the unsafe landing and victory. Reference logs `OrganicBaselineFull.log` and `characters-organic-full.log`. |
| The earlier baseline recovery probe could not start guard skeletal recovery and counted only one completed recovery. | The combined SG-30B and Comedy recovery probe completed both. Reference logs `Baseline.log` and `characters-recovery.log`. |

Current run logs are in `Saved/SG32` in the integration worktree. Prior baseline logs are in `Saved/SG31A` in the SG-31A worktree.
