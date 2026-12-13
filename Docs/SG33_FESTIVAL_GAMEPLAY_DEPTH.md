# SG-33 festival gameplay depth

The candidate branches from production `4e8a0dd`. The real courtyard, SG-30B layout and Comedy remain the playtest configuration. Use this map URL in a standalone Unreal Editor session with `-game`.

```text
/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33
```

Omit `?SG33` to play the production rules in the same courtyard. **R** restores the round and keeps the selected options. The map, art and DevB actor contracts are the same as production.

## Rules under review

| Act | Candidate behavior |
|---|---|
| I · Opening Ceremony | Focusing the lead crate shows the sprint and relay cue. Ruining the toast holds the first duel warning until at least 24 seconds on the festival clock. Players can stage props before the duel. Staged water starts counting when Trial by Fire begins. |
| II · Royal Duel | Physical cover, bleat, a guard headbutt or knockdown, and a King displacement that actually clears a strike can earn a 6.5-second reprieve. After a full save the King uses a short flank regroup and alternates sides on successive saves. |
| III · Trial by Fire | The HUD offers water and displacement. The primary douse restores up to 12 HP, uses the existing quench feedback, and keeps the fire out until the Act IV rekindle. |
| IV · Royal Chaos | Resolved demonstrations get 2.8 seconds of extra rest. The first qualifying environmental save can restore up to 10 HP. A successful interruption can clear one guard while a second guard or the fire remains active. A full save can earn a seven-second reprieve. |
| V · Grand Finale | One guard pressures the outside lever approach for up to four seconds of aiming. A qualifying headbutt or prop contact, or a tactical bleat, sends that guard to a withdrawal point. Both guards steer through existing collision. The aim card shows the stone penalty and the direction of the one-hit correction to hay. Landing damage, lever steps and finale timing use the production rules. |

## Measured Editor outcomes

The paired trials ran on the same real courtyard and used the same player input policy for each comparison. The idle sample sent zero player input after the harness opened a fresh round. Active samples used movement, sprint, headbutt, optional bleat, and **R**. HP columns show the start of each act, before the next action. An em dash marks an act the run did not reach.

| Trial | Act I | Act II | Act III | Act IV | Act V | Finish |
|---|---:|---:|---:|---:|---:|---|
| Idle · production | 100 | 100 | 45 | — | — | Defeat at 81.15 s |
| Idle · SG-33 | 100 | 100 | 45 | — | — | Defeat at 81.15 s |
| Direct · production | 100 | 100 | 89 | 89 | 77 | Hay, victory at 180 s with 77 HP |
| Direct · SG-33 | 100 | 100 | 89 | 89 | 87 | Left stone, victory at 180 s with 49 HP |
| Cover and both barrels · production | 100 | 100 | 67 | 67 | — | Defeat at 121.40 s |
| Cover and both barrels · SG-33 | 100 | 100 | 67 | 79 | 21 | Hay, victory at 180 s with 21 HP |
| Cover and primary barrel, then leave Act IV fire live · production | 100 | 100 | 78 | 78 | — | Defeat at 121.40 s |
| Cover and primary barrel, then leave Act IV fire live · SG-33 | 100 | 100 | 67 | 79 | — | Defeat at 131.83 s |

| Trial pair | Act I | Act II | Act III | Act IV |
|---|---|---|---|---|
| Idle | No sabotage | No saves | No saves | — |
| Direct · production → SG-33 | Toast spoiled in both | 5 → 4 guard interruptions | 5 → 5 fire misses after displacement | 2 → 2 guard interruptions, 5 → 3 fire misses |
| Cover and both barrels · production → SG-33 | Toast spoiled in both | 2 → 1 cover saves | 1 → 1 douse | 1 → 1 douse |
| Leave Act IV fire live · production → SG-33 | Toast spoiled in both | 3 → 1 cover saves | 1 → 1 douse | No saves in either run |

- The first cover-and-barrels warning moved from 21.22 s to 24.00 s. The separate cover probe recorded a physical block at 24.20 s and a 6.50 s reprieve. Act II bleat stopped a windup at 24.02 s with the same reprieve. The bleat-and-barrels route also reached hay and won at 180 s with 10 HP.
- In the live-fire comparison, the baseline repeated Act IV warnings about 7.1 seconds apart within each phase. SG-33 repeated them about 9.9 seconds apart across 105 s. Both runs logged four warnings with fire and two guards. In the direct SG-33 run, a knockdown and a prop stopped the respective guards at 92.97 and 93.07 s while another part of the warning was still active. The prop save restored 10 HP.
- The environmental primary douse at 55.62 s restored 12 HP, and the reserve douse at 90.57 s restored 10 HP after the rekindle. The opening, fire-side and Act IV relays still produced physical contacts at approximately 1,398, 1,374 and 801 cm/s.
- The untouched finale pressure window ran from 139.63 to 143.63 s. Bleat ended it at 139.65 s. A separate headbutt ended it at 139.90 s, and a sidestep let the goat reach the right lever and land safely. The direct SG-33 trial cleared the guard but left the lever on stone. A clear guard route alone did not secure a lever hit.
- Hay dealt 0 damage. The surviving stone run transferred the full 38 HP at 161.80 s. An intentional unsafe run reached the same landing with 21 HP and was defeated. Restart restored 100 HP, Act I, the left aim, props, fire state, SG-30B, Comedy and the selected SG-33 state.

Editor logs and the per-act event extraction are in local `Saved/SG33`. The environmental production run ended before the catapult and missed the candidate's finale reachability assertion. The comparison records that loss at Act IV. The fixture used visible lever focus and allowed a side approach when testing the lever after a headbutt.

## Expected playtest improvements

The toast reward and on-target chain cue should make Act I useful for preparation. Reprieves and the regroup should create time to change tactics during the duel. Slower Act IV cadence should give players time to use the environment while both guards and the fire continue to matter. The finale should ask for a deliberate lever choice and give several ways to clear the approach. Human play is still needed to judge cue readability, guard-route friction and the perceived difficulty of leaving Act IV fire live. Prop contacts use the existing guard disruption path in the finale. The open-floor relay and the Act IV prop save were exercised directly, and the finale-specific pressure checks used bleat and headbutt.
