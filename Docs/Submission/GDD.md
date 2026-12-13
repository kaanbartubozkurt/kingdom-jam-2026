# Scapegoat

Draft for the Kingdom Jam 2026 submission. Supper’s Ready made the game in Unreal Engine 5.7.4 for Windows. The repository credits Kaan for gameplay and Recep for art and environment. This draft describes production commit `5ab5f5eae0ebde6e57bfee14dc3f7b11eff72f4e`. Final DevB level design is pending.

ChatGPT assisted the game design and design documentation. OpenAI Codex substantially assisted implementation. Generated art and audio are detailed in the [AI disclosure](AI_USAGE.md).

## Premise and objective

The player is a goat magically bonded to the King. Damage to the King hurts the goat. During the royal festival, the player spoils the ceremony, redirects hazards and keeps both characters alive through the catapult finale. The 11-second opening introduces the bond before normal control begins.

## Controls and play

Use WASD to move, the mouse to look, left Shift to sprint, Space to jump, left mouse to headbutt and Q to bleat. Click while falling to Air Slam. Press F for Royal Fart when available, Esc for the pause menu and R to restart. Headbutts also move finale levers. The title menu includes Controls.

Headbutts, sprinting, abilities and moving props let the goat tackle threats directly or set up physical chain reactions. The same crate, cover or water barrel can be positioned ahead of a later act. The HUD highlights nearby actions, the royal/bond state and active threats. Successful sabotage can trigger King and crowd reactions.

| Act | Festival clock start | Player decisions |
| --- | ---: | --- |
| I · Opening Ceremony | 0 s | Spoil the toast with a running headbutt or a prop. Position unused cover, crates or water for later. |
| II · Royal Duel | 20 s | Distract or interrupt a guard, or move physical cover into the strike path. |
| III · Trial by Fire | 55 s | Knock the blue water barrel into the brazier or displace the King from danger. After dousing, prepare the spare barrel or props for the next act. |
| IV · Royal Chaos | 82 s | Stop the guards and fire when both are live. Use the spare barrel, cover or crate chains and read the HUD for remaining threats after a partial save. |
| V · The Grand Finale | 127 s | Headbutt the levers to adjust the launch line, aim for hay and watch the King in flight using the tracking inset. |

These times use the 172-second compact festival clock and exclude the opening cinematic. The finale reserves at least 12 seconds for aiming and handles late King boarding. Center hay causes zero landing damage. Either stone landing deals 38 once, and surviving the landing wins the run. The two stone outcomes can be lethal with low remaining bond health.

Normal Play uses the Comedy physics profile, festival sabotage, chaos props, compact timing, Air Slam and Royal Fart. Organic is disabled. The optional Goatcatcher can be configured independently and is off on baseline Normal Play.

[Repository credits](../../README.md) · [Release and acceptance checklist](RELEASE_CHECKLIST.md)
