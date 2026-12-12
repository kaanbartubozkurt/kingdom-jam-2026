# SG-34A physical prop integration

Production baseline is 4e8a0dd. The nine prop families came from DevB's 8a19c1f on dev/art. The integration uses the existing runtime spawn points. L_Courtyard still matches the production Git LFS SHA-256 22c426027c9586e0afe1c4ffa71fa119b9a46fa983092b6d12426bd77087d612.

## Gameplay to asset mapping

Package paths below are relative to /Game/Scapegoat/Art/Environment/.

| Gameplay prop | Static mesh package |
| --- | --- |
| Ordinary barrel in the physical playground | WoodenBarrel/SM_WoodenBarrel |
| Courtyard practice crates and SG-30B opening, fire-side and Act IV relays. Also used for the playground crates and the movable greybox Day 2 crate. | WoodenCrate/SM_WoodenCrate |
| Royal toast table, duel cover, courtyard practice table and playground tables | WoodenTable/SM_WoodenTable |
| One chair next to the royal toast table | WoodenChair/SM_WoodenChair |
| Primary and reserve dousing barrels, with blue staves, water-drop markings and a disc that uses the existing reserve, ready and spent tints | WaterBarrel/SM_WaterBarrel |
| Two existing royal toast goblet bodies | WoodenMug/SM_WoodenMug |
| Two loose plates on the royal toast table | WoodenPlate/SM_WoodenPlate |
| One loaf on the royal toast table | bread/SM_Bread |
| One roast on the royal toast table | RoastedChicken/SM_RoastedChicken |

The basic shape remains the simulated root on each existing prop. The fitted child uses the authored material slot. Its collision, overlaps and navigation contribution are disabled. The fit compensates for the imported floor pivot in body space. The SG-30B positions, body pivots, collision shapes, mass overrides, inertia and hit registration still originate from the same spawn and physics setup. The lower volume of each table still blocks as part of the existing box collider, including the space between the visible legs.

The toast adds five bodies across the chair and tabletop. The arrangement leaves the four tabletop items on separate footprints. Their 1.25–9 kg bodies use the existing sleep, hit and restart paths. They are registered in the same displacement check as the table and mugs, with the original 52 cm threshold.

## Asset audit

All 58 incoming paths matched the checkpoint's Git LFS pointers, SHA-256 payload hashes and byte counts. UE 5.7 loaded the nine static meshes, their material instances and the referenced textures. Each mesh resolves its own Material_001, which uses the Interchange FBX legacy Phong parent and its local Image_0, Image_2 and roughness textures. The metallic packages and the four alternate crate textures are retained from the delivery.

## Editor screenshots

The paired captures use the same camera placement in standalone UE 5.7 Editor. The first four are in the real courtyard during Act I. The ordinary barrel is in the physical playground.

| View | 4e8a0dd | SG-34A |
| --- | --- | --- |
| Royal toast | [Before](SG34A_Evidence/Before/Banquet.png) | [After](SG34A_Evidence/After/Banquet.png) |
| Opening relay | [Before](SG34A_Evidence/Before/OpeningRelay.png) | [After](SG34A_Evidence/After/OpeningRelay.png) |
| Duel cover | [Before](SG34A_Evidence/Before/DuelCover.png) | [After](SG34A_Evidence/After/DuelCover.png) |
| Water barrels | [Before](SG34A_Evidence/Before/WaterBarrels.png) | [After](SG34A_Evidence/After/WaterBarrels.png) |
| Ordinary barrel | [Before](SG34A_Evidence/Before/OrdinaryBarrel.png) | [After](SG34A_Evidence/After/OrdinaryBarrel.png) |

## Editor validation

| Check | Result |
| --- | --- |
| Fit and contact | The rendered props sit on their support surfaces. The focused fixture checked the art bounds against the gameplay shapes, physics root, CCD, hit registration and absence of collision on visual children. |
| Intentional crate relays | Opening, fire-side and Act IV produced downstream contacts of about 1,398, 1,374 and 801 cm/s. |
| Duel cover | A standing headbutt moved the table 1.60 m. The guard strike resolved as blocked by physical cover at 24.20 s. |
| Dousing | The primary barrel doused the brazier at 55.65–55.67 s. The reserve doused it at 90.57 s after the Act IV rekindle. |
| Royal toast | A real headbutt displaced four of the five added props by more than 52 cm and triggered toast sabotage. The arrangement settled without spoiling the toast by itself. |
| Restart and cleanup | Restart returned to Act I with a fresh toast and fire state, removed the previous prop components from physics and restored the starting arrangement. The SG-30B fixture also passed the stock layout and the combined Organic and Comedy route. |
| Compatibility | The greybox sabotage fixture passed. The full courtyard fixture passed the safe and unsafe landings, defeat and mid-flight restart. |

Build, asset audit, render and gameplay logs are in the integration checkout under Saved/SG34A. The SG-30B and full-courtyard input fixtures came from the SG-32 validation run.

## SG-33 source ownership

SG-34A's shared source edits are in SpawnArena's practice prop placement and SpawnSabotageProps. The art lookup, fit and water disc live in ScapegoatPropArt. SG-33 owns UpdateSabotage, festival rules, AI and impact handling. The two shared files merged cleanly in a three-way check against SG-33 at 8f67480.
