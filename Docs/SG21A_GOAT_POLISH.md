# SG-21A review

SG-21A starts at the reviewed SG-21 checkpoint `d9bdc03`. Use `?SG21` on the existing greybox to select the goat. The launch and asset rebuild commands are in the [goat production guide](../CharacterSource/Goat/README.md).

## Headbutt contact

The goat starts its anticipation on input. Six probes follow the evaluated horns, brow, forehead and muzzle. The root capsule still sweeps normally. The head probes shorten the lunge and remove inward velocity at a blocking surface during the attack. An incoming physics body can reserve up to 2 cm of clearance for its next step. The existing resolver applies the confirmed hit once, with sprint power taken from the approach and the target velocity sampled at contact. Low props can meet the muzzle below the horn arc. Taller fixtures resolve when the horn and forehead arc reaches the surface.

The 60 FPS rendered comparison used the same target placements, camera and lighting. The fixture samples skinned vertices against the character capsules and the nominal box or cylinder surfaces during the first 235 ms. The two character fixtures stay in their lanes until struck. The moving crate approaches at 180 cm/s. Measured depth is in centimetres.

| Target | Standing before | Standing after | Sprint before | Sprint after |
|---|---:|---:|---:|---:|
| King | 34.57 | 0.00 | 29.68 | 0.00 |
| Guard | 33.67 | 0.00 | 29.23 | 0.00 |
| Crate | 19.33 | 0.00 | 19.30 | 0.00 |
| Barrel | 25.26 | 0.00 | 23.22 | 0.00 |
| Wall | 5.99 | 0.00 | 6.00 | 0.00 |
| Moving crate | 0.89 | 0.00 | 1.34 | 0.00 |
| King near wall | 36.36 | 0.00 | 36.58 | 0.00 |

Each polished fixture recorded one contact cue. The visible contact samples landed 50–100 ms after input. The king-near-wall sprint took the existing checked-impact path with no lift. The greybox character meshes can show a small gap at contact where the collision capsule extends past the block-shaped placeholder body.

## Character identity and gaits

The Blender master, DevB static mesh and skeletal model retain the 2,063 vertices, 4,122 triangles, original eye textures and face silhouette. The sampled 115 eye vertices and 43 eyelid vertices are fully weighted to the head. Their measured distortion relative to the head was below 0.00002 cm. The muzzle and beard retain the existing jaw flex.

SG-21 previewed at gameplay size using an animation scale track. SG-21A's imported reference mesh is 102.92 cm high, matching the original static goat's 102.91 cm. It retains the original texture connections and now imports the authored normals and tangents together. Fixed skeletal bounds keep the rescaled model visible in DX12. A slight lift and stabilization in the idle and gait head poses exposes the original narrow pupils under the brow. The Blender geometry and textures are preserved.

| Gait | Gameplay speed | SG-21 stance error | SG-21A stance error |
|---|---:|---:|---:|
| Walk | 100 cm/s | 4.51 cm/s | 3.03 cm/s |
| Run | 500 cm/s | 11.97 cm/s | <0.001 cm/s |
| Sprint | 760 cm/s | 38.97 cm/s | 15.55 cm/s |

The stance figures are RMS ankle counter-motion errors at authored gait speed. Gait blends and turns can still slide. The headbutt has a short recoil into anticipation, a committed downward strike and an ear and tail settle. All nine clips are in the editable Blender file and imported into Unreal.

## Gameplay regressions

The guard relay now retains the last swept position until it has quarter-centimetre travel to test. The previous loop advanced its sample origin even when it discarded sub-centimetre steps. A fast guard could therefore cross the receiver with no sweep at an unrestricted frame rate.

| Frame rate | SG-21 | SG-21A |
|---|---|---|
| Fixed 30 FPS | Pass, 177 cm receiver travel | Pass, 177 cm |
| Fixed 60 FPS | Pass, 182 cm | Pass, 182 cm |
| Fixed 120 FPS | Pass, 186 cm | Pass, 186 cm |
| Unrestricted | One pass and one miss | Three passes, 191 cm each |

The full-round automation completed all five festival days with either pawn. It also checked catapult controls, damage outcomes and restart. SG-17 sabotage passed with either pawn, including the opening toast, water barrel, cover and fire rearming. The rendered goat automation exercised movement, sprint, jumping, landing, bleat, headbutt and single bond damage.

## Local evidence

The matching static, before and after face frames are in `Saved/SG21A/Identity`. The standing and sprint contact frames and measurement logs are in `Saved/SG21A/Contact` and `Saved/SG21A/GoatContact-*.log`. The animation and gameplay camera frames are in `Saved/SG21A/Animation`.
