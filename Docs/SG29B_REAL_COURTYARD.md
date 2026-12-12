# SG-29B real courtyard

The integration starts at `887243a` on `codex/sg-28f-consolidated-production`. DevB's exact `origin/dev/art` checkpoint is `7b204ce6c47e0b7234b0022d2a58ec76e417a881`. Commit `5216713` retains DevB's exact incoming `L_Courtyard` package and its courtyard art. This checkpoint adds the playable layout to that copy of the map.

## Dependency and source audit

The incoming delta contains 96 paths. The 92 added or modified LFS objects total 50,211,076 bytes and passed exact size and SHA-256 verification. Four obsolete layer-info packages were deleted. The incoming map SHA-256 is `a52f09d2399be06007615e717152ac33d9477a67a9c1eba8eb6e8263d1281980`. The authored map SHA-256 is `8e70bead76e9eaa7b31c8616930115a61fd2df2eb52b919b905ab14c28860b6c`.

The Unreal 5.7 Asset Registry scan followed hard and soft package edges from `L_Courtyard`. The incoming graph resolved 113 asset packages including the map. The final graph resolved 114, including the Engine cube used for collision backing. Both scans found zero missing packages. The two Interchange Assets dependencies are `FBXLegacyPhongSurfaceMaterial` and `MF_PhongToMetalRoughness`. The saved map loaded with the CozyNature landscape material and its sand layer, landscape grass type, two grass meshes and two flower meshes.

| Previously missing Cosmos package | Courtyard replacement |
|---|---|
| `StylizedProvencal/Materials/Landscape/MI_Landscape` | `CozyNature/Materials/Terrain/M_Landscape` |
| `StylizedProvencal/Materials/Landscape/ML_Flowers_Full` | CozyNature landscape grass type and its flower meshes |
| `StylizedProvencal/Materials/Landscape/ML_Flowers_Light` | CozyNature landscape grass type and its flower meshes |
| `StylizedProvencal/Materials/Landscape/ML_Grass` | CozyNature grass material function and landscape grass type |
| `StylizedProvencal/Meshes/SM_Castle_Wall` | DevB's `Scapegoat/Art/Environment/CastleWall/SM_CastleWall` |
| `StylizedProvencal/Meshes/SM_WoodenBeam_04` | Removed from the map |

All six prior package paths are absent from the hard and soft dependency closure. The Cosmos exclusion still applies. The branch carries the **24 CozyNature packages the courtyard uses**. The other 58 incoming CozyNature packages, including the demo and showcase maps, stay outside the project's Content directory and Git history on this branch.

The supplied packages match **Cozy Nature – Foliage Pack** by **ATRV Studio**. Fab's official listing metadata reports the Standard license in the Personal and Professional tiers. The configured GitHub project is private, and DevB supplied the packages as a project collaborator. The handoff contains the imported assets and author confirmation of the pack. A separate Fab acquisition receipt was unavailable for this audit. Fab allows source sharing with collaborators working on the same project and limits standalone redistribution. Public source redistribution requires separate permission. [Fab listing](https://www.fab.com/listings/d6f25a58-a0ed-4491-be48-e764cb26cef6) · [Official listing metadata](https://www.fab.com/i/listings/d6f25a58-a0ed-4491-be48-e764cb26cef6) · [Fab license terms](https://www.fab.com/eula)

## Arena and placement

The Landscape covers **93 × 124 m** and supplies all 12 landscape collision components. The central ring measures about **15.76 × 47.96 m** inside the fence backing. The castle perimeter is about **31.05 × 61.25 m** inside its backing. Ground sampled across the central gameplay area was flat at **Z = 0 cm**. The active stations and temporary props occupy the center of the ring.

Unreal verified 115 original actor transforms. PlayerStart moved to the GoatStart lane. The original template floor is hidden with its collision disabled, leaving the Landscape as the playable floor. The 26 castle-wall pieces and 62 fence pieces retain their placements. Four concealed wall colliders support the perimeter, and five support the fence runs while keeping the west opening. The authored floor and permanent blockers use `CourtyardFloor`, `CourtyardBoundary` and `Persistent` as applicable. Day groups activate two tents on Day 1, one merchant tent on each of Days 2 and 3, and one grandstand section on each of Days 4 and 5.

### Anchors

World coordinates are in centimetres. The authored target points are on the traced Landscape.

| Anchor | X | Y | Z | Yaw |
|---|---:|---:|---:|---:|
| `GoatStart` | -150 | -920 | 0 | 90° |
| `KingStart` | 110 | -340 | 0 | -90° |
| `GuardStation` | 410 | 20 | 0 | 0° |
| `FireStation` | 250 | 710 | 0 | 0° |
| `PatrolStart` | 700 | 1070 | 0 | 0° |
| `PatrolTurn` | 700 | -430 | 0 | 0° |
| `CatapultBase` | 345 | 1300 | 0 | 0° |
| `CatapultLeftControl` | 90 | 1160 | 0 | 0° |
| `CatapultRightControl` | 620 | 1160 | 0 | 0° |
| `CatapultLeftLanding` | 15 | 1900 | 0 | 0° |
| `CatapultSafeLanding` | 350 | 1840 | 0 | 0° |
| `CatapultRightLanding` | 715 | 1900 | 0 | 0° |
| `ScapegoatStoryStage` | 100 | -1210 | 0 | 90° |
| `PracticeCrate_Lead` | -440 | -980 | 0 | 0° |
| `PracticeCrate_Relay` | -440 | -810 | 0 | 0° |
| `PracticeCrate_Spare` | -380 | -280 | 0 | 0° |
| `PracticeTable_Sideline` | -435 | 240 | 0 | 0° |

The primary guard post is **(236, 20, 0)** at floor level. Three starter crate anchors and one table sit on the side of the main approach. The native festival still spawns the toast, cover, water barrels and catapult. The camera stage uses the existing story system.

### Direct traversal

Distances are center to center. Editor capsule sweeps found the following static routes clear, and floor traces sampled them at intervals of at most 1.2 m.

| Route | Distance |
|---|---:|
| GoatStart → GuardStation | 10.94 m |
| KingStart → GuardStation | 4.69 m |
| GuardStation → FireStation | 7.08 m |
| FireStation → PatrolStart | 5.76 m |
| PatrolStart → PatrolTurn | 15.00 m |
| FireStation → CatapultLeftControl | 4.78 m |
| PatrolStart → CatapultRightControl | 1.20 m |
| CatapultLeftControl → CatapultRightControl | 5.30 m |
| CatapultBase → CatapultSafeLanding | 5.40 m |

## Editor validation

- The audio-enabled full fixture ran both rounds through all five acts at **0, 20, 55, 90 and 135 s**. It checked the authored day groups, normal movement to the catapult controls, aim changes, landing and the result.
- Both landings resolved at **161.80 s**. The center hay landing caused **0 HP** damage. The right stone landing caused **38 HP** damage exactly once and left the goat at **7 HP**. Both rounds reached victory at **180 s**, and restart restored **100 HP**, Act I and the initial catapult state.
- Goat, king and guard spawn probes found floor support and capsule clearance. Runtime king-sized capsule sweeps hit the outer boundary in four directions. A separate runtime physics sweep confirmed that all nine wall and fence backing colliders block a 22 cm PhysicsBody sphere.
- The Comedy and Organic routes each opened and restarted into the real courtyard with their original option. The rendered D3D11 session played the 11 s story opening, completed the safe finale and captured the evidence below.
- The scenario fixture used controlled positioning to stage repeatable demonstration interruptions. Catapult control access and the finale used normal movement. The temporary test source lives with the local Editor logs in `Saved/SG29B/`.

[Top-down courtyard](SG29B_Evidence/01-courtyard-top-down.png) · [Ground-level opening](SG29B_Evidence/02-goat-level.png) · [Ground-level Trial by Fire](SG29B_Evidence/04-trial-by-fire.png) · [Ground-level catapult](SG29B_Evidence/05-catapult.png)

## Review route and remaining level-design issues

Open the project with this map URL and append `-game` to the Unreal Editor invocation.

```text
/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story
```

Append `?SG28Comedy` or `?SG28Organic` for the independent experiments. The main menu's existing production route continues to open the greybox. SG-28F gameplay code, audio and Niagara assets are identical to the production checkpoint.

The ring extends beyond the concentrated stations, leaving visible empty space at its near and far ends. The placeholder catapult and blocks still depend on HUD labels to communicate their purpose at goat height. These remain level-design and readability items for playtest and the separate art pass.
