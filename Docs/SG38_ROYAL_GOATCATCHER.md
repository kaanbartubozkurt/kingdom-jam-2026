# SG-38 Royal Goatcatcher

The Editor candidate branches from 7cb82f9. Add the independent ?SG38 option when launching the full game. **R** starts a fresh round and retains the option.

~~~text
/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG27SkipOpening?SG30B?SG28Comedy?SG33?SG35Fart?SG38
~~~

SG-33 and Royal Fart retain their own options. The catcher can also deploy on the real courtyard with only the full-game override and ?SG38. The map and art packages match the baseline.

## Catch and counterplay

- One unarmed catcher enters at the start of Act II. The two royal guards keep their original assignments. The catcher uses their rig, movement, anticipation and recovery animations. It leaves for the finale.
- A catch commits to its initial facing and plays a 0.82-second windup. The animation and HUD label signal the attempt. The goat must still be in the forward arc, on the ground, within 144 cm and clear of obstacles at contact. A catch yields to an active royal warning or demonstration.
- A catch holds goat movement and actions for 1.0 seconds. Look and restart remain available. The next 3.0 seconds give catch immunity. A resolved attempt starts a 7-second cooldown, shortened to 5 seconds in Royal Chaos. The catch applies no HP or bond damage.
- The catcher returns toward its post between pursuits. The 10.6 m leash and collision sweeps bound its movement. Royal Chaos raises the pursuit limit from 3.3 to 4.5 seconds and the maximum speed from 300 to 385 cm/s.
- Sprint can leave reach and a sidestep can clear the committed angle. A grounded headbutt, tactical bleat, Royal Fart or a moving prop can cancel the attempt. Static geometry and blocking physics bodies interrupt the catch path.

## Matched Editor runs

Both sides used the same SG-36 playtest options and input policy. The only route option that varied was ?SG38. HP is sampled on entry to each act. An em dash marks an act the run did not reach.

| Route | SG-38 | Act I | Act II | Act III | Act IV | Act V | Finish |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| Idle | Off | 100 | 100 | 45 | — | — | Defeat at 81.15 s |
| Idle | On | 100 | 100 | 45 | — | — | Defeat at 81.15 s |
| Direct | Off | 100 | 100 | 100 | 100 | 100 | Victory at 180 s, 100 HP |
| Direct | On | 100 | 100 | 100 | 100 | 100 | Victory at 180 s, 100 HP |
| Environmental | Off | 100 | 100 | 67 | 79 | 21 | Victory at 180 s, 21 HP |
| Environmental | On | 100 | 100 | 67 | 79 | 21 | Victory at 180 s, 21 HP |

The direct route went from 18 to 17 headbutts with SG-38 enabled. The catcher landed 11 catches in that route and five in the environmental route, whose player waited in place after dousing the reserve barrel. The environmental run kept duel cover, both douses and the safe landing. These are scripted routes. Human review can judge how the cadence feels when players actively counter the catcher.

## Focused Editor checks

- A live catch left the goat at 89 HP. Movement, jump and attacks were locked during the one-second stun. Held movement resumed on recovery. A new stun request during the three-second immunity window was rejected, and the catcher remained on cooldown after immunity expired.
- Sprint left catch range. A sidestep stayed within 144 cm and escaped the committed facing. A crate placed in the contact path blocked the catch while the goat remained in both range and facing.
- A normal headbutt, tactical bleat, Royal Fart and a moving crate each interrupted a pending catch. The catcher steered around a blocking crate and reached 385 cm/s pursuit speed in Royal Chaos with both royal guards present.
- Restart during a live stun returned to Act I, destroyed the old catcher, restored 100 HP and cleared the stun and immunity. The independent route also caught and recovered with only the full-game override and ?SG38.

The focused fixture is Scapegoat.Goatcatcher. Select a case with -SG38Counter=stun, restart, sprint, dodge, headbutt, bleat, fart, prop, cover, navigate or chaos. The full route comparisons reused the SG-36 festival fixture. Local logs, the runner and a copy of the SG-36 comparison fixture are under Saved/SG38.
