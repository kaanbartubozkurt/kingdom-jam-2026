# SG-43 final catapult and finale pacing

SG-43 starts at SG-45 production commit `81148667d9d91286c25ddd3a7fd643d7fe4164b1`. DevB delivery `07ff46c5418253bce9a3214bd74c64b3f0ca3cda` was imported as the 20 packages under `/Game/Scapegoat/Art/Environment/Catapult/`. UE 5.7 resolved the complete material and texture dependency chain within that directory. The 20 working files matched the size and SHA-256 of their incoming LFS pointers.

## Imported geometry

All dimensions are Unreal centimetres from the loaded LOD0 mesh. The seven meshes contain 8,088 triangles. The closure has seven materials and six baked Base Color textures. The base has three material slots. The controls share the textured control material, and the two stands share the solid stand material.

| Mesh | Triangles | Dimensions (X × Y × Z) | Assigned materials |
| --- | ---: | --- | --- |
| `SM_Catapult_Base` | 4,000 | 242.00 × 195.00 × 81.02 | Floor, left support, right support |
| `SM_Catapult_Arm` | 1,000 | 226.00 × 112.95 × 27.92 | Arm |
| `SM_Catapult_Seat` | 1,500 | 62.65 × 73.90 × 52.97 | Seat |
| `SM_Catapult_Control_L` | 750 | 70.02 × 19.19 × 66.06 | Control |
| `SM_Catapult_Control_R` | 750 | 70.02 × 19.19 × 66.06 | Control |
| `SM_Catapult_ControlBase_L` | 44 | 91.00 × 83.00 × 54.00 | Control stand |
| `SM_Catapult_ControlBase_R` | 44 | 91.00 × 83.00 × 54.00 | Control stand |

The imported base and stands bottom out at their floor pivots. The arm is mostly on the +X side of its local origin. The throne backrest is on +X, so the seated King faces local −X. Unreal keeps the +X length and +Z up and mirrors Blender Y. The right control's vertices match a 180° Z rotation of the left control's vertices. The imported meshes already carry that orientation.

| Runtime placement | Unreal transform in its parent space |
| --- | --- |
| Courtyard base | World (345.00, 1392.37, 0), yaw −90° |
| Hinge | Base local (−8.02, +0.03, 59.00) |
| Arm | Level at rest, swings to +60° Unreal pitch |
| Throne | Arm local (232.76, +0.10, −2.87) |
| King pelvis on throne | Seat local (−4.20, −1.20, 18.91) |
| Left stand and control | Base local (−100, −184, 0) and (−100, −184, 66) |
| Right stand and control | Base local (−100, +184, 0) and (−100, +184, 66) |

The base sits 92.37 cm behind the former launch marker so the raised throne preserves the long courtyard corridor. The King boards from the open side of the throne. C++ holds the opening flight pose on the seat, carries the pelvis with the arm, takes the King’s actual transform at release, and resumes the same animation into the tumble. The King turns toward the flight heading over the arc. The controls rock visibly around their lower bodies, while fixed query volumes handle the headbutts. The decorative meshes carry no gameplay collision. Passing guards can briefly overlap the decorative stands, as visible in the approach footage.

## Pacing

The long courtyard finale uses 2.5 seconds from a surviving touchdown to victory. The existing landing inset holds for 1.35 seconds and the royal ending beat follows it. A lethal stone impact goes straight to defeat through the existing bond damage path. The result presentation and the R shortcut use the existing state and restart flow. The dimmed round clock behind the result panel shows the time that remained on the original round clock.

Append `?SG43LegacyTimer` to the courtyard URL to compare the original 180-second route with the final rig. Restart preserves the option. The pacing change is the standalone local commit `b521ec4172e8bae24fda76e7186bd3b5bd558f5f`.

## Editor verification

The three rendered Unreal Editor runs used the real courtyard, normal Play's gameplay options, and the independently enabled Goatcatcher. A focused fixture reused the SG-41 player-input path. The right-stone run selected LEFT → CENTER → LEFT → CENTER → RIGHT via headbutts. Both levers rocked on contact as their hit regions stayed fixed. The center run interrupted finale guard pressure with a bleat. All seven rig parts resolved with their materials and rendered as visible, collision-free components.

The boarding approach reached the throne on foot at 135.32 s and aiming began at 136.48 s. The King’s pelvis stayed within the measurement precision of the throne point through aiming and the throw. The final mounted sample was 0.277 cm and 0.068° from the release frame. All lanes released from world (343.93, 1338.99, 283.43). An 80-segment sweep per lane cleared WorldStatic, WorldDynamic and PhysicsBody, using the standing capsule at the ends and the 145 cm tumble envelope through the middle. Movement input remained live throughout flight and the tracking inset cleared after the landing hold or on restart.

| Lane | Horizontal range | Airborne | Goat HP | Round result |
| --- | ---: | ---: | --- | --- |
| Center hay | 34.29 m | 3.667 s | 100 → 100 | Victory at 165.52 s |
| Right stone | 34.49 m | 3.667 s | 100 → 62 | Victory at 165.52 s |
| Left stone | 34.49 m | 3.667 s | 21 → 0 | Defeat on the touchdown tick at 163.02 s |

Each stone landing issued a single 38 HP request and one bond receipt. The lethal test staged 21 HP before flight and the transfer consumed the remaining 21 HP. Hay produced zero bond receipts. The uninterrupted legacy run landed at 163.02 s and reached victory at 180.00 s.

The R shortcut passed during boarding at 135.317 s, aiming at 136.483 s, flight at 160.633 s, and the celebration at 163.433 s. Restart restored Act I, full health, the initial aim and the selected options. The in-flight check found an active inset before restart and none afterward. The Main Menu fixture passed Play routing, the story opening, pause, replay, and the default independent Goatcatcher setting. It found all five dormant SG-44B chaos bodies and the production guard. Separate result replays verified the actual Victory and Defeat overlays, both menu buttons, and the R shortcut through Slate. Each replay made one result transition and restarted into Act I. A forced late-aim trial launched at 166.07 s, landed at 169.73 s with the full flight duration, and won at 172.23 s.

The production source at `6b54618e6ddf777c0a4045f8bddc9846b9469561` passed a fresh Unreal 5.7.4 Win64 Development Editor build in 86.30 seconds. UBT compiled the combined Unity source with `-ForceUnity -DisableAdaptiveUnity -StressTestUnity -NoArtifactReads -NoArtifactWrites` from empty project build outputs. The local raw logs and the archived verification fixture are under `Saved/SG43`.

## Rendered evidence

The 720p, 30 fps clips were recorded from the Unreal Editor viewport. The full center clip starts with the approach and includes boarding, aim, release, tumble, touchdown, celebration and the victory presentation. The stone clips show the closing aim window, flight, landing and result presentation. The clips are silent. The verification runs used the audio mixer and counted the live bond cues.

- [Complete center-hay finale](SG43_Evidence/01_Finale_Center_Hay.mp4)
- [Survivable right-stone landing](SG43_Evidence/02_Right_Stone.mp4)
- [Lethal left-stone landing](SG43_Evidence/03_Left_Stone.mp4)
- [King seated on the final rig](SG43_Evidence/04_Seated_Catapult.jpg)
- [Royal tumble and the tracking inset](SG43_Evidence/05_Royal_Tumble.jpg)
- [Victory overlay after the hay landing](SG43_Evidence/06_Victory_Result.png)
- [Defeat overlay after the lethal stone landing](SG43_Evidence/07_Defeat_Result.png)

## Landing art handoff

The fetched DevB art branch ends at the catapult delivery. All three landing centers still use the working placeholder dressing. When the explicit delivery arrives, inspect its exact commit and bring in only the hay and stone packages and their asset dependency closure. Measure bounds, floor pivots, and orientation in Unreal. Set the hay visual at `CatapultSafeLanding` and the two stone visuals at `CatapultLeftLanding` and `CatapultRightLanding`, at world Y = −2090 and X = 345, −25, and 715 respectively. Keep the existing lane anchors, aim feedback and actor used for the damage receipt. Replace the decorative rails by spawning the imported visual at its verified floor/pivot offset with collision disabled. If the delivered surfaces sit above the current landing planes, adjust the touchdown visual alignment, then repeat the endpoint and corridor sweeps and the zero, 38 and lethal damage checks.
