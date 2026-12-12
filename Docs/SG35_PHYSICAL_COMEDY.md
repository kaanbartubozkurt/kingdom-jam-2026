# SG-35 physical comedy experiments

The candidate uses the SG-33 baseline `8f67480`, the real courtyard, SG-30B and Comedy. The flags can be enabled independently and survive **R**. The production route with both flags omitted uses the existing controls.

## Standalone Editor

Run the setup lines in PowerShell, then run one of the three launch commands.

```powershell
$editor = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe'
$project = 'C:\Users\KAAN BARTU BOZKURT\.codex\worktrees\sg-35-physical-comedy\KingdomJam\KingdomJam.uproject'
$route = '/Game/Scapegoat/Maps/L_Courtyard?game=ScapegoatFull?SG29A?SG21C?SG22?SG27Story?SG30B?SG28Comedy?SG33'

# Air Slam
& $editor $project "${route}?SG35AirSlam" -game

# Royal Fart
& $editor $project "${route}?SG35Fart" -game

# Combined
& $editor $project "${route}?SG35AirSlam?SG35Fart" -game
```

## Experiment rules

- Air Slam uses left-click during descent and keeps the ordinary grounded headbutt. A slam applies one downward boost with an initial speed of 980 to 1,220 cm/s. The existing swept character capsule resolves movement. A confirmed upward-facing impact within 0.45 seconds consumes the attack and pushes exposed bodies within 115 cm. A direct character contact can produce a controlled shove. The effect reuses the headbutt and landing animation, ground dust and fall sound.
- Royal Fart uses **F**, a 180 cm radius and a 10-second cooldown. Distance and mass affect the push, and solid cover blocks it. Eligible standing characters get a small grounded shove through the movement component. Existing bracing, recovery and catapult ride states take priority. The action plays a short generated sound through the round audio component and reuses ground dust. Tactical bleat keeps its own input and cooldown.
- Props use the existing velocity-change and contact path, with at most one push per actor per pulse. The pulses leave the catapult lever and hazard state to their existing gameplay interactions. The courtyard and DevB assets are unchanged.

## Editor checks

| Check | Observation |
|---|---|
| Air Slam input and contact | An ascent click left the attack available. A descent click reached −1,094 cm/s before landing and moved the original lead crate 63.2 cm. Repeated left-click in the same fall produced one impact. |
| Air Slam wall and cleanup | On real courtyard floor, the capsule stopped at X=460.49 cm against a temporary tall test barrier whose capsule limit was X=460.50 cm. Pressing **R** during a separate descent cleared the armed attack and feedback. |
| Fart input and cooldown | With the flag inactive, **F** left the original crate in place. With the flag active, the nearby crate reached 323 cm/s and the distant follower stayed outside the initial pulse. Early repetitions produced no second puff. The next valid activation occurred after ten seconds. |
| Prop weight and cover | Temporary 14 kg and 56 kg probes reached 346 and 157 cm/s. The shielded probe did not receive an impulse and stayed within 3 cm of its spawn position. |
| Character contacts | The King and primary guard reached 98 and 108 cm/s in the shove checks. Neither was knocked down, and the goat stayed at full health. With both flags enabled, the existing Comedy recovery fixture measured a 1.800-second handoff for both characters. |
| SG-33, SG-30B and the finale | All three existing relays passed. In a full environmental run, both pulses beside the right lever left the aim on left stone. After walking back into the lever approach, a normal grounded headbutt selected hay. Landing transferred zero damage and the round finished at 180 seconds. |
| Restart and audio | The option matrix covered neither flag, each flag alone and both together. Restart restored the crate and cleared the cooldown, pending slam and transient audio. The synthesized puff submitted to the Editor audio device. |

The focused collision and weight probes spawned test bodies at runtime. The courtyard and festival cases used the shipped prop layout. Local logs and temporary fixtures are in `Saved/SG35`. The timing, contact and state checks are measured. The perceived strength of the slam and the puff sound remain for human playtest.
