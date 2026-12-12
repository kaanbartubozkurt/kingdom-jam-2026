# SG-28D festival VFX

The nine Niagara Systems live in `Content/Scapegoat/VFX`. Each can run as a placed Niagara actor or through **Spawn System at Location** in Blueprint. They use world-space one-shots, a few lightweight sprite emitters, and original procedural masks. The systems reference the engine’s Niagara runtime and the materials in the same VFX folder.

| Niagara system | Existing festival event |
| --- | --- |
| `NS_BondTransfer` | Confirmed damage transfer and the scripted opening bond beat. Purple glints travel from the king toward the goat. |
| `NS_LightImpact` | Confirmed light contact. An ivory glint and a few warm chips mark the hit. |
| `NS_HeavyImpact` | Confirmed heavy contact and Comedy relays. A sharp gold starburst and short dust tail mark the larger reaction. |
| `NS_GroundDust` | Confirmed floor impact, including catapult touchdown. Sand-colored puffs stay low. |
| `NS_ArmorSparks` | Confirmed contact with a guard, a guard relay, or a detached spear landing. Bright flecks mark the metal contact. |
| `NS_FireSmoke` | Resolved brazier burst. Orange flame tongues rise into a short smoke plume. |
| `NS_WaterSplash` | Confirmed quench. Blue droplets spray away from the brazier. |
| `NS_ExtinguishSteam` | The same quench starts a pale rising plume and clears active fire particles. |
| `NS_RoyalConfetti` | Safe catapult landing. Folded gold paper arcs over the hay. |

## Tuning and reuse

In the Niagara System or Component Details panel, `User.Scale` sets the primary sprite width and height in centimeters, `User.Color` sets its linear RGBA tint, `User.Intensity` sets its burst size, and `User.Duration` sets its particle lifetime in seconds. Secondary emitters use the same controls prefixed with `Accent` or `Detail`. The bond’s `TravelVelocity`, `AccentVelocity`, and `DetailVelocity` drive the three layers toward their target. Set component overrides before activating the system.

The runtime uses the same effects on the greybox and any courtyard running the festival GameMode. Hits and hazards still use their existing gameplay and audio events. Niagara takes over the temporary HUD particles when it spawns an effect. The damage receipt, off-screen bond cue and warning signals stay in the HUD. One-shots dispose of themselves, and active effects are cleared when the round restarts, the player leaves the level, or the opening is skipped.

The original art packages and the SG-29A opt-in courtyard route are preserved in this branch.
