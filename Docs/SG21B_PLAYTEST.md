# SCAPEGOAT SG-21B playtest

Open `SG21B-Win64-Development/Windows/KingdomJam.exe` from the Desktop's `SCAPEGOAT_Builds` folder. Keep the entire `Windows` folder together. The x64 Visual C++ prerequisite installer is included under `Engine/Extras/Redist/en-us`.

## Manual checks

1. Open **Controls**, use **Back** or **Esc**, then choose **Play**. The round clock starts near **3:00**, at Day 1, with the skeletal goat at full health.
2. During the 20-second Opening Ceremony, use **WASD**, hold **Left Shift**, and aim with the mouse. Use **Left Mouse** on the toast props and **Q** to bleat. The premise and prompts advance while you play.
3. Use **Esc** during a warning. Confirm that the countdown and action freeze, then choose **Resume**. Confirm that looking, walking, sprinting, and headbutting respond after resuming. Try **Restart** and then **Main Menu** from pause. Play again and confirm that the ceremony, clock, and health reset.
4. In the duel, interrupt a winding guard with a headbutt or a nearby bleat. Try moving cover into his path. On Day 3, send a blue water barrel into the brazier. In Royal Chaos, check that the HUD names both fire and guards when they wind up together.
5. Let some damage transfer. Watch the health bar and bond effect. Stop moving at bruised and exhausted health to see the goat's quicker idle breathing. Sprint and headbutt again to compare control with full health.
6. On Day 5, use the catapult levers to select the center hay. Follow the king's flight and survive until the timer ends for **Victory**. In another round, allow repeated attacks and an unsafe landing to reach **Defeat**. Check **Restart** and **Main Menu** from the results, then try **Quit** on the main menu.

## Festival integration audit

| Checkpoint | Active when you choose Play |
|---|---|
| SG-17 festival sabotage | Scatterable royal toast, tactical bleat, physical strike cover, water barrels and brazier dousing, overlapping Royal Chaos warnings, and the three-position catapult with a safe center landing. The greybox uses the existing festival momentum and prop-chain tuning. |
| SG-20 dynamic interactions | The Heavy playground owns focus brackets and target selection, braced and downed reactions, the guard relay, and its pursuit and cover fixture. The full festival keeps its established guard and impact rules. |
| SG-21 and SG-21A goat | Play enables the actual skeletal goat, its original face and textures, gait and action animations, and the evaluated horn, brow and muzzle contact probes. The guard relay's sweep sampling fix is available in the SG-20 comparison. SG-21B uses the festival health condition for idle breathing. |

The five days run at 0–20, 20–55, 55–90, 90–135, and 135–180 seconds of unpaused game time. The [festival integration contract](SG_FESTIVAL_CONTRACT.md) still applies to authored maps. The internal package uses the gameplay greybox with placeholder king and guards. DevB's `/Game/Scapegoat/Maps/L_Courtyard` references the licensed `/Game/StylizedProvencal` assets, which are absent from this checkout. The DevB courtyard and those references are outside the packaged playtest scope.

## Comparison launches

From the packaged `Windows` folder, run one build at a time in PowerShell.

```powershell
$arena = '/Game/Scapegoat/Lvl_ScapegoatCourtyard'
& .\KingdomJam.exe "${arena}?game=ScapegoatFull"
& .\KingdomJam.exe "${arena}?game=ScapegoatFull?SG21"
& .\KingdomJam.exe "${arena}?game=ScapegoatFull?SG17ClassicFestival"
& .\KingdomJam.exe "${arena}?game=ScapegoatPlayground?SG20?SG21"
```

In order, these open the SG-17-style festival with the comparison pawn, the same festival with the SG-21A goat and prototype HUD, the festival with SG-17 sabotage disabled, and the SG-20 Heavy playground with the SG-21A goat. Remove `?SG21` from the playground URL for its comparison pawn. Other previous launch modes remain available through `ScapegoatCourtyard`, `Scapegoat` on `/Game/ThirdPerson/Lvl_ThirdPerson`, and the playground's `?Impact=Classic`, `?Impact=Heavy` and `?Impact=Arcade` options.

## Internal package

The Win64 Development cook targets the Scapegoat greybox and legacy Third Person comparison map. The original audio and goat directory are always cooked. The exclusions for `/Game/Scapegoat/Maps`, `/Game/Scapegoat/DevB`, and `/Game/StylizedProvencal` are scoped to this package's cooker invocation.

```powershell
$uat = 'C:/Program Files/Epic Games/UE_5.7/Engine/Build/BatchFiles/RunUAT.bat'
$project = Join-Path $PWD 'KingdomJam.uproject'
$archive = Join-Path ([Environment]::GetFolderPath('Desktop')) 'SCAPEGOAT_Builds/SG21B-Win64-Development'
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook `
  '-map=/Game/Scapegoat/Lvl_ScapegoatCourtyard+/Game/ThirdPerson/Lvl_ThirdPerson' `
  '-AdditionalCookerOptions=-NeverCookDir=/Game/Scapegoat/Maps+/Game/Scapegoat/DevB+/Game/StylizedProvencal' `
  -stage -pak -iostore -package -archive "-archivedirectory=$archive" -prereqs
```

## Verification

The Win64 Development package was launched with DX12 on the build machine. Live checks covered menu navigation, the campaign opening, pause with a stationary clock, restored input on Resume, restart from pause and results, return to Main Menu, and Quit. The defeat screen was observed at normal starting health. The rendered victory smoke test used temporary Development console settings for extra health and a faster clock. The regular full-round automation verified victory and defeat with the existing gameplay rules.

The packaged executable passed `Scapegoat.FullGame`, `Scapegoat.Festival`, `Scapegoat.Sabotage`, `Scapegoat.DynamicImpact`, `Scapegoat.GoatCharacter`, and the rendered `Scapegoat.GoatContact` fixtures. All fourteen rendered contact cases recorded one hit cue and zero measured mesh penetration. The staging manifest contains all 27 existing audio packages and the skeletal goat assets. The three excluded content paths are absent from the manifest.
