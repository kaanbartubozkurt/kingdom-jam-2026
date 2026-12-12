# SCAPEGOAT character production

The SG-21 checkpoint is `d9bdc03`. It starts at SG-20 `15c4c34` and includes the seven goat assets from DevB `d10d8a6`. SG-21A branches from the reviewed SG-21 checkpoint. All animation and contact checks use the established greybox at `/Game/Scapegoat/Lvl_ScapegoatCourtyard`.

## Play the greybox

In PowerShell from the project directory, launch the editor executable in game mode. Omit `?SG21` to play the same Heavy playground with the SG-20 pawn. The SG-20 checkpoint is also available on `codex/sg-20-dynamic-interactions`.

```powershell
$project = (Resolve-Path KingdomJam.uproject).Path
$unreal = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$greybox = '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatPlayground?SG20?SG21'
& $unreal $project $greybox -game
```

WASD moves and turns the goat. Partial controller stick travel selects the walk. Hold Left Shift to sprint, Space to jump, left mouse to headbutt, Q to bleat, and R to restart.

## Reproduce the assets

The Blender 5.3 master is a single connected, closed triangle mesh with 2,063 vertices, 4,122 triangles, one UV layer and four packed 2K textures. The standalone FBX has matching counts and a 180° yaw on Blender import. Its external texture files were absent, so the script reads the packed master. The generated blend contains the 32-bone rig, editable baked actions and the packed materials. The script contains the bind landmarks, weights and pose generation.

```powershell
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$master = Join-Path ([Environment]::GetFolderPath('Desktop')) 'SCAPEGOAT_CharacterSources/Goat/Goat_Master.blend'
& $blender -b $master --python-exit-code 1 --python CharacterSource/Goat/produce_goat.py -- --out CharacterSource/Goat/Generated
```

Build `KingdomJamEditor Win64 Development` for Unreal 5.7 before generating the Animation Blueprint. The importer writes to the goat's `Rig` and `Animation` subfolders. `M_Goat_Skinned` retains DevB's texture connections and enables skeletal rendering. Export bakes centimetres into both the bind pose and the animation translation curves. The legacy import uses the Blender normals and tangents with +Y forward. The character component aligns the mesh to +X and uses bounds from the rescaled skeletal mesh.

```powershell
$engine = 'C:/Program Files/Epic Games/UE_5.7/Engine'
$project = (Resolve-Path KingdomJam.uproject).Path
$cmd = "$engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$import = (Resolve-Path CharacterSource/Goat/import_goat.py).Path
& "$engine/Build/BatchFiles/Build.bat" KingdomJamEditor Win64 Development "-Project=$project" -WaitMutex
& $cmd $project -run=pythonscript "-script=$import" -EnablePlugins=PythonScriptPlugin '-InterchangeFeatureFlags.Import.FBX=False' -unattended -nop4 -NullRHI | Out-Host
& $cmd $project -run=ScapegoatGoatAssets -unattended -nop4 -NullRHI | Out-Host
```

`ABP_Goat` blends idle, walk, run and sprint by measured planar velocity. A single presentation slot plays headbutt, jump, landing, bond damage and bleat when the existing game code accepts those events. During a headbutt, gameplay sweeps six points on the evaluated horn, brow and muzzle pose. The capsule sweeps normally, and the head probes limit movement into the nearest surface through the end of the follow-through. A confirmed contact uses the existing impact resolver once. The original SG-20 pawn retains its original immediate strike behavior.

## Validate

The Blender report in `Generated/production.json` measures the RMS ankle counter-motion error during sampled stance. It compares the exported gait motion with gameplay's 100, 500 and 760 cm/s pace for walking, running and sprinting. Transitions and turns can still produce visible drift. The jaw is a small muzzle and beard deformation because the source geometry closes the mouth.

Run the following on the greybox to exercise runtime movement, horn targeting, montage playback and single health transfer. The render flag writes front, side and gameplay camera frames to `Saved/SG21A/Animation`.

```powershell
& $cmd $project $greybox -game -RenderOffscreen -dx12 -unattended -nop4 -NoSound -SG21Capture '-ExecCmds=Automation RunTests Scapegoat.GoatCharacter' '-TestExit=Automation Test Queue Empty' | Out-Host
```

`Scapegoat.GoatIdentity` renders the DevB static mesh and the idle skeletal pose from the same camera transforms and exposure in `Saved/SG21A/Identity`. `Scapegoat.GoatContact` renders the standing and sprint fixtures in `Saved/SG21A/Contact`. Run the latter with `-UseFixedTimeStep -FPS=60` for measurements comparable to the before and after runs.
