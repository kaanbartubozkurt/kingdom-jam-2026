# SCAPEGOAT DevB handoff

The greybox is the gameplay reference for the Windows Development nightly. [The festival contract](SG_FESTIVAL_CONTRACT.md) governs Actor Tags, anchors, day activation, and Blueprint hooks. Set the DevB map’s **World Settings → GameMode Override** to its Blueprint derived from `ScapegoatFullGame`. Keep a usable Unreal **Player Start** for initial possession. The game places the possessed goat at the floor-traced `GoatStart` anchor once the round begins.

To play the reference build, keep the archived `SG13-Win64-Development/Windows` folder together and double-click `KingdomJam.exe`. It opens the full festival. The package includes the x64 Visual C++ redistributable under `Engine/Extras/Redist/en-us`.

## File ownership

These are reserved destinations for new DevB files. Keep any imported dependencies you edit under the same DevB paths.

| DevB-owned path | Contents |
|---|---|
| `Content/Scapegoat/DevB/Maps/Lvl_RoyalFestival.umap` | Final courtyard, lighting, floor, walls, gameplay anchors, and placed day groups |
| `Content/Scapegoat/DevB/Blueprints/BP_Festival_DevB.uasset` | Festival GameMode child Blueprint for DevB’s map, including the visual goat and king class selections |
| `Content/Scapegoat/DevB/Environment/**` | Courtyard meshes, textures, materials, props, and day-group Blueprints |
| `Content/Scapegoat/DevB/Characters/Goat/**` | Goat mesh, rig, animations, materials, and `BP_Goat_DevB.uasset` |
| `Content/Scapegoat/DevB/Characters/King/**` | King mesh, rig, animations, materials, and `BP_King_DevB.uasset` |
| `Content/Scapegoat/DevB/Characters/Guard/**` | Guard mesh, rig, animations, and materials for DevA to attach to the native guard |
| `Content/Scapegoat/DevB/Catapult/**` | Separate chassis, arm, lever, seat, and landing art assets for DevA to attach to the runtime pieces |

DevA owns `Source/KingdomJam/**`, `Config/**`, `KingdomJam.uproject`, `Docs/SG_FESTIVAL_CONTRACT.md`, `Content/Scapegoat/Lvl_ScapegoatCourtyard.umap`, `Content/Scapegoat/Audio/**`, and the shared `Content/ThirdPerson/**`, `Content/Characters/**`, and `Content/Input/**` prototype assets. Reference shared assets from DevB files and place edited copies under the reserved paths.

## Character replacement

Import at **1 Unreal unit = 1 cm**, with **+Z up**, **+X forward in actor space**, and **1× actor scale**. Adjust imported mesh rotation and offset on the visual component. Align the feet or hooves to the bottom of the gameplay capsule. Keep locomotion, turns, jumps, hit reactions, and celebration clips in place. Gameplay code drives movement, aiming, collision, health, and the king’s flight.

| Character | Gameplay capsule radius × half-height | Integration |
|---|---:|---|
| Goat | **35 × 90 cm** | Derive `BP_Goat_DevB` from the current `BP_ThirdPersonCharacter` so possession, Enhanced Input, camera and the native gameplay class carry through. Set the mesh and animation class in the child, then select it as **Default Pawn Class** in `BP_Festival_DevB`. Keep camera boom and capsule settings. Check the lunge and aim with the horns visible. |
| King | **37 × 89 cm** | Derive `BP_King_DevB` from `ScapegoatKing` and assign it to **King Class** in the festival GameMode child. Parent the visual mesh to `KingPresentation`. Hide the inherited `RoyalRobe`, `RoyalHead`, and `Crown` shapes when the replacement is visible. The presentation parent supplies the hit tilt and catapult tumble. |
| Guards | **34 × 88 cm** | The game spawns a native `ACharacter` with a visual armor component. Supply the guard mesh and animation assets for DevA to attach and register. Both guards use the same capsule. Provide a clear windup pose and a distinct patrol-guard variant through material or silhouette. |

Set character visual meshes and any mesh-based collision primitives to **NoCollision** and keep simulation disabled on visual hierarchies. Keep the existing capsule collision responses. A Physics Asset is optional for this handoff. If one is authored for later use, keep its bodies inactive during festival play. The impact tilt uses a visual-only component tagged `ScapegoatImpactVisual`. Use `OnHeadbuttImpact`, `OnBondRecoil`, `OnGoatBleat`, and the contract’s health hooks for presentation. Use the existing C++ guard windup state as the integration point for guard playback. Animation notifies can drive cosmetic timing.

## Catapult, props, and floor

- Deliver the **chassis, arm, seat, separate levers, and landing art** as separate assets. Anchor the chassis pivot at floor level and put the arm pivot on the hinge, with the arm extending along local **+X**. Supply the seat offset from the hinge. Greybox references are a **242 × 195 cm** base footprint, **59 cm** hinge height, **226 cm** arm length, **87 cm** seat height, and **66 cm** lever center height.
- Keep the documented **CatapultBase**, two control anchors, and three landing anchors as the gameplay source of truth. Leave **108 cm** behind the base for the boarding approach, keep the king’s capsule clear along the flight, and keep the touchdown areas open. The scripted arc rises up to **490 cm** above the straight line between seat and landing. Center hay is the safe outcome. The named side targets drive the unsafe outcomes.
- DevA will attach the art to the runtime catapult pieces. Keep decorative chassis, arm, levers, and hay **NoCollision** with simulation disabled. The game supplies **Query Only / PhysicsBody** collision for the two lever targets during aiming. Keep the levers visually distinct and readable from the goat’s approach.
- Keep a continuous **World Static** floor and boundaries that block character capsules and physics props. Keep each anchor’s vertical floor trace clear within **170 cm** above and below the anchor. Use simple collision for props that need to move. The existing crates and tables are approximately **14 kg** and **32 kg**. Author impulse-responsive props with **PhysicsBody**, **Simulate Physics**, and **Simulation Generates Hit Events**. Preserve the Actor Tag rules and keep day groups and required anchors loaded at round setup.

## Integration check

The greybox audit found the required anchors, floor and four boundaries, six crate anchors, two table anchors, and the optional placeholder origin. Unreal reflection confirmed the six Blueprint functions and four events in the contract. The packaged nightly opens the greybox. DevA will promote the final map and its GameMode Blueprint after integrating the art.

Before handing back the DevB map, walk the full play area, check the goat and guard headbutt silhouettes, observe a day group switching with a character in its way, and keep both catapult landing outcomes readable. Use the reserved paths for commits so the gameplay checkpoint and art changes can be reviewed independently.
