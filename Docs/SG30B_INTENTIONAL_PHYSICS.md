# SG-30B intentional physics courtyard

The candidate runs in the real courtyard on `codex/sg-30b-intentional-physics`. The SG-29B rollback branch remains at `c508967`. Start an Editor standalone session with the map URL below.

```text
/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B
```

Append `?SG27SkipOpening` to go straight to Act I. `?SG28Comedy` and `?SG28Organic` select their existing options. **R** reloads into Act I and retains the selected layout and variants. Omit `?SG30B` to play the SG-29B prop layout on the same courtyard.

## Placements

Coordinates are Unreal centimetres. The Editor traced all four new practice markers to the courtyard floor at Z=0. Existing practice spawning places their 64 cm bodies at Z=35. Other rows give runtime body spawn centres before settling.

| Prop | SG-29B | SG-30B | Intended play |
|---|---|---|---|
| Opening lead marker | (−440, −980, 0) | **(−480, −770, 0)** | Approach from the south and sprint along +Y. |
| Opening follower marker | (−440, −810, 0) | **(−480, −585, 0)** | Receives the first crate's momentum across the 1.21 m starting gap. |
| Duel cover | (604, −202, 39), yaw 0° | **(323, −182, 39), yaw 90°** | Approach from the south, stop, and headbutt toward the guard-to-pad line. |
| Primary barrel | (−38, 440, 43) | **(5, 520, 43)** | Take a southwest run-up toward the brazier. Its centre starts 3.10 m from the brazier, down from 3.95 m. |
| Fire-side lead | (−165, 808, 35) | **(−270, 710, 35)** | Approach from the west and sprint along +X. |
| Fire-side follower | (−68, 829, 35) | **(−105, 710, 35)** | Receives the lead across the 1.01 m starting gap. |
| Act IV lead marker | — | **(−300, 1140, 0)** | Approach from the northwest via the inner west side. |
| Act IV follower marker | — | **(−165, 1035, 0)** | A diagonal relay toward the brazier, 1.71 m from the lead centre. |
| Reserve barrel | (505, 450, 43) | (505, 450, 43) | Use the separate southeast approach after Royal Chaos rekindles the brazier. |

The choice to pre-stage the Act IV pair keeps both bodies available from Act I, so players can set up during earlier acts. The pair sits away from the opening, primary water lane and catapult controls. The west-side approach stays inside the fence. The spare practice crate, sideline table, scenery, traversal anchors and catapult remain in their SG-29B positions.

The map adds four `PracticeCrate` Target Points and marks two original Target Points for the opt-in swap. The full-game URL selects the candidate only on `L_Courtyard` with `SG29A` and festival sabotage enabled. Practice crates use the existing 14 kg body, tags and relay feedback. Fire crates use their existing 14 kg bodies. Cover and barrels use their existing 28 kg and 18 kg bodies. All retain their blocking PhysicsBody collision. DevB can replace the temporary visuals through the existing art and festival contracts. See [Festival integration](SG_FESTIVAL_CONTRACT.md).

## Measured Editor validation

The input fixture used standard movement, sprint, left-click headbutt, and **R** on the real map. All prop movement came from the existing runtime headbutt and physics solver. The checks covered starting positions, body mass, collision, one deliberate shove per play, and fresh props on restart. The reserve and Act IV relay runs first doused Act III so they could reach Act IV at 90 s.

| Scenario | Observed result |
|---|---|
| Opening relay | At 2.22 s one sprint headbutt sent momentum across the pair at about 1,398 cm/s. Runtime also registered a follow-on contact with the spare crate in this run. |
| Duel cover | A stationary headbutt at 3.10 s moved the table 1.60 m. The King reached the duel pad. The guard wound up at his normal post at 21.83 s and the strike resolved as blocked by physical cover at 23.98 s. |
| Primary water | The southwest sprint doused the brazier at 55.67 s before the first Act III burst. |
| Fire-side relay | One eastbound sprint headbutt at 55.37 s transferred momentum to the follower at about 1,375 cm/s. |
| Act IV relay | A northwest sprint headbutt at 90.33 s relayed to the follower at about 801 cm/s. The primary guard had travelled 4.96 m by the end of the observation. |
| Reserve water | A southeast sprint doused the rekindled brazier at 90.57 s. |
| Reset and layout selection | Stock props still spawn on the route without the option. **R** restored the selected layout, placed all displaced bodies at their starts and reset the fire state. The candidate also retained Organic when used with Comedy. |

## Evidence

- [Labeled top-down plan](SG30B_Evidence/SG30B_Courtyard_Layout.svg) based on the measured SG-30A courtyard map and the candidate coordinates.
- [Unreal Editor overhead](SG30B_Evidence/01_Courtyard_Overhead.png) with +Y to the right in the screenshot.
- [Goat-height opening run-up](SG30B_Evidence/02_Opening_Relay.png) and [Act III douse](SG30B_Evidence/03_Primary_Douse.png).
- [Duel cover at guard windup](SG30B_Evidence/04_Duel_Cover.png) and [Act IV relay at goat height](SG30B_Evidence/05_Act4_Relay.png).

## Remaining limitations

- Cover rewards a straight, grounded shove from rest. The verified approach starts about 1.37 m from the table, with the player stopped before the headbutt. Moving hits on the final orientation remain a playtest question.
- Sprint hits carry the light crates well beyond their starting pairs. The Act IV follower can settle near the brazier. Aim and subsequent contacts can shift the resting positions. The relay checks establish crate-to-crate contact. Character knockdowns require an additional contact and were outside these focused checks.
- Current temporary bodies share colours with other arena props. Their readability in a human playtest still depends on approach, camera angle and DevB's final visuals.
