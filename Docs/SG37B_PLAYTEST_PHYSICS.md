# SG-37B human playtest physics fixes

The isolated worktree starts at `7cb82f9`. Runs use the real courtyard with SG30B, Comedy, SG33 and both optional SG35 mechanics. The change is in runtime physics and guard presentation code, with the original map and final prop art used for testing.

## Goat and tabletop pieces

The production mug, plate, bread and chicken bodies all blocked the goat's capsule. The baseline contact handler applied up to 180 cm/s horizontally and 70 cm/s upward to a grounded goat. The Editor also recorded bread, chicken and plate bodies becoming the goat's movement base. The character's usual sweeps, step-up and floor logic could therefore lift or carry the player as a piece rolled underneath.

The four tabletop roles keep their existing Chaos collision profiles and remain visible to the headbutt and prop contact queries. Only the goat's movement sweeps and floor queries ignore those roles. Their contacts with the goat no longer generate the separate gameplay shove and lift. Larger props retain the existing player response.

| Matched Editor measurement | Baseline | Candidate |
|---|---:|---:|
| Maximum gain in goat height across 12 tabletop strikes | 28.2 cm | 0.2 cm |
| Maximum sideways displacement with no movement input | 48.5 cm | 0.0 cm |
| Upward velocity after a tabletop strike | 53.7 cm/s | 0.0 cm/s |
| Normal Space jump peak in the same fixture | 483.7 cm/s | 483.7 cm/s |

Three approaches per mesh covered rotating or bouncing bodies and sprinting into an oncoming prop. The final wooden mug also displaced a guard through normal physics contact. The existing opening, fire-side and Act IV crate relay tests used ordinary sprint and headbutt. A single input moved the downstream crate in each measured relay. The Air Slam and Royal Fart banquet tests both scattered loose pieces, spoiled the toast and restarted cleanly.

## Guard return and get-up

The baseline east launch physically crossed the inner fence and left the guard 467.4 cm outside. The guard remained outside when the 12-second observation ended. The candidate uses the low authored fence colliders to identify the ring. It checks capsule clearance and courtyard floor along the near side for a way back. A stalled or unreachable route triggers a bounded reset to a capsule-clear point inside the ring. Both guards use the same return code and retain their existing patrol, pursuit and knockdown rules.

The east guard returned in 1.88 s from trial start. The west guard walked through the open gate and returned in 1.77 s, with a largest horizontal frame step of 5.0 cm. At a separate blocked west landing, the direct crossing and exterior detour both hit real static geometry. The guard reset to clear floor in 1.27 s. Restart restored the guard at the original interior post.

The guard get-up uses the last rendered ragdoll pelvis to position the first recovery snapshot and blends that pose out over 0.44 s. After the usual clearance wait, the guard can search around the original standing point if a movable prop has pinned the nearby recovery spots. The King uses the existing snapshot behavior.

In a matched 30 FPS replay, the first-frame pelvis and head changes dropped from 8.4 cm each to 0.0 cm and 0.4 cm. The largest head movement across the first 0.32 s fell from 24.5 cm to 15.8 cm per sampled frame. Three additional trials, including recovery beside the fence and another hit after standing, measured first-frame head changes of 0.1–0.3 cm. All four get-ups handed off at 1.800 s.

The fence fixture deliberately supplied the east launch velocity and staged the west landings. The pose fixture supplied the knockdown impulse to reproduce the handoff under fixed conditions. Those tests exercise the real movement, collider, and skeletal physics paths. They measure recovery after ejection and the pose transition, rather than estimating how often ordinary play causes either issue. Local Editor logs and the temporary fixture source are under `Saved/SG37B`.
