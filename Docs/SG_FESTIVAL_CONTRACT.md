# SCAPEGOAT festival integration

Set the final map’s **World Settings → GameMode Override** to `ScapegoatFullGame` or a Blueprint derived from it. Use a derived Blueprint to assign a **Festival Bell** sound or tune **Festival Transition Duration**. The default banner lasts 1.6 seconds and gameplay continues under it. Pressing **R** reloads the same map with the active festival GameMode class.

The player sees **Act I–V**. Keep the `Day01`–`Day05` Actor Tags and Blueprint hooks below. To reposition the opening and result scenes, place one optional `ScapegoatStoryStage` Target Point on clear courtyard floor. Its forward axis points from the camera toward the cast. Leave about four metres clear behind the point for the camera and two metres across for the cast. With no point, the camera and actors stage relative to `GoatStart`.

For Editor launch, pass the desired URL as the first map argument to `UnrealEditor.exe` after the project file. Append `-game` to open a standalone Editor session.

| Route | Map URL |
|---|---|
| Production Play | `/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C?SG22?SG27Story` |
| SG-21C comparison | `/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21C` |
| SG-21B comparison | `/Game/Scapegoat/Lvl_ScapegoatCourtyard?game=ScapegoatFull?SG21B` |

In production, **Esc** starts the festival immediately during the opening. **R** reloads directly into Act I and keeps the story endings. Append `?SG27SkipOpening` to the production URL for the same direct start when testing an Editor session.

## Actor Tags

Set these exact values under **Details → Actor → Tags**. They are Unreal Actor Tags.

| Actor Tag | Active window | Event |
|---|---:|---|
| `Persistent` | Entire round | Permanent scene pieces |
| `Day01` | 0–20 s | Opening Ceremony |
| `Day02` | 20–55 s | Royal Duel |
| `Day03` | 55–90 s | Trial by Fire |
| `Day04` | 90–135 s | Royal Chaos |
| `Day05` | 135–180 s | The Grand Finale |

- Give a managed actor exactly one tag from this table. Unrelated Actor Tags can coexist. A conflict logs the actor path and leaves that actor in its authored state.
- Tag the floor, courtyard boundaries, and infrastructure that should always participate `Persistent`, or leave them untagged. The festival lifecycle leaves these actors alone. The existing `CourtyardFloor` and `CourtyardBoundary` actors also have a safeguard against day tags.
- Use the same day tag on each separately attached actor and each actor spawned by a Child Actor Component in a managed tree. Add the tag on the child Blueprint’s **Actor defaults** if it is spawned by a Child Actor Component. Components owned by a tagged actor inherit its lifecycle. The controller rejects a managed tree with an untagged, persistent, or differently tagged descendant to avoid moving unrelated actors. Day-tagged children can attach to persistent scenery whose layout stays fixed.
- Author collision, tick, visibility, and simulation on the actor and its components as they should behave on the active day. The festival snapshots those settings and the original transforms at round setup. Past and future groups are hidden with collision, physics simulation, actor tick, and component ticks disabled. Temporary bodies return to their authored transforms with cleared linear and angular velocity. Static components keep physics off.
- Leave an open footprint for each day piece. The controller checks the authored collider bounds against character capsules and active physics bodies. Occupied pieces stay inactive and retry until clear or until their day ends. This also applies if a piece contains several attached actors. Keep the floor and anchors independent of day pieces.
- Day groups are for actors placed and initialized with the map. Keep their attachment hierarchy and group tags fixed during the round. For an actor with its own timers, looping audio, or latent Blueprint work, bind `OnFestivalActorActivationChanged` to suspend and resume that work. Use `IsFestivalActorActive(Actor)` before running those callbacks. Collision and tick changes do not pause custom timers.
- For a physics prop that should produce a physical reaction on character contact, use a movable Static Mesh Actor with collision, **Simulate Physics**, and **Simulation Generates Hit Events** authored on its mesh. Headbutt-responsive props use the `PhysicsBody` object type.

## Required map anchors

Place one actor per required anchor tag at ground height. Use lightweight Target Points or empty actors. Leave anchor columns clear so the game can trace the floor. Anchor actors should be persistent or untagged.

| Actor Tag | Placement |
|---|---|
| `CourtyardFloor` | On the continuous floor collider below the gameplay anchors. Set its object type to World Static and block character and physics movement. |
| `CourtyardBoundary` | On the permanent boundary colliders that keep characters and props in the arena. |
| `GoatStart` | Player start. Current gameplay starts the player facing +Y. |
| `KingStart` | King’s opening position. |
| `GuardStation` | Duel station with space for the guard’s starting post 174 cm toward −X. |
| `FireStation` | Center of the fire occupancy zone. |
| `PatrolStart`, `PatrolTurn` | Start and turnaround for the moving guard. |
| `CatapultBase` | Center of the catapult. Keep the approach clear on the side opposite the safe landing. |
| `CatapultLeftControl`, `CatapultRightControl` | Reachable positions for the headbuttable controls. |
| `CatapultLeftLanding`, `CatapultSafeLanding`, `CatapultRightLanding` | Three landing points with clear touchdown areas and room for the visible flight arc. |

`PracticeCrate` and `PracticeTable` are optional anchors for runtime-spawned props. `ArenaOrigin` is used by the greybox placeholder groups. The greybox automatically supplies five placeholder groups if it has no authored day tags. The final map uses its placed actors.

## Blueprint hooks

| Blueprint API | Use |
|---|---|
| `OnFestivalDayStarted(Day, EventTitle)` | Fires at each day boundary after group updates are attempted. Use it for signage, lighting, animation, or VFX. |
| `OnFestivalTransitionFinished(Day)` | Fires when the short banner ends. Occupied pieces may still be waiting for clearance. |
| `OnFestivalActorActivationChanged(Actor, bActive)` | Fires when an individual managed actor is activated or deactivated after its attachment set is updated. |
| `GetFestivalDay()`, `GetFestivalEventTitle()`, `GetFestivalTransitionRemaining()`, `IsFestivalActorActive(Actor)` | Read the current state when binding after a transition begins or when gating a piece’s own logic. Day numbers start at 1. |
| `GetHealthFraction()`, `GetGoatCondition()`, `OnGoatHealthChanged(NormalizedHealth, Condition)` | Bind to mesh, material, animation, or UI state. Healthy is above 66%, Bruised is above 33% through 66%, and Critical is 33% or below. The event fires at fresh round setup and after a damage transfer. |

Assign a local Sound Wave or Sound Cue to **Festival Bell**. The slot is optional. The existing crowd reaction uses its shared cooldown, and restart stops the festival audio with the rest of the round. A day change carries the goat’s health forward. A restart restores full health and Day 1.
