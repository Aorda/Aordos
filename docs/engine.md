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

## Place files
`engine/place` reads Roblox's binary files and fills the objects through the class table, like a script would. A new property in the table is read from files without further work. Every length is checked, because a file may be damaged.

- **`source.h` reads the format and knows no world.** A `Source` says where the file lies: `InMemory`, or `OnChip` for a file by its name. `Pieces` reads and unpacks one piece after the other, so of a large file never more than one piece is in the memory. `Objects`, `Property` and `Parents` say what is in a piece. Whoever wants something else from a place file than a world uses these too. `pcl.exe LEVEL pieces` is an example.
- **`place.cpp` builds the world** from that. Each value goes straight into its object.
- `unpack.cpp` (LZ4) and `zstd.cpp` unpack. A file that was packed once more as a whole (`AORZ`) has to lie in the memory unpacked while it is read: 1.5 MB for Pirate's Heaven. That fits, and takes only 109 KB on the chip. Files above 1.6 MB stay as they are, and are read piece by piece.

Classes that Aordos cannot show yet (`Sound`, `Decal`, ...) have the flag `LOOSE`: they accept any property and method and do nothing, so that old scripts go on. They are listed in `objects/tools.h`. When one of them gets real behaviour, take it off that list.

Scripts with the same text, such as the one in every rocket, are compiled once and share the code (`Scripts::load`). Every thread knows the number of its script, so a script that leaves the game can be stopped with all its connections.

A property that holds an object says in the class table which class it needs (`REFERENCE`). The engine relies on that, so use it for every new one.

The compiler is told which names can change in a game (`workspace`, `script`, ...). Without that, Luau looks up `workspace.Map` once when the script loads and keeps the old map for ever.

## Loose parts
- **Touching** (`physics/touch.cpp`): first the direction in which two shapes overlap least, then the two sides that face each other are cut against each other. Up to four points are left. This works for every shape with flat sides, so for meshes too.
- **Moving** (`physics/loose.cpp`): the speeds are corrected at all touching points, ten times per step, starting from the answer of the last step. Overlapping parts are moved apart without giving them speed.
- **Together** : joined parts form one piece. The anchored part, the character or the largest part leads, and the others follow along the joints. `Physics::arrange` works that out again when joined parts or joints change. It looks at all bodies, joints and bonds, so it must stay rare: in Elemental Lake it was needed 215 times in 20 seconds, now twice.
- **Parts that nothing holds**, such as bullets, rockets and falling rocks, come and go without `arrange`. `Physics::settles` notes them down, and `settleFresh` gives each its mover. Two bits tell who is joined: `Body::tied` (a joint or bond held it when `arrange` last looked) and `Object::jointed` (some joint names this part). Code that joins something must set them, as `Physics::bond` and `JointInstance::name` do.
- **Moving a part that was just joined** takes the others along at once, as in Roblox. Four of the classic levels put the player somewhere else that way, and before they could not. What hangs on the leading part is placed at once too (`Physics::carry`). Otherwise the next part that a script places is worked out from an old place, and everything moves twice as far.
- **A joint whose `C0` or `C1` a script changes** counts from then on as one that moves, like a motor. So a door that a script turns does not need `arrange` in every picture.
- **Joints** (`Joint`) say how one part lies to another. That is worked out once by `arrange`, and again in every step only for motors and for the tool in the hand (`moves`).
- **Bonds** (`Physics::bond`): bricks that hold on to each other by their studs. A bond only remembers two bodies, 4 bytes, and no joint object. What hangs on an anchored part this way costs nothing.
- **Explosions** (`objects/tools.cpp`): everything near wakes up, joints and bonds break, and for a third of a second the thrown parts bump into anchored parts only. Otherwise a wall is held back by its own pieces.
- **Boxes**: a small table holds the upright box around every body (`Physics::boxes`). Searching it is about ten times as fast as looking at the bodies themselves, which lie in slow memory.
- **Resting**: a piece that is quiet for half a second sleeps, until something bumps it, or something next to it moves, goes away or changes its size (`Physics::disturb` remembers those places until the next step). A `BodyVelocity` or `BodyPosition` only keeps it awake if it asks for something: not when its force is 0, and not when the piece is there already.
- **When too much falls at once**, the pieces take turns (`takeTurns`), so a large collapse runs slower instead of stopping everything. One step looks at about 300 pairs of bodies and 400 points, which are shared out fairly (`choose`). No piece gets fewer than four: on three, a box rocks for ever. What flies freely never waits, so a collapse does not hold up rockets. Whose turn it is, is decided at the end of each step for the next one, because whoever pushes a piece (`BodyMover::push`) must not do so while it waits. Before, the first pieces took all points, and the others sank into the ground: in World Headquarters, trees disappeared. On the GIGA the clock has a say too: when the physics takes more than 13 ms for a picture twice in a row, fewer pieces may move at once (`Physics::spare`, set by `game.cpp`).
- **What sleeps costs almost nothing.** A sleeping piece knows the box around it, joints skip it as a whole, and pairs that touch are only looked at again after somebody has woken up (`Mover::stirred`). World Headquarters with 936 loose parts at rest: 6 ms for a picture, before it was 30.
- **Searching** (`Physics::near`) goes through lists in the slow memory, one for each column of 16 x 16 studs. Each entry also tells the height and the fold of the world, so most are skipped without looking at the body. Bodies on more than 100 columns are in one list that every search goes through; there should be few. Whoever walks fetches what is around once per step (`gather`).
- **Touching** pairs that wait or sleep stay as they are, and those that take turns may miss each other three times before `TouchEnded` fires. Otherwise scripts would hear of the same touch again and again. Above 600 pairs, some that sleep are forgotten, and fire `Touched` once more when they wake up.
- `tests/physics` runs the same code on the PC. Use it for every change to the physics; most mistakes show there within seconds.

## What is kept only once
Levels repeat themselves, so what many objects have in common is kept once and counted (`objects/shared.cpp`).

- **Texts** (`Text`): names, script sources, values. In Martian Invasion, 579 KB of scripts shrink to 85.
- **Looks** (`Look`): everything about a part but its place. A castle of 2,000 bricks may have 40 different looks. With that a part takes 64 bytes instead of 228. A look that more than one part uses is never changed: who wants another one calls `BasePart::wear` or `restyle`.
- **Rotations** (`Turn`): most parts are turned in one of a few ways. They are kept exactly, because scripts compare them. A `Frame` is a CFrame that shares its rotation, in 16 bytes instead of 48; joints use it, so a weld takes 96 bytes instead of 396.
- **Whoever is the only one that uses a look or a rotation can always change it**, without any memory. Everybody else may get nothing, and then nothing has changed.
- A property of parts is still one line in the class table: a field in `Look`, and `LOOKS`, `LOOKU` (no effect yet) or `LOOKE` (an Enum) instead of `STORED`, `UNUSED` and `ENUMERATED`. Looks are compared as plain bytes, so there must be no gaps between the fields. `levels.py` reads the same table and knows these words.
- **Bodies** take 96 bytes instead of 192. What only moving things need (speed, and where they are drawn between two steps) lies in a `Motion` of its own, which goes away when they fall asleep. In which cells of the grid a body is follows from its box. Set a speed with `Physics::setMotion`, a mesh or photo with `Body::setMesh` and `setPhoto`.
- The last 32 bytes of a body hold its position, radius and flags, and blocks of bodies begin with a line of the cache. So whoever looks for what is in view reads only one line of each.
- The tables that find them again belong to the one `World`, and are the last thing it gives back.
- There is only ever one game, so `World` lies in a fixed place (`World::begin`), and objects need no pointer to it.
- `Few` in `memory.h` is a list of pointers that costs 4 bytes while it holds none or one. Most objects have no child or just one.

## When the memory is full
The GIGA has room for a few thousand parts, so every request for memory can get nothing. `tests/pc/memory-test.ps1` tries that for every single one.

- A level that does not fit says so while it opens. A script gets "There is not enough memory", and nothing has changed.
- Where nobody can be told, for example when a part enters the Workspace, `World::full` writes one line in the log, and that thing is missing.
- Taking things apart never needs memory: `release`, `releaseLater`, `Scene::remove`, the list of free numbers.
- `Physics::arrange` needs some memory for a moment. Without it, everything loose stands still where it is, and Aordos tries again 0.2 seconds later. Half a result would tear pieces apart.
- A character that cannot be built completely is not built at all. The next try comes a second later.
- **Luau's own 2 MB:** a list of objects (`GetChildren`, `GetDescendants`) costs about 100 bytes for each object, and old scripts ask for all parts again and again. Before such a list, Luau has to clean up as much as the list takes (`newList` in `library.cpp`). With that, Martian Invasion needs 0.85 MB at most instead of 1.6, and the vacation simulator 1.0 instead of 2.5.
- **The engine and Luau share 5.2 MB:** what one has taken, the other cannot have (`agrees` in `scripts.cpp`). The engine always leaves Luau 512 KB for its next steps, because an object that cannot be made is an error that a script can handle, but without memory for Luau the whole game has to stop.
- **Luau's garbage counts too**, and Luau lets it grow. So when `take` had to say no, all of it goes before the next picture (`Scripts::clean`, at most twice a second, and every 5 seconds if it hardly helps) and before somebody respawns. Never inside `take`: there, a function may be in the middle of something.
- A part that moved while there was no memory for its new place in the grid (`Body::lost`) gets it later (`Physics::findPlaces`). Until then, rays may miss it.
- Luau may stop a function in the middle for lack of memory. So a new object goes to `World::passOn` before Luau gets it, and `lua_ref` comes before `take`.

## Numbers and handlers
- **Numbers of bodies rest.** A number that was given back is used again after the next physics step at the earliest (`Scene::rested`). Before that, events of the same step could reach a new part that had nothing to do with them. The places of objects (`World::enter`) rest as long as possible, because a link can only tell 65,536 uses of a place apart.
- **An event handler may remove anything**, also whoever fired it. Code that goes on after an event holds what it still needs (`Held`), or asks for it anew. That also goes for values: the first listener of a `StringValue` may write a new text while the second one still has to get the old one.
- **Two moves at once:** if a handler gives an object another parent while it is being moved, the handler wins. Without that rule, the object ended up in two places.

## Tests on the PC
`firmware/aordos/tests/pc` builds the engine as a 32-bit program, so that every object is as large as on the GIGA. Time and chance are the same in every run. The first lines of each script say more.

| Script | What for |
|---|---|
| `build.ps1` | builds `build/pc/pcl.exe`. It plays a level or a game, saves pictures and prints the memory. After a crash it names the functions |
| `games.ps1` | plays everything in `tests/games`. Memory that was given back must not be touched |
| `compare.ps1 OLD NEW` | plays many levels with two versions: equal pictures, equal messages? |
| `memory-test.ps1` | what happens when a request for memory gets nothing, for every single request |
| `detail-test.ps1` | do small things flicker when there is not enough time for all of them? |
| `pcl.exe LEVEL fuzz 800` | 800 damaged copies of a level, also with too little memory and from a chip that stops answering |
| `CHIP=1` in front of any of them | the level is read piece by piece from a file, as on the GIGA |

On the GIGA, `aordos.ps1 do costs` measures the running game: working out what moves together, choosing what is drawn, drawing it.

## The picture
- 400x240, 16-bit colour, stored **in the screen's order**: one line in memory is one column of the picture, from bottom to top. That makes the copy 5.5 ms instead of 15.7, with the processor busy for only 1.2 ms (`prototypes/copy-test`).
- Depth is 16 bits per pixel, in the main fast memory. Near things are drawn first, so hidden pixels cost little.
- **Hidden parts are left out.** After the nearest fifth of the parts, and again after half, the renderer notes for each tile of 16x16 pixels how far its farthest pixel is. A part that lies behind all tiles it could touch is skipped. Inside a castle that was 138 of 228 parts. The picture is exactly the same.
- **The smallest things are left out when a picture of a game would take too long** (`Detail` in `render.cpp`). Too long means: with scripts, physics, the copy and the app around it, more than two refreshes of the screen, which are 39 ms. So 3D gets what the rest leaves (`restTook`), between 12 and 32 ms. When the rest alone takes more than 23 ms, three refreshes will do. Everything above 5 pixels radius, everything around the camera and all characters always stay. After each picture, Aordos works out how long it would take with more or fewer small parts, from the time that the small ones took and from how many are not hidden. The result hardly depends on what was left out before, so the same view ends with the same picture, wherever one comes from.
- **Nothing may flicker:** while the camera stands still, the average of many pictures counts. Details go after 12 pictures that took too long, and come back after 25 with time left. If far too much comes into view, they go with the next picture. A step that was tried and took too long stays barred while the camera stands still. And the largest 100 or so small parts always stay, because only from them Aordos knows how long the others would take. Sharp pictures for apps always show everything.
- **Near things first, whatever their size.** Drawing all large things first would make the time easier to measure, but far away many depths are equal, and then the first one wins: dark rings on a distant track disappeared.
- **When a picture appears** is worked out from the line that the display chip is drawing (`untilRefresh` in `giga.cpp`). Before, Aordos took the moment when it noticed, often too late, and at 25.5 pictures a second it lost every fourth one.
- `show3d` may return before the copy is finished; whoever needs the memory next waits. So the copy can later run in the background without changing any other code.

## Sharp pictures
The home screen and the icons use the same scenes and the same renderer, but another way to draw (`drawSharp`, `drawSmall`): 800x480, soft edges, see-through parts. Games could use it later.

- **Strips:** the picture is drawn in 8 upright strips of 100 columns. While one is drawn, the graphics unit copies the one before.
- **Two steps:** first all faces are worked out once and noted down in the order they must be drawn, from far to near. Then each strip draws the ones that touch it. Doing both at once was slow, because the slow memory is busy with copying by then.
- **Soft edges:** a pixel at the outline of a part is mixed with what is behind it, by how much it is covered. Edges between two faces of the same part stay hard, or the background would shine through. Two faces that share an edge must calculate it with exactly the same numbers, or single pixels stay empty.
- **Quick pictures** (`drawSharp(scene, true)`): only every second column, doubled. 15 ms instead of 19 for the home screen, so it runs at 50.9 pictures a second while it moves and is sharp when it rests.
- A custom mesh (`Body::setMesh`) counts as scenery and is drawn first. A photo (`Body::setPhoto`) is a flat picture in the scene, always in its own colours.
- **Backdrop** (`drawBackdrop`): what never moves is drawn once into the slow memory, and later pictures begin with it instead of the sky. Reading it back is slow (12 ms), because the finished picture is written to the same memory at the same time. So quick pictures use a copy of half the size in the second fast bank. For Feed Okan: 15 ms while dragging, 32 at rest.
- Speed was found with `aordos.ps1 profile 3`, which shows where the processor spends its time. **Measure before making anything faster:** several good ideas made no difference at all.

## Memory
| What | Where | Size |
|---|---|---|
| Picture; or the noted faces of a sharp picture | second fast bank, 0x30000000 | 188 KB; up to 250 KB |
| Depth; or two strips of a sharp picture | main fast memory, reserved for good (`hw::pictureMemory`) | 192 KB |
| Depth, corners and lists of a sharp picture, and the stack while drawing it | tight memory (DTCM), beside the processor | 126 KB |
| Bodies, objects, collision grid | slow memory | up to 4.5 MB, with the 8 bytes that every piece needs |
| The game's Luau | slow memory | up to 2 MB |
| Both together | slow memory | up to 5.2 MB. The app around the game and compiling a script need the rest |

Closing a game gives everything back. That is tested the same way as for apps.

## What games can use
Kept in `docs/engine-api.md`, with the differences from Roblox and the measured speed.

## Later, and where it fits
| Feature | Where it goes |
|---|---|
| `ScreenGui` and other 2D | New classes, drawn on top at full size by `core/gfx` |
| Hinges, springs, ropes | `physics/loose.cpp`, as more conditions for the same solver |
| Meshes, textures, lamps, transparency | `render`, new shapes and materials; bodies already have room for them. Measured on the GIGA in `prototypes/looks-test` |
| Sound | New classes and a sound layer in `hw` |
| Live link to a Roblox server | Changes objects through the class table, like a script |
| `RemoteEvent` | Server and client run in one place on Aordos, so they talk to each other directly |
