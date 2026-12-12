# SG-22A King polish

This branch starts at playable SG-22 checkpoint `b2edcac`. Its Win64 package is archived in `Desktop/SCAPEGOAT_Builds/SG22-Win64-Development-b2edcac/Windows`. All 56 files were verified against the playable package by SHA-256. SG-22A has its own local build in `Saved/SG22A/Package/Windows`.

## Character and animation

The DevB master, original FBX, DevB static LOD0 export and SG-22 rig each have 1,780 vertices and 3,564 triangles. The original FBX refers to external textures, so its matched comparison uses textures packed in the Blender master. The recovered normal, metallic and roughness textures matched the sampled master pixels. The two base color sources have small differences. The existing derived Unreal material still uses the DevB texture assets.

All 192 sampled frontal facial vertices already had a single full head weight. The recovered static normals and tangents differed from the master by 20.37° and 12.77° on average over 1,527 matched face corners. Transferring authored corner normals and UVs from the original FBX reduced those differences to 0.0038° and 0.0024° respectively in the Blender bind-pose comparison. The transfer matched all 10,692 corners without moving the vertices. A small shadowless fill on the king's lighting channel makes the whites of the eyes easier to read when the greybox sun casts a hard brow shadow.

The 25-bone armature and weights are intact. Idle, walk, run, speech and celebration were polished on that armature. The seven other clips and their exports are carried forward. The adjusted walk plants the feet within reach of the leg chain. The polished walk reduced Blender stance ankle drift from 14.91 to less than 0.001 cm/s RMS at the authored 140 cm/s. Run stayed below 0.001 cm/s RMS at 300 cm/s. These are source-clip measurements on level ground. Unreal matches animation cadence to the blended stride length and current movement speed.

## Contact and ragdoll

At 60 FPS the same standing, sprint-front and sprint-back fixtures changed from 3.94, 3.07 and 7.81 cm of sphere-to-art clearance to 0.32, 0.32 and 0.40 cm. The test samples the selected probe and posed triangles synchronously before the impact resolver changes the king's pose or velocity. The standing collision stays in use for locomotion, cover checks and glancing hits. The 14-fixture goat regression retains its original collision-depth threshold. The two near-wall fixtures measured 0.00 cm against collision. The open sprint king fixture measured 5.15 cm against the standing capsule, which extends beyond the posed mesh in that direction.

For a pursuer approaching the simulated king, the stopping point follows the fallen body. The 60 FPS fixture travelled 91.8 cm and stayed at least 167.2 cm from the body segment. A low overhead fixture blocked standing clearance at both the body and takeoff area. Recovery left the capsule in place and query-only until the fixture was removed. Removing the Physics Asset before a centered sprint used the existing animated knockdown and restored walking afterward. Strong knockback values and the fire-warning launch are unchanged.

## Validation

- **PASS** for the royal safety fixtures at 30, 60 and 120 FPS and at an unrestricted rate. The Win64 package reproduced the rendered impact-tick distances and the blocked-recovery and missing-Physics-Asset behavior at 60 FPS.
- **PASS** for all 14 goat contact fixtures, dynamic guard pursuit and relay, and the SG-17 sabotage regression. The original source assets, goat production, maps, menu and all 27 audio packages are unchanged. The new package's manifest contains the same 27 audio assets as the archived package and excludes the unfinished courtyard and licensed environment paths.
- **PASS** for `FullGame` in the packaged Win64 build. All five days, victory at 180 seconds, restart mid-flight, and all three landing outcomes passed. The catapult finished at 45, 7 and 0 HP in the center, right and left runs respectively, matching the archived SG-22 package. An earlier packaged test sent its second press while the driver was still advancing toward the retracting right lever. The test now waits for the intended lever and holds its approach during cooldown. The game controls and catapult logic are unchanged.
- Heavy brows can still shade or obscure the eyes from some viewing angles. The mesh weights and facial geometry remain as authored.

## Evidence

Matched source and animation renders are under `Saved/SG22A/Evidence`. `Unreal-Before` and `Unreal-After` contain the same greybox cameras and the standing, sprint-front and sprint-back impact frames. Exact movement and recovery assertions are in the `SG22AFinal` logs in `Saved/SG22`. The packaged full run is in `Saved/SG22A/PackagedFestivalCheckpoint.log`. `IdentityMetrics.json`, `IdentityPolishedMetrics.json` and the Blender export report record the source and gait measurements. The [production instructions](../CharacterSource/King/README.md) include the incremental import workflow.
