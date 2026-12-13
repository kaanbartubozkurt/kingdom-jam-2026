# SG-40B visual coherence and ability feedback

Baseline `54a5859`. Captured in Unreal Editor 5.7 at 1280 × 720 with the same camera transforms, input sequence and fixed 60 Hz simulation. The impact comparison triggers the existing light and physical-chain presentation hooks at fixed positions. The fire comparison stages the existing water barrel at the hazard position and lets the ordinary douse check resolve it.

| Matched Editor views | What to look for |
| --- | --- |
| [Courtyard](SG40B_Evidence/01_Courtyard.jpg) | Warm sand, muted terrain transitions, and readable characters in direct light and shade. |
| [Royal Fart](SG40B_Evidence/02_Royal_Fart.jpg) | A translucent green plume emitted below the tail, spreading rearward before fading. |
| [Air Slam descent](SG40B_Evidence/03_Air_Slam_Descent.jpg) | A tucked dive with a clear silhouette through the descent. |
| [Air Slam contact](SG40B_Evidence/04_Air_Slam_Contact.jpg) | A compressed landing pose, low dust and a spatial thump with a separate grit layer. |
| [Light and chain impacts](SG40B_Evidence/05_Light_and_Chain.jpg) | A compact flash at light contact and a larger, shorter gold accent on the chain contact. |
| [Active brazier](SG40B_Evidence/06_Brazier_Active.jpg) | A raised iron bowl with a lit bed and a paver boundary at the original hazard radius. |
| [Doused brazier](SG40B_Evidence/07_Brazier_Doused.jpg) | A wet, dark coal bed. The existing water splash and steam mark the transition. |

The courtyard palette comes from the existing sand and grass-transition material functions and a runtime light adjustment. The brazier reuses the original procedural tint material and wooden plate mesh. Its visible parts have collision disabled and the original hazard actor still supplies the gameplay position. The `L_Courtyard` map matches the baseline SHA-256 `22c426027c9586e0afe1c4ffa71fa119b9a46fa983092b6d12426bd77087d612`.

## Editor verification

Both ability inputs affected two physics bodies in the matched fixture. Both Air Slam runs logged the same initial vertical velocity of −980 cm/s and the same contact point. The polished run submitted both spatial impact layers. Royal Fart entered the existing cooldown, and its Niagara system completed about 0.53 s after activation. The staged water barrel doused the brazier in Act III in both runs.

The Editor build and `Scapegoat.Sabotage` passed, including a second douse after relighting. `Scapegoat.DynamicImpact` recorded the prop hit and guard relay in both builds, with the second guard moving 182 cm in each run. Its off-axis glancing-hit and wall-check assertions failed on both revisions.

To repeat the capture, build `KingdomJamEditor Win64 Development` and run from the project directory.

```powershell
$editor = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Resolve-Path KingdomJam.uproject).Path
$route = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG27SkipOpening?SG35AirSlam?SG35Fart?SG38'
& $editor $project $route -game -AudioMixer -d3d11 -RenderOffscreen -Windowed -ForceRes -ResX=1280 -ResY=720 -NoVSync -UseFixedTimeStep -FPS=60 -unattended -nop4 -SG40BCapture=After '-ExecCmds=Automation RunTests Scapegoat.VisualReview' '-TestExit=Automation Test Queue Empty' '-LogCmds=LogKingdomJam Verbose'
```

The raw PNGs and run logs are in `Saved/SG40B` in the review worktree. The capture fixture can also be compiled against the baseline to reproduce the first column with `-SG40BCapture=Before`.
