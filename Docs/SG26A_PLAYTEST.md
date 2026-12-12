# SG-26A human playtest corrections

## Knockdown eligibility

Movement input reached 760 cm/s on the angled king approach. The confirmed contact had 661 cm/s of closing speed, which the aim penalty reduced to 457 cm/s. The rear approach to the guard had 700 cm/s of closing speed, reduced to 554 cm/s. Both fell below the 575 cm/s knockdown gate. The king also had a separate physical-reaction speed gate and a strict aim gate.

Non-glancing horn contacts now qualify using relative closing speed. The established angle penalty still controls transferred force. Both physics velocity caps, the guard relay lane, the checked fall near cover, the recovery clearance search, and the king's fire-warning behavior remain in use. The moving guard's cover lane measured 54 cm and still used the animated fall.

## Character contact

The original horn probes could confirm the hit while sprint motion continued past the side of the standing capsule. The cape, arms, and legs reach outside that capsule. The lunge and the following animation frames could therefore put the meshes inside one another as the goat slid past. The follow-through correction measures the skinned silhouette of the nearby or struck character and clips forward motion only where the animated goat would cross it. The original horn probes still confirm the gameplay contact.

These are peak depths of goat render vertices inside the other character's skinned triangles, in centimetres. The Editor captured the posed LOD0 meshes at 60 FPS. A point counted when at least two of three ray directions classified it inside the target mesh, and the nearest surface was more than 0.12 cm away. Zero means no measured penetration above that threshold in the sampled frames.

| Input-driven approach | Before | After |
|---|---:|---:|
| Walk into the king from the front | 2.60 | 0 detected |
| Sprint diagonally into the king | 8.36 | 0 detected |
| Sprint into the guard from the rear | 13.16 | 0 detected |
| Sprint into the king's flank | 1.51 | 1.03 |
| Sprint into the moving guard near cover | 19.84 | 0.87 |

The stationary guard hit also stayed standing. Its settled starting distance was increased for the final fixture to avoid starting with the meshes interpenetrating. The penetration table uses the repeated walk and sprint approaches. Small surface overlaps can still occur at contact and at the edges of a recovering pose.

## Spear grip

The old palm faced down and its knuckles ran across the vertical spear. The derived rig now aligns the knuckle row to the shaft. A finger joint closes the glove during held poses, and the authored hand geometry curves around the measured shaft section. The spear itself, base armour, collision and attack timing retain their original assets and rules. The glove's inner edges retain some faceting in tight side views.

The Editor checks covered frontal, rear, side and moving-target hits, a stationary hit, blocked recovery, detachment, regrip, restart, guard relay, successful dousing and the single 11 HP duel transfer. Grip captures include front and side views in idle and close-ups during walk, run, windup and attack. Render captures and measurements are under `Saved/SG26A`.
