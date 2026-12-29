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

4. **Every shape answers the same two questions.** Which faces to draw, and how far a point is from the surface (a signed distance). Collisions and raycasts are written once and work for boxes, balls, cylinders, wedges, and later meshes.

5. **Roblox's behaviour is the specification.** Names, units (studs, 196.2 gravity), order of events in a frame, events delivered after the running code ("deferred"), and errors that stop only the script that caused them. When Aordos cannot do something, the script gets a clear message, never a silent wrong result.

6. **Physics runs in fixed steps of 1/60 second**, however fast pictures are drawn. The same input gives the same result.

7. **A game cannot harm Aordos.** It runs in its own Luau space with its own memory and time limits. The app around it stays in control and draws the menus.

## One frame
Same order as Roblox:

1. Touch and keys: `UserInputService` events
2. `RunService.Stepped` / `PreSimulation`
3. Physics, in fixed steps: characters, joints, `Touched`
4. `RunService.Heartbeat` / `PostSimulation`, and `task.wait` wakes up
5. Camera follows, `RunService.RenderStepped` / `PreRender`
6. Draw the scene at 400x240, double it to 800x480, then the app draws text and controls on top at full size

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
Kept in `docs/engine-api.md`.

## Later, and where it fits
| Feature | Where it goes |
|---|---|
| `.rbxl` place files | New reader that fills objects through the class table |
| `ScreenGui` and other 2D | New classes, drawn on top at full size by `core/gfx` |
| Falling, rolling parts | `physics`, more kinds of movement for the same bodies |
| Meshes, textures, transparency | `render`, new shapes and materials; bodies already have room for them |
| Sound | New classes and a sound layer in `hw` |
| Live link to a Roblox server | Changes objects through the class table, like a script |
| `RemoteEvent` | Server and client run in one place on Aordos, so they talk to each other directly |
