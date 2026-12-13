# SG-47 release integration and scope freeze

The production baseline was `81148667d9d91286c25ddd3a7fd643d7fe4164b1`. Production preserves SG-43 `2b387f0e6f5476233ad618c5fc49df85baef8477` through merge `f8437fc2157fbc11e3944bb2a64d6c61a3f726a5` and SG-46 `71f15fc70cef50b135e09429abb12b83be221b87` through merge `532dd20db1bfcc141d579b2073e54c2c9baf3c7c`. Both parents were reviewed against the baseline. `TransferKingDamage` takes the SG-46 signature goat pitch and gain, and `FinishRound` retains SG-43’s single-transition guard. The opening still adds the goat reaction on the existing bond beat. Catapult effects, King dialogue, story cameras, scene capture, music fades, and restart and menu cleanup use their existing paths.

The merged asset packages matched all 27 LFS object hashes and sizes. Unreal reopened the seven catapult meshes, seven materials, six textures, and seven non-looping, ForceInline signature SoundWaves, and resolved their referenced content dependencies. [SG-43 mesh inventory and import measurements](SG43_FINAL_COURTYARD_FINALE.md) · [SG-46 audio inventory and accepted source handling](SG46_AUDIO_INTEGRATION.md)

## Corrected catapult

The catapult chassis is at world (345.00, 1207.63, 0) with yaw +90°. Its +X arm points away from the targets at rest. The imported throne’s back faces that same end, so the seated King faces down the corridor. The hinge remains at chassis-local (−8.02, +0.03, 59.00), and the throne remains attached at arm-local (232.76, +0.10, −2.87). The King approaches around the side of the chassis, and the arm reaches +60° pitch at release.

The side stations retain the SG-43 world positions. Left stays at X = 161 and right at X = 529, both at Y = 1492.37, with the control centers at Z = 66. Their fixed headbutt query regions and separate rocker visuals keep the same directions, feedback and guard counterplay. The board and arm still drive the King’s actual release transform. Measured projection over the center stroke was 113.89 cm of downrange throne movement, with 6.84 cm of downrange King movement over the final sampled mount interval. The facing dot against the initial center heading was 1.000 at release.

The launch starts from world (346.07, 1261.01, 283.43) on all three lanes. Touchdown uses the existing floor-space aim centers and an upright capsule center at Z = 91. The result state hides the gameplay panels and countdown. The bond reaction, tracking hold, ending animation and result overlay follow the existing presentation flow.

## Focused release verification

All three lanes cleared an 80-segment sweep against WorldStatic, WorldDynamic and PhysicsBody, with the King’s standing capsule at the endpoints and a 145 cm tumble envelope through the middle. The King walked to the rig, and the sampled pelvis stayed on the authored throne point throughout the throw. The normal player camera and movement remained available through flight. The inset held through landing and cleared on completion and midflight restart.

| Lane | Horizontal range | Airborne | Goat HP | Outcome |
| --- | ---: | ---: | --- | --- |
| Center hay | 33.51 m | 3.667 s | 100 → 100 | Victory at 165.52 s |
| Right stone | 33.71 m | 3.667 s | 100 → 62 | Victory at 165.52 s |
| Left stone | 33.72 m | 3.667 s | 21 → 0 | Defeat at 163.02 s, on touchdown |

The right route used LEFT → CENTER → LEFT → CENTER → RIGHT via native headbutt input. Stone still issues exactly one 38 HP request, capped by remaining health. The surviving cases won 2.5 seconds after landing. The legacy comparison reached victory at 180.00 s. The rendered lethal replay showed the Defeat overlay and restarted through Slate. A headless lethal run recorded touchdown and defeat and ended its log during travel. The rendered replay completed the lane, damage, result, and restart assertions.

- The real-time, audio-enabled courtyard round played the opening, all five acts, the center landing and victory. The goat stayed at 87 HP across the hay touchdown. Native Air Slam submitted both impact layers, and two native Royal Fart activations submitted the two 1.080 s recordings.
- `Scapegoat.SignatureAudio` passed the 3.10 s opening bond response, canonical goat identity, both recording completions, 10 s F cooldown, guard variation and repeat gates, catcher takes, King warning priority, and audio cleanup. The dedicated catcher replay submitted a windup recording and faded it after native F cancelled the windup.
- The catapult runs submitted the accepted launch, hay and stone cues. Victory replaced the prior voice with the victory line and began its music fade. Lethal stone played the fall and bond reactions and began the defeat fade. Restart and menu paths stopped the outgoing round audio.
- The DX12 guard-impact smoke completed 99 clicks, 12 contact samples and six physical recoveries. It played the original surprise and both SG-46 alternatives on game contacts. The 1,796 non-initial frame intervals had a p95 of 11.94 ms and a maximum of 64.27 ms. The 648 ragdoll intervals had a p95 of 11.99 ms and a maximum of 18.32 ms.
- The Main Menu fixture passed Play → Result → Main Menu → Play with Goatcatcher off and on. It verified the production guard, SG30B, Comedy, SG33, Story, both abilities, five dormant SG44B chaos bodies, and Organic disabled. The finale fixture separately passed restart with an active midflight inset and from both result overlays.

The production source at `941db413dd2deab078b7475a2441349ebc47e8e9` passed a fresh Unreal 5.7.4 Win64 Development Editor build in 85.41 seconds. UBT compiled the combined project source with `-ForceUnity -DisableAdaptiveUnity -StressTestUnity -NoArtifactReads -NoArtifactWrites` from empty project build outputs. The pre-build check showed 14.12 GiB free. The local raw logs, frame timings and archived review fixtures are under `Saved/SG47`.

## Audio-enabled evidence

Each video uses viewport frames and the 48 kHz stereo mix recorded inside Unreal. The opening excerpt captures the bond beat, the comedy clip captures Air Slam and Royal Fart, and the finale shows the complete throw from the side followed by the tracking inset, current hay touchdown and victory presentation. In the actual result overlay, the surrounding gameplay panels and countdown are hidden.

- [Opening and goat bond reaction](SG47_Evidence/01_Opening.mp4)
- [Physical comedy with native ability audio](SG47_Evidence/02_Physical_Comedy.mp4)
- [Corrected side-view throw, touchdown and ending](SG47_Evidence/03_Corrected_Finale.mp4)
- [Defeat result overlay](SG47_Evidence/04_Defeat_Result.png)
- [Side view at release](SG47_Evidence/05_Release_Side.jpg)

## Final landing art pending

`origin/dev/art` still ends at `07ff46c5418253bce9a3214bd74c64b3f0ca3cda`, the delivered catapult. An explicit final hay and stone delivery is still needed. The current hay and stone dressing is used in the replays. The anchors stay at (345, −2090) for hay, (−25, −2090) for left stone, and (715, −2090) for right stone. Once the named packages are delivered, import their dependency closure, replace the decorative dressing, verify the floor pivots and touchdown plane, and repeat the three corridor and endpoint checks before approving the landing visuals.

## Human playtest

Run the following PowerShell in the production checkout. Both commands enter the same Main Menu. Choose **Play** to open the authored courtyard with SG30B, Comedy, SG33, Story, Air Slam, Royal Fart and SG44B chaos props. Organic stays disabled. The two commands select the Goatcatcher configuration for that session.

```powershell
$editor = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$project = Join-Path $PWD 'KingdomJam.uproject'

# Goatcatcher off
& $editor $project -game -AudioMixer '-ini:Game:[/Script/KingdomJam.ScapegoatMenuMode]:bEnableGoatcatcherForPlay=False'

# Goatcatcher on
& $editor $project -game -AudioMixer '-ini:Game:[/Script/KingdomJam.ScapegoatMenuMode]:bEnableGoatcatcherForPlay=True'
```

For the 180-second comparison, launch the release courtyard with the same gameplay options and add the legacy timing option. Append `?SG38` to this URL for the Goatcatcher configuration. The restart path retains the selected options.

```powershell
$legacy = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33?SG35AirSlam?SG35Fart?SG44B?SG43LegacyTimer'
& $editor $project $legacy -game -AudioMixer
```
