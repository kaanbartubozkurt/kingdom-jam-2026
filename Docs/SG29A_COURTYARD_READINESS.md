# SG-29A courtyard readiness

The real courtyard is blocked by six missing Cosmos packages and incomplete gameplay bindings. The integration branch starts from gameplay `55125d5914abec520a25d19e94f9db3a8c85ac61` and carries the exact content delta from `c725e88923c760ed3b079b356c2406760e87fa7e`, fetched from `origin/dev/art` and applied as `5e30c48`.

## Checkpoint and dependencies

The DevB delta changes `Content/Scapegoat/Maps/L_Courtyard.umap` and adds three landscape layer-info packages plus seven static meshes, seven material instances and 28 textures. The art covers the castle gate, spectator grandstand, tournament fence, festival tent, royal viewing box, merchant tent and throne. The map uses all seven meshes. The material instances share `/InterchangeAssets/Materials/FBXLegacyPhongSurfaceMaterial`, available in the installed UE 5.7 Interchange Assets plugin.

The map directly imports the following six missing packages. They are absent from both local checkouts, and Git ignores `Content/StylizedProvencal/`.

```text
/Game/StylizedProvencal/Materials/Landscape/MI_Landscape
/Game/StylizedProvencal/Materials/Landscape/ML_Flowers_Full
/Game/StylizedProvencal/Materials/Landscape/ML_Flowers_Light
/Game/StylizedProvencal/Materials/Landscape/ML_Grass
/Game/StylizedProvencal/Meshes/SM_Castle_Wall
/Game/StylizedProvencal/Meshes/SM_WoodenBeam_04
```

All 48 tracked courtyard packages match the LFS SHA-256 digests in the checkpoint. The audit read package import, soft-reference and export tables and serialized actor properties directly from disk. It followed the available project dependencies, including the seven art sets and five landscape layer-info assets. The six absent files prevent inspection of their transitive references. Keep the approved Cosmos installation local and verify its parent materials, textures and other transitive references before launch. The DevB map was neither loaded nor saved in Unreal.

## Missing-anchor checklist

| Contract | Checkpoint evidence and work before launch |
|---|---|
| Floor and permanent boundaries | The map contains a Landscape, six landscape collision component exports and a template floor actor. Neither floor actor has `CourtyardFloor`. The 40 placed castle-wall actors reference the missing wall mesh, and no actor has `CourtyardBoundary`. Tag the intended floor and permanent blockers. Check continuous World Static support, Pawn and PhysicsBody collision, and clear ±170 cm floor traces at the anchors. |
| Starts and encounter anchors | One `PlayerStart` exists. The launch URL supplies the festival GameMode. Add one ground-level actor for each of `GoatStart`, `KingStart`, `GuardStation`, `FireStation`, `PatrolStart` and `PatrolTurn`. Confirm initial possession and floor clearance 174 cm toward −X from `GuardStation`. |
| Day groups | `Day01` tags two festival tents and two merchant tents. Add the `Day02`–`Day05` groups and validate attachment tags and activation footprints. Use the contract tag `Persistent` for permanent scenery when tagging it explicitly. There are 74 placements tagged `Persistence`, which the game treats as unmanaged. |
| Story stage | `ScapegoatStoryStage` is absent. Place a stage on traced floor with about 4 m behind it for the camera and 2 m across for the cast, or verify the `GoatStart`-relative fallback in both the opening and all endings. |
| Navigation and capsule clearance | Navigation is disabled in the map settings, and there is no authored nav bounds volume or Recast mesh. The current guards and king steer directly. Walk the spawn, duel, fire, patrol and finale lanes with the production goat (37 × 50 cm), king (40 × 89 cm) and guard (40 × 91 cm) capsule radius × half-height. Check Player Start separately for the pawn before presentation loads. Check slopes, steps, overhead clearance and space for knockdown recovery. |
| Physics props | No `PracticeCrate` or `PracticeTable` anchors or authored simulating props were found. Choose clear positions for optional practice props or author movable meshes with simple collision, PhysicsBody, simulation and hit events. Check the production runtime props around `GoatStart` (toast), `GuardStation` (cover) and `FireStation` (water and crates) against art and day actors. |
| Catapult | Add `CatapultBase`, `CatapultLeftControl`, `CatapultRightControl`, `CatapultLeftLanding`, `CatapultSafeLanding` and `CatapultRightLanding`. Allow a 242 × 195 cm base footprint and 108 cm for boarding away from the safe landing. Check access to both controls, the king capsule along all three arcs (up to 490 cm above the seat-to-landing line), and the three touchdown areas. |

See the [festival contract](SG_FESTIVAL_CONTRACT.md) and [DevB handoff](SG13_DEVB_HANDOFF.md) for placement and collision details. Keep placement changes on the integration branch and preserve the original art transforms.

## Launch routes

Main Menu → Play still opens the production greybox. The real courtyard production route is opt-in and uses the same native festival GameMode, character presentation, audio, HUD and story. The route and selected variant persist on restart. The DevB map uses its authored day groups.

```text
Greybox  /Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22?SG27Story
DevB     /Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story
```

Use the DevB URL after the dependency and contract checks pass. Both URLs accept `?SG28Comedy` or `?SG28Organic` independently. Pass the chosen URL to `UnrealEditor.exe` after the project file and append `-game`.
