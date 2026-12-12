# SG-23 Guard production

The starting gameplay commit is `c6465a9` (SG-22A). DevB’s guard and spear checkpoint on `origin/dev/art` is `31a163f55eb56d0f6e80b800cce5e11465bc33d3` (DevB: Deliver royal guard and spear assets). All 14 original Unreal packages were copied from that commit and checked against its Git LFS SHA-256 values.

| Asset | Unreal package |
| --- | --- |
| Guard mesh | `/Game/Scapegoat/Art/Characters/Guardian/Meshes/SM_Guard` |
| Guard material | `/Game/Scapegoat/Art/Characters/Guardian/Materials/M_Guardian` |
| Spear mesh | `/Game/Scapegoat/Art/Characters/GuardSpear/Meshes/SM_GuardSpear` |
| Spear material | `/Game/Scapegoat/Art/Characters/GuardSpear/Materials/M_GuardSpear` |
| Game rig and grip socket | `/Game/Scapegoat/Art/Characters/Guardian/Rig/SK_Guard` |
| Animation Blueprint | `/Game/Scapegoat/Art/Characters/Guardian/Animation/ABP_Guard` |

Both masters and both FBXs were inspected in `Desktop/SCAPEGOAT_CharacterSources/Guard`. The masters contain the four packed texture maps for each mesh. The FBXs point to external texture files. The guard master and FBX each contain 1,915 vertices and 3,838 triangles. The spear master and FBX each contain 346 vertices and 688 triangles. The derived guard material enables skeletal mesh usage and shares DevB’s original texture assets.

`Generated/Guard_Rig.blend` contains the editable 23-bone armature, skin weights, and nine actions. SG-26A adds a right finger curl and a shaft direction marker. The source boot-to-helmet height is 210 cm. In the greybox the mesh is 181 cm tall, with a 40 cm capsule radius and 91 cm half height. The spear keeps its authored 280 cm length. The commandlet aligns the right-hand `SpearGrip` socket from the grip and shaft markers.

## Rebuild on Windows

Run from the Unreal project directory with a compiled Development Editor, UE 5.7, Blender 5.3, and the original packages materialized by Git LFS. The Blender step is optional when using the checked-in FBXs.

```powershell
$ue = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$project = (Resolve-Path KingdomJam.uproject).Path
$import = (Resolve-Path CharacterSource/Guard/import_guard.py).Path.Replace('\','/')

& $blender --background --disable-autoexec --python-exit-code 1 --python CharacterSource/Guard/produce_guard.py -- --master '../SCAPEGOAT_CharacterSources/Guard/Guard_Master.blend' --out CharacterSource/Guard/Generated
& $ue $project -run=pythonscript "-script=$import" -EnablePlugins=PythonScriptPlugin -NullRHI -unattended -nop4 -stdout
& $ue $project -run=ScapegoatGuardAssets -NullRHI -unattended -nop4 -stdout
```

The importer updates the derived Unreal mesh and sequences. The commandlet creates the locomotion blend space, `ABP_Guard`, and `PA_Guard` on first import. It refreshes the action mappings and hand socket on subsequent runs.

For the SG-26A grip on a checkout with the existing animation graph and Physics Asset, add `-GuardMeshOnly` to the final command to update the mesh socket and retain the existing graph and Physics Asset.
