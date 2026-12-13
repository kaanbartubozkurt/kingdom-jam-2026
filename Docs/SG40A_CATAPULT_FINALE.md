# SG-40A Catapult finale

The King now flies down the long axis of the real courtyard. The three routes span 33.90–34.10 m, measured horizontally from the seat to the landing centers. The trial runs for 3.65 s with two forward somersaults and a roll wobble. The arc rises 9.70 m above the line from seat to touchdown, with the King’s capsule center about 11.04 m above the courtyard floor near mid-flight.

The aim strip shows the current target, both unsafe sides, and the remaining aim time. Left and right levers still move the selection by one position in their respective directions, starting at left stone. The tracking inset follows the King through the launch and holds on touchdown for about 1.35 s. The player retains the goat’s normal camera and movement throughout. Hay uses the existing safe burst. Stone adds the existing heavy-impact effect at the selected landing.

## Courtyard anchors

The original tagged actors were moved or rotated in `L_Courtyard`. Coordinates are Unreal world centimetres and yaw is −90°. A WorldStatic trace found the courtyard floor at Z = 0 for each placement.

| Anchor | X | Y | Z |
| --- | ---: | ---: | ---: |
| Catapult base | 345 | 1300 | 0 |
| Left lever | 90 | 1440 | 0 |
| Right lever | 620 | 1440 | 0 |
| Left stone | −25 | −2090 | 0 |
| Center hay | 345 | −2090 | 0 |
| Right stone | 715 | −2090 | 0 |

The DevB rig retains the existing component hierarchy, 242 × 195 cm chassis footprint, 59 cm hinge height, 226 cm arm along local +X, and 87 cm seat height. Lever rest height is 66 cm, with 19 cm of travel. The King approaches behind the chassis via the flank. The guard approaches use the rotated lever axes. The long presentation activates on the real courtyard when the center anchor is at least 30 m from the base.

## Editor validation

Standalone Unreal Editor 5.7 runs used the real courtyard with SG30B, Comedy, SG33, Air Slam, Royal Fart, and Goatcatcher enabled. A temporary review fixture drove movement, headbutt, bleat, and restart through the player input path. It swept 80 segments per trajectory against WorldStatic, using the standing capsule at the endpoints and a 145 cm radius envelope through the tumble. All three sweeps cleared the corridor. The rendered runs checked the tracking view alongside the goat camera and movement.

| Landing | Horizontal distance | Launch → touchdown | Goat HP | Round result |
| --- | ---: | --- | --- | --- |
| Center hay | 33.90 m | 159.00 → 162.65 s | 21 → 21 | Victory at 180.00 s |
| Left stone | 34.10 m | 159.00 → 162.65 s | 21 → 0 | Defeat at 162.65 s |
| Right stone | 34.10 m | 159.00 → 162.65 s | 100 → 62 | Victory at 180.00 s |

Each stone landing issued a single 38 HP damage request and bond transfer. The lethal left run capped the applied loss at the 21 HP available. Hay issued no bond transfer. The right run exercised LEFT → CENTER → LEFT → CENTER → RIGHT via headbutts and verified lever travel. The center run observed guard pressure near the control and interrupted it with a bleat. The King reached the platform on foot.

Restart passed during boarding at 136.43 s, aiming at 137.60 s, and flight at 160.28 s. Each restart returned to Act I at 100 HP with a fresh finale state and the previous options. The in-flight check also verified that the tracking view cleared. Restart passed after both victory and defeat.

## Evidence

Each 720p clip contains the aim, release, complete flight, touchdown, and impact hold. Clips are silent viewport captures. The Editor sessions ran with audio enabled and recorded the existing launch, landing, and bond cues.

- [Center hay](SG40A_Evidence/01_Center_Hay.mp4)
- [Left stone and defeat](SG40A_Evidence/02_Left_Stone.mp4)
- [Right stone](SG40A_Evidence/03_Right_Stone.mp4)
- [Royal tumble and tracking inset](SG40A_Evidence/04_Royal_Flight.png)
- [Hay touchdown](SG40A_Evidence/05_Hay_Touchdown.png)
