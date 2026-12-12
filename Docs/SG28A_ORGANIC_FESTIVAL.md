# SG-28A organic festival experiment

The accepted festival from `12cf237` is the default. The greybox experiment requires `?SG28Organic` together with the existing dynamic festival route. Restart preserves the active ruleset. Main Menu → Play opens the accepted festival.

## Behavior audit

| Accepted behavior | Opt-in change |
|---|---|
| The king spends Act I at his start while the player discovers the toast and nearby props. | He walks toward the toast. Scattering it sends him toward the duel area. Act I stays safe from festival attacks. |
| The duel guard waits at his post for three seconds when Act II starts. After an encounter he returns to his post during the warning cooldown and another pursuit delay. | He closes on the king throughout the duel, with the existing reach, windup, cover and recovery checks. A short gap still separates strikes. |
| The king stops within 45 cm of the fire station before the brazier can warn. A lit brazier also gates off-station guard warnings during Royal Chaos. | The brazier warns up to 150 cm outside its damage radius while the king is still approaching. Guards can wind up on their own when in reach. The king steps back toward the courtyard after a fire attempt. |
| A light shove changes the king's position, and he can immediately resume his scripted approach. Only the scheduled barrel can douse the brazier. | A clean headbutt or a sufficiently fast prop contact briefly delays the king's approach. Either unused water barrel can douse the fire. A spent barrel stays spent when the fire relights. |

The existing horn contact, knockback, ragdoll, guard relay, damage bond, five act windows and catapult finale still drive the round. The HUD uses an amber line for intent and the established red warning for an imminent strike or burst.

## Editor observations

| Sample | Accepted | Organic |
|---|---:|---:|
| King travel in the first two seconds of Act I | 0 cm | 612 cm |
| Guard travel before the sampled first duel warning | 0 cm | 542 cm |
| King distance from the brazier when the first fire warning began | 0 cm | 332 cm |

The organic review confirmed a pre-warning headbutt and a headbutted crate both sidetracked the king. A fire burst dealt one 12 HP transfer when the king reached it. On the next warning, a sprint headbutt kept him clear and the burst dealt no damage. The reserve barrel quenched Act III, and the unused original quenched the relit brazier in Act IV. Both runs reached catapult aiming and expired at zero time. The review used controlled contact setups and limited unrelated damage to observe the full timeline.

## Editor A/B launch

Run the following from the `KingdomJam` checkout after building its Editor target. Close one session before launching the other. The matched commands skip the story opening so both start at full health with a 180-second clock. Remove `?SG27SkipOpening` from both URLs to include the opening.

```powershell
$editor = 'C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe'
$project = (Resolve-Path .\KingdomJam.uproject).Path
$festival = '/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22?SG27Story?SG27SkipOpening'

# A. Accepted festival
& $editor $project $festival -game -windowed -ResX=1280 -ResY=720

# B. Organic experiment
& $editor $project "${festival}?SG28Organic" -game -windowed -ResX=1280 -ResY=720
```

For a first pass, compare how soon you can read the king's intent and act on it. During the duel, try a bleat, a prop in the strike path, or a headbutt. During the fire act, try clearing the king from the burst and try sending a barrel into the brazier with another prop. Note where the king repeats a route, where you wait for a threat, and which alternatives you discover without prompting.
