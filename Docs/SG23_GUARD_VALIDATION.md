# SG-23 Guard and detachable spear

The default **Play** mode runs the SG-22A greybox with both guards replaced by DevB’s skinned character. The player still controls the goat. The festival comparison buttons keep their existing guard presentations. The [production record](../CharacterSource/Guard/README.md) lists the exact asset paths and DevB checkpoint.

The guards use idle, walk and run from movement speed. The attack follows the existing festival telegraph and strike events. Range, line of sight, interruptions, cooldown and damage stay with the festival rules. The gold warning and HUD cues still use the same gameplay state.

Each guard owns one spear component. Open heavy hits release it from the right hand with capped linear and angular impulses. It collides only with static world geometry while loose and reconnects to the same socket during recovery. Restart destroys the old guard and spear together.

Light hits use the animated flinch. Open heavy hits can simulate the pelvis, chest and head while the limbs follow the knockdown animation. Narrow impacts use the animated fall. A guard sent into a relay lane carries the established capsule launch into the second guard. Physical recovery uses the king’s standing-clearance search, with a second search around the takeoff point if the first is blocked.

## Reproduce the playtest

Use the Win64 Development launcher in `Saved/SG23/Package/Windows/KingdomJam.exe` and choose **Play**.

```powershell
& .\Saved\SG23\Package\Windows\KingdomJam.exe '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22'
```

`Scapegoat.GuardCharacter` exercises the default greybox guard, idle through run, a light horn hit, an open heavy hit, a temporarily blocked standing capsule, a wall-checked fall, a full-speed strike and a restart with the spear loose. `Scapegoat.DynamicFestival` covers pursuit, the prop interruption, the second guard and the guard-to-guard relay.

At 60 FPS the guard displayed walk at 135 cm/s and run at 380 cm/s. The duel warning started at 20.02 seconds and resolved at 22.17 seconds. The existing strike transferred 11 HP once. Guard and spear impacts transferred zero HP. The checked wall left 36 cm of runout and used the animated fall. The open test held the capsule query-only while the overhead fixture blocked standing, then recovered after the fixture was removed. The relay hit the second guard once at 1,050 cm/s closing speed.

The Win64 launcher opened the mode selector. The packaged build passed `GuardCharacter` with Direct3D 12 rendering at 60 FPS and passed `DynamicFestival` at 60 FPS. Screenshots are in `Saved/SG23/Evidence`. The final logs are `PackagedGuardFinal60.log` and `PackagedDynamicFinal60.log` in `Saved/SG23`.

The package manifest includes the guard rig, all nine clips, `ABP_Guard`, the Physics Asset, the original spear and all 27 audio packages. The greybox is the only project map in the package. The unfinished DevB courtyard and licensed environment were excluded from the cook. The existing goat, king, maps and audio packages are unchanged in Git.

## Remaining limitations

- Ragdoll simulates the torso and head. The animated limbs and wide armour edges can intersect scenery at some angles.
- The spear snaps back into the socket near the end of recovery. The guards have no pickup animation.
- The gameplay strike still resolves through the established range and cover checks. The spear itself remains a cosmetic object.

## SG-23A polish

SG-23A starts from `9a0367c`. The original SG-23 Win64 package remains in `Saved/SG23/Package`.

The right-hand socket sits deeper in the glove. The existing hand bone carries more of the finger weights, and the wrist follows the forearm during the grip. The standing collision height and the three ragdoll bodies were retained. During falls and get-ups, the lowest skinned vertex drives a whole-mesh correction against the greybox floor. Blocked standing clearance still holds the guard down.

The recovery clips include a short reach. The same spear turns and travels to the moving socket over 0.28 seconds. Detachment still uses the original bounded impulse and static-world collision.

The rendered 60 FPS fixture checked idle, walk, run, windup and attack, plus both a physical and wall-checked fall and get-up. The sampled mesh clearance stayed at least 0.50 cm above the floor in both fall fixtures. The spear returned over 17 sampled frames. Blocked recovery and restart passed, and the strike still resolved after 2.15 seconds for 11 HP. Screenshots are in `Saved/SG23A/Evidence`.
