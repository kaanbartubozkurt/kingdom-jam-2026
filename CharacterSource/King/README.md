# SG-22 King production

This rig uses DevB checkpoint `300a4f00beae998c50ecbd2be0004c3f033e072a`. The local character branch applies that checkpoint to SG-21C `52c0d1d`. The supplied Desktop character sources contained the goat master and FBX. The king geometry came from `SM_King` LOD0 in Unreal. Its material supplied the base color, normal, roughness, and metallic maps. The recovered files are in `Recovered/`. The source mesh, material, and textures in Unreal remain byte-for-byte identical to DevB's checkpoint.

Open `Generated/King_Rig.blend` for the editable armature, skin weights, packed textures, and twelve actions. The source and skinned bind mesh have 1,780 vertices and 3,564 triangles. The armature has 25 bones, including belly and cape chains. The action root stays in place. `Generated/production.json` records the weight and clip checks. Unreal uses a copy of the original material with skeletal mesh usage enabled and references the original texture assets.

## Rebuild on Windows

Run from the Unreal project directory with a compiled Development Editor, UE 5.7, Blender 5.3, and the original King `.uasset` files materialized by Git LFS. The recovery step is optional when using the checked-in export.

```powershell
$ue = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$project = (Resolve-Path KingdomJam.uproject).Path
$recover = (Resolve-Path CharacterSource/King/recover_king.py).Path.Replace('\','/')
$import = (Resolve-Path CharacterSource/King/import_king.py).Path.Replace('\','/')

& $ue $project -run=pythonscript "-script=$recover" -EnablePlugins=PythonScriptPlugin -NullRHI -unattended -nop4 -stdout -FullStdOutLogOutput
& $blender --background --python-exit-code 1 --python CharacterSource/King/produce_king.py -- --source CharacterSource/King/Recovered --out CharacterSource/King/Generated
& $ue $project -run=pythonscript "-script=$import" -EnablePlugins=PythonScriptPlugin -NullRHI -unattended -nop4 -stdout -FullStdOutLogOutput
& $ue $project -run=ScapegoatKingAssets -NullRHI -unattended -nop4 -stdout -FullStdOutLogOutput
```

The import updates the derived `Rig` and `Animation` assets. The asset commandlet creates the blend space, `ABP_King`, and `PA_King` on a clean import and reuses their existing authored graphs and bodies on subsequent imports. To regenerate those three assets from their C++ definitions, remove only those three derived assets in the Unreal Content Browser before running the commandlet. See [the validation record](../../Docs/SG22_KING_VALIDATION.md) for playable modes and test coverage.

## Reproduce the SG-22A polish

Run the polish on the existing SG-22 armature. It transfers source corner normals and UVs from DevB's `SM_King.fbx`, keeps the existing material maps, and rewrites five actions in the editable rig. The other seven actions and exports stay in place. The original FBX references external textures. Its geometry and corner data are sufficient for the transfer.

```powershell
$original = (Resolve-Path '../SCAPEGOAT_CharacterSources/King/SM_King.fbx').Path
$rig = (Resolve-Path 'CharacterSource/King/Generated/King_Rig.blend').Path
& $blender --background --disable-autoexec --python-exit-code 1 --python CharacterSource/King/polish_king.py -- --original-fbx $original --rig $rig --out CharacterSource/King/Generated
& $ue $project -run=pythonscript "-script=$import" -SG22APolish -EnablePlugins=PythonScriptPlugin -NullRHI -unattended -nop4 -stdout -FullStdOutLogOutput
& $ue $project -run=ScapegoatKingAssets -RoyalMeshOnly -NullRHI -unattended -nop4 -stdout -FullStdOutLogOutput
```
