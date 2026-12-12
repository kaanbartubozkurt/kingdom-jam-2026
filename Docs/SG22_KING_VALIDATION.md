# SG-22 King validation

## Playtest

**Play** opens the greybox SG-21C festival with the skeletal king. **Play SG-21C** opens the same rules with the comparison king. **Play SG-21B** opens the earlier festival comparison. Restart keeps the current selection. The DevB courtyard and licensed environment paths are excluded from the playtest cook.

```powershell
& .\Saved\SG22\Package\Windows\KingdomJam.exe '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22'
```

The focused playground can also be opened with `?game=ScapegoatPlayground?SG20?SG21?SG22`. The king shares the existing contact and momentum resolver. Centered sprint knockdowns can use `PA_King` when a sweep of the wider falling body fits. Heavy animation takes over if simulation is unavailable, and a checked or glancing hit uses the controlled standing reaction. Catapult flight stays scripted and uses separate animated launch and landing reactions.

## Results

| Status | Check | Result |
| --- | --- | --- |
| PASS | Rig and animation | DevB geometry, UVs and material maps recovered. Rendered front, side and goat camera views show the skeletal king. The Unreal tests sampled walk and run, and played speech, frustration, celebration, hit, recovery and catapult actions. |
| PASS | Fixed-frame safety | `RoyalCharacter` passed at 30, 60 and 120 FPS and at an unrestricted rate. It covered standing and centered sprint impacts, glancing hits, checked wall and prop hits, active simulation beside a movable prop, both recoveries, a repeated attack, damage during ragdoll and restart during simulation. |
| PASS | Existing gameplay | `DynamicFestival` passed with SG-22 and with the SG-21C comparison. It checked the focused target, one prop interruption, one guard relay and clean restart. `FullGame` in SG-22 completed five days and checked victory at 180 seconds, the final headbutt, all landings and restart mid-flight. The SG-17 sabotage regression and the SG-21B comparison passed. |
| PASS | Local Win64 package | The launcher opened the mode selector. The packaged game passed `FullGame`, `RoyalCharacter` and `DynamicFestival`. The staged manifest contains the king assets and has zero entries for the excluded DevB courtyard and licensed environment paths. |
| PASS | Fire knockdown compatibility | The initial royal ragdoll displaced the body less than the SG-21C launch, leaving the king in the fire burst. Fire warnings now keep the original launch and play the heavy knockdown clip. The rerun matched the SG-21C comparison for all three catapult health outcomes. |
| PARTIAL | Contact fidelity | Every fixture passed the SG-21A collision-depth check. Direct art measurement sampled the rendered horn probe after the cue, when the king had already started to move. The mesh spacing varies with the frame rate and pose. |
| PARTIAL | Guard overlap | Guard encounters and relay retain their original collision. The wider entry sweep checks for nearby pawns, but a guard that reaches the already-falling king can still overlap his visual mesh. The isolated ragdoll camera fixtures keep pursuers outside the lane. |
| NOT_EXERCISED | Fully blocked recovery | Recovery around the tested geometry found a clear standing spot. A sealed space that also blocks every takeoff fallback candidate was not exercised. |
| NOT_EXERCISED | Physical catapult landing | All three scripted landings use the animated landing reaction. The run did not use a physical landing or a missing-physics-asset fault injection. |

No final test failures remained in the checks recorded above.

## Measurements

- The recovered original is a closed mesh with 1,780 vertices and 3,564 triangles. All vertices have one to four bones with normalized weights. The largest measured weight-sum error was `4.10e-8`. The rig uses centimetre export, 25 bones, one original material slot and 12 in-place clips.
- At the authored 140 cm/s walk and 300 cm/s run, stance ankle drift measured 14.91 cm/s RMS and below 0.001 cm/s RMS respectively in Blender. Idle-to-walk and walk-to-run blends use gameplay velocity to drive cadence. These are source-clip measurements on level ground.
- `GoatContact` measured the animated goat vertices against target collision. All 14 fixtures stayed at 0.00 cm of measured penetration and registered one contact cue. The standing and sprint king cases contacted at 83.3 ms with 18.66 cm and 25.96 cm of goat travel respectively. The solver logged 0.35 cm of probe clearance at horn contact.
- The first automation sample at the standing cue placed the horn probe center 11.72 cm from the nearest skinned king triangle at 30 FPS, 7.44 cm at rendered 60 FPS and 4.48 cm at 120 FPS. The collision probe radius is 3.5 cm. The samples include movement and pose changes since the contact tick.
- The centered sprint uses a 365 cm/s planar ragdoll speed cap. The wall and in-line prop fixtures shortened available runout to 62 and 23 cm respectively and stayed at or below 225 cm/s of grounded shove.
- Across the fixed-rate ragdoll tests, the pelvis stayed at or above 20.3 cm and the pelvis-to-chest distance stayed at or below 40.1 cm. Earlier congested fixtures exercised recovery relocation up to 69 cm. The isolated camera fixtures recovered in place. The visual mesh blends from the captured simulated pose over 0.23 seconds.
- In the default dynamic festival, the safe center landing kept the goat at 45 HP. The unsafe right landing transferred 38 HP once, from 45 to 7. The unsafe left landing started at 33 HP and clamped to zero with one bond event. All landed at 161.80 seconds in the fixed-60 test.

## Evidence

The saved local files are in `Saved/SG22`. `Evidence` contains front and side views, walk and run, speech, frustration and celebration, light contact, centered and reverse ragdoll, front and back recovery, wall and prop fixtures, and the catapult sequence. `Source_negY.png` and `Source_side.png` show the recovered source. The royal frame-rate logs use the `RoyalReview` prefix. `ReviewFullKing.log`, `ReviewDynamicKing.log` and `HornFitKing.log` cover the festival and contact checks. Packaged smoke and gameplay logs use `ReviewPackaged`. The Blender production and rebuilding steps are in [CharacterSource/King](../CharacterSource/King/README.md).
