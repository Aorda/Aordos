# The 3D engine: architecture
Started 29 December 2026. It runs Roblox-style games written in Luau, inside Aordos. Arda's instruction: this is the bedrock, so build it to last.

## What must never have to change
1. **Four layers that only know the layer below.**

   | Layer | Folder | Job | Knows nothing about |
   |---|---|---|---|
   | Scripts | `engine/script` | Luau types, objects, events, `task` | hardware |
   | Objects | `engine/objects` | The tree of Instances, classes, properties | Luau, drawing |
   | Scene | `engine/scene`, `render`, `physics` | Plain arrays of bodies, a camera, a light; drawing and moving them | Instances |
   | Hardware | `hw` | Puts a finished picture on the screen | everything above |

   A live Roblox link, a place file or a script all end up changing the same objects. A better renderer or new hardware touches only the bottom.

2. **One table describes every class.** Name, parent class, and each property, method and event with its type. Everything reads that one table: access from Luau, `Clone`, `Changed` events, error messages, and later loading `.rbxl` files and sending changes over a network. Adding a property is one line.

3. **Bodies live in one dense array.** Position, size, shape, colour and flags of every visible or solid part sit next to each other. The renderer and the physics read only that array, so both stay fast and can be replaced separately.

4. **Every shape answers the same three questions.** Which faces to draw, how far a point is from the surface (a signed distance, for collisions), and where a ray hits. Characters and raycasts are written once and work for boxes, balls, cylinders, wedges, and later meshes.

5. **Roblox's behaviour is the specification.** Names, units (studs, 196.2 gravity), order of events in a frame, and errors that stop only the script that caused them. When Aordos cannot do something, the script gets a clear message, never a silent wrong result.

6. **Physics runs in fixed steps of 1/60 second**, however fast pictures are drawn. The same input gives the same result. The screen shows 50.9 pictures a second, so moving things are drawn between two steps; otherwise they would stutter. After a slow picture, at most 4 steps are caught up.

7. **A game cannot harm Aordos.** It runs in its own Luau space with its own memory and time limits. The app around it stays in control and draws the menus.

8. **Objects belong to whoever still needs them.** The parent in the tree and every Luau variable count as owners, but not properties that point to an object; the object goes away with the last one. There is exactly one Luau handle per object, so `==` and tables with parts as keys work. `Destroy` removes an object from the tree for good and disconnects its events, but a script that still holds it can keep reading it, as in Roblox.

9. **Events can be immediate or deferred.** Roblox has both: `Workspace.SignalBehavior`. New games use deferred; old levels expect immediate.

10. **A steady picture rate beats a high one.** The screen only allows 50.9, 25.5, 17 pictures a second. When a scene is too heavy for 50.9, Aordos stays at 25.5 until there is clearly room again, instead of flipping between the two.

## One frame
Same order as Roblox:

1. Touch and keys: `UserInputService` events
2. `RunService.Stepped` / `PreSimulation`
3. Physics, in fixed steps: characters, joints, `Touched`
4. `RunService.Heartbeat` / `PostSimulation`, and `task.wait` wakes up
5. Camera follows, `RunService.RenderStepped` / `PreRender`
6. Draw the scene at 400x240, double it to 800x480, then the app draws text and controls on top at full size

## Loose parts
- **Touching** (`physics/touch.cpp`): first the direction in which two shapes overlap least, then the two sides that face each other are cut against each other. Up to four points are left. This works for every shape with flat sides, so for meshes too.
- **Moving** (`physics/loose.cpp`): the speeds are corrected at all touching points, ten times per step, starting from the answer of the last step. Overlapping parts are moved apart without giving them speed.
- **Together** : joined parts form one piece. The anchored part, the character or the largest part leads, and the others follow along the joints. `Physics::arrange` works that out again when parts or joints change.
- **Resting**: a piece that is quiet for half a second sleeps, until something bumps it or moves next to it.
- `tests/physics` runs the same code on the PC. Use it for every change to the physics; most mistakes show there within seconds.

## The picture
- 400x240, 16-bit colour, stored **in the screen's order**: one line in memory is one column of the picture, from bottom to top. That makes the copy 5.5 ms instead of 15.7, with the processor busy for only 1.2 ms (`prototypes/copy-test`).
- Depth is 16 bits per pixel, in the main fast memory. Near things are drawn first, so hidden pixels cost little.
- `show3d` may return before the copy is finished; whoever needs the memory next waits. So the copy can later run in the background without changing any other code.

## Memory
| What | Where | Size |
|---|---|---|
| Picture | second fast bank, 0x30000000 | 188 KB |
| Depth | main fast memory, only while a game is open | 188 KB |
| Bodies, objects, collision grid | slow memory | up to 3 MB |
| The game's Luau | slow memory | up to 2 MB |

Closing a game gives everything back. That is tested the same way as for apps.

## What games can use
Kept in `docs/engine-api.md`, with the differences from Roblox and the measured speed.

## Later, and where it fits
| Feature | Where it goes |
|---|---|
| `.rbxl` place files | New reader that fills objects through the class table |
| `ScreenGui` and other 2D | New classes, drawn on top at full size by `core/gfx` |
| Hinges, springs, ropes | `physics/loose.cpp`, as more conditions for the same solver |
| Meshes, textures, transparency | `render`, new shapes and materials; bodies already have room for them |
| Sound | New classes and a sound layer in `hw` |
| Live link to a Roblox server | Changes objects through the class table, like a script |
| `RemoteEvent` | Server and client run in one place on Aordos, so they talk to each other directly |
