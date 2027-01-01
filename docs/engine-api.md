# Making games for Aordos
A game is Luau with Roblox's API. The example is `firmware/aordos/games/sky-steps.luau`; it is ordinary Roblox code.

Try a game on the GIGA without uploading the firmware. It stays until the next restart:
```powershell
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 push my-game.luau
```
The file must have `--@game` among its first lines. `--@name`, `--@color`, `--@part` and `--@photo` work as for apps (`docs/apps.md`). To keep your own game on the GIGA, use `aordos.ps1 put my-game.luau`. To make it part of Aordos, put it in `firmware/aordos/games` and run `aordos.ps1 sync`.

A game is a script, or a Roblox place file, or both. The script runs like a `Script` in `ServerScriptService`, before the player's character appears. `Players.LocalPlayer` already exists. Client and server are the same place, so `RunService:IsClient()` and `IsServer()` are both true, and `RemoteEvent`s arrive directly.

## Roblox place files
Aordos reads Roblox's own binary place files (`.rbxl`) directly on the GIGA: parts, models, joints, values, tools and scripts, with their properties. Put `NAME.rbxl` next to `NAME.luau` in `firmware/aordos/games`; the `.luau` holds the `--@` lines and, if you like, one more script. `push level.rbxl` tries one without uploading, `put level.rbxl` keeps it on the built-in chip.

- What Aordos does not know is left out, and the log says what: `[game] 341 objects, 289 parts, 5 scripts | left out: ...`.
- Some classes become a simpler relative: `Seat`, `VehicleSeat`, `TrussPart`, `MeshPart` and unions become a `Part` (so a mesh shows as its box), `Actor` a `Model`, `Motor` a `Motor6D`, `Snap` and `Glue` a `Weld`.
- Both kinds of packing work, LZ4 and the newer zstd. All 14,791 packed pieces in the files that come with Roblox Studio were unpacked without a mistake on the PC, and one of those places was opened on the GIGA.
- The old text format (XML) has to be converted on the PC; Aordos says so. `push` takes files up to 512 KB.
- `py tools/roblox-levels/levels.py pack big.rbxl small.rbxl` converts it and leaves out what Aordos does not use. `sync` and `put` then pack the whole file with zstd: Crossroads goes from 4.4 MB to 25 KB.
- While a large level opens, the screen shows its icon and a bar. Joining the parts takes most of the time, reading the chip almost none.
- Credits: `--@by` in the `.luau` shows the makers in Worlds (up to 39 characters). The 16 classic levels and their licence are listed in `firmware/aordos/games/CLASSIC-LEVELS.md`.
- `tools/roblox-levels/levels.py` reads both formats on the PC and writes small binary files. `tools/roblox-levels/brick_battle.py` builds the level Brick Battle with it.
- 7,300 damaged files and 61,800 damaged zstd pieces were tried on the PC: none crashed the reader.

**For levels from the first years of Roblox**
- Names with a small first letter work everywhere: `findFirstChild`, `children()`, `brickColor`, `connect`, `Remove`, `service`.
- Events in place files arrive at once, as they did then (`SignalBehavior` is `Immediate`). In plain scripts they are deferred, as in new places.
- Bricks hold on to each other where studs meet inlets, or where a side is set to weld or glue. `MakeJoints` and `BreakJoints` work. `BreakJoints` of a model also breaks what joins its parts to others.
- `Tool` with `Handle`, `Grip`, `Activated`, `Equipped`, `Unequipped`; `HopperBin`; `Backpack` and `StarterPack`; `Humanoid.TargetPoint`, `EquipTool`, `UnequipTools`; `Player:GetMouse()`. A StringValue called `toolanim` in the tool swings the arm.
- The player joins the first team that takes new players, and starts at its `SpawnLocation`s. If no starting point fits, any will do.
- `Elasticity` and `Friction`, `Team` and `TeamColor`, `Players.NumPlayers`, `Player.Chatted` (which never fires), `Motor` with `DesiredAngle` and `MaxVelocity`, `UDim2`, and the events of `Humanoid`.
- Tools appear as buttons at the bottom of the screen, up to nine, or on the keys 1 to 9. A short tap in the world uses the tool at that place, and a finger that rests in one place holds the button down, for jet boots and the like; `f` and Enter use it straight ahead.
- `Explosion` with `Hit`, `ForceField`, `BodyVelocity`, `BodyForce`, `BodyPosition`, `ClickDetector`, `Message`, `Hint`, `Ray.new` with `FindPartOnRay`, `BrickColor`.
- A head with a `Decal` called `face` shows two eyes and a smile. Sounds, other decals, meshes, fire, smoke, lights, hats and ScreenGuis may be created and changed, so that scripts go on, but nothing is seen or heard yet. The log mentions each class once.

**Testing levels:** `firmware/aordos/tests/pc/weapons.luau` with `WEAPONS=1` takes every weapon of a level, fires it at a dummy and tells what happened. "No script errors" proves nothing: on 1 January 2027 five weapons without any code passed for working that way.

## Objects
| Kind | Classes |
|---|---|
| Parts | `Part` (Block, Ball, Cylinder, Wedge, CornerWedge), `WedgePart`, `CornerWedgePart`, `SpawnLocation` |
| Groups and joints | `Model`, `Folder`, `Configuration`, `Motor6D`, `Weld`, `WeldConstraint` |
| Characters | `Humanoid`, `Player`, `Players`, a blocky R6 body with walking and jumping |
| World | `Workspace`, `Camera`, `Lighting` (`ClockTime`, `TimeOfDay`, `Brightness`, `Ambient`, `OutdoorAmbient`) |
| Values | `BoolValue`, `IntValue`, `NumberValue`, `StringValue`, `ObjectValue`, `Vector3Value`, `CFrameValue`, `Color3Value` |
| Scripts and messages | `Script`, `LocalScript`, `ModuleScript` with `require`, `BindableEvent`, `RemoteEvent` |
| Services | `RunService`, `UserInputService`, `TweenService`, `Debris`, `ReplicatedStorage`, `ServerStorage` and the other containers |

**All objects:** `Name`, `Parent`, `ClassName`, `Archivable`, attributes, `Clone`, `Destroy`, `ClearAllChildren`, `FindFirstChild` and its relatives, `WaitForChild`, `GetChildren`, `GetDescendants`, `IsA`, `IsDescendantOf`, `GetFullName`, `Changed`, `GetPropertyChangedSignal`, `ChildAdded`, `ChildRemoved`, `DescendantAdded`, `DescendantRemoving`, `AncestryChanged`, `Destroying`.

**Falling and moving parts:** parts that are not `Anchored` fall, tumble, bounce, push each other and come to rest. Parts joined by a `Weld`, `WeldConstraint` or `Motor6D` move as one. `AssemblyLinearVelocity`, `AssemblyAngularVelocity`, `AssemblyMass`, `AssemblyRootPart`, `ApplyImpulse`, `ApplyImpulseAtPosition`, `BreakJoints`. Characters can push them.

**The bottom of the world:** loose parts below `Workspace.FallenPartsDestroyHeight` are removed, and models that become empty with them. `FallHeightEnabled` switches this off. In Roblox, scripts may only read these two; on Aordos they may set them, because there is no properties window.

**Dying:** the joints break and every body part becomes a loose part, with the speed the character had. `Humanoid.BreakJointsOnDeath = false` prevents that. A character also dies when its neck joint or head is gone, unless `RequiresNeck` is false.

**Parts:** `CFrame`, `Position`, `Orientation`, `Rotation`, `Size`, `Color`, `Transparency` (visible or, from 0.98, invisible), `Material` (only `Neon` shows: it glows), `Anchored`, `CanCollide`, `CanTouch`, `CanQuery`, `Material`, `Touched`, `TouchEnded`, `GetPivot`, `PivotTo`, `GetTouchingParts`.

**Workspace:** `Raycast` with `RaycastParams`, `GetPartBoundsInBox`, `Gravity`, `FallenPartsDestroyHeight`, `CurrentCamera`, `SignalBehavior`.

**Humanoid:** `Health`, `MaxHealth`, `WalkSpeed`, `JumpPower`, `JumpHeight`, `UseJumpPower`, `Jump`, `AutoRotate`, `HipHeight`, `PlatformStand`, `MoveDirection`, `FloorMaterial`, `Move`, `MoveTo`, `TakeDamage`, `GetState`, `Died`, `HealthChanged`, `StateChanged`, `Jumping`, `FreeFalling`, `MoveToFinished`, `Touched`.

**Types:** `Vector3`, `Vector2`, `CFrame`, `Color3`, `Enum`, `Random`, `TweenInfo`, `RaycastParams`, `RaycastResult`, and the whole `task` library.

**On the screen:** an `IntValue`, `NumberValue` or `StringValue` in a `leaderstats` folder of the player shows up in the top right corner. `print` shows for five seconds.

The exact list is the table in `src/engine/objects/classes.cpp` and the methods at the end of `src/engine/script/library.cpp`.

## Different from Roblox
Aordos says so when a script uses something it does not have: unknown classes, services and members raise an error, and properties without effect write a message once.

- All loose parts have the same friction, bounce and weight per stud, whatever their `Material`. Springs, hinges and other constraints are missing.
- No meshes, textures, materials, lights, shadows, fog or partly transparent parts yet: `Transparency` below 0.98 is drawn solid.
- No `ScreenGui`, sound, particles, teams or data stores yet.
- For a third of a second after an explosion, the parts it threw only bump into anchored parts. Otherwise the middle of a wall would be held back by its own pieces.
- `Touched` fires for characters and loose parts, not between two anchored parts, as in Roblox. For parts that do not collide it is exact for boxes and balls and close for the other shapes.
- A property such as `ObjectValue.Value` or `Player.Character` does not keep a removed object alive.
- `Clone` of a service gives `nil`. One old level says `script.Parent:clone()` in the Workspace; once, that made a second copy of everything.
- `Workspace.Terrain` from a place file is there and holds what is welded to it, but nobody can see or touch it: Aordos has no voxel terrain.
- When a model is taken out of the game (`Parent = nil`), the scripts in it stop after 5 seconds, and start anew if it comes back. In Roblox they go on for ever, but here the memory is small. `Destroy` stops them at once, as in Roblox. A script that takes only itself out goes on.
- `CurrentCamera`, `Part0`, `Part1`, `PrimaryPart` and `Player.Character` refuse objects of the wrong class.
- Things in a place file that touch something start at rest, and only move when something disturbs them.
- Ladders and trusses cannot be climbed yet, seats do not hold anybody, and vehicles do not drive.
- `RaycastParams` takes up to 32 objects.
- A module cannot wait while it loads.

## Limits and speed
| | |
|---|---|
| Luau memory | 2 MB per game |
| Objects and parts | 4.5 MB together, and 5.2 MB together with Luau. Pirate's Heaven, with 12,981 parts and 20,460 objects, needs 3.8 MB (measured on the PC, with the sizes of the GIGA) |
| Parts in the Workspace | 16,384 |
| Objects | 65,520 |
| One script without waiting | 2 seconds, then it is stopped |
| Events that cause each other | 10 deep |

Measured on the GIGA, 29 December 2026:

| | |
|---|---|
| Brick Battle: 299 parts, 256 in view (1 January 2027) | 16 ms in the slowest view while it is calm, so 50.9 pictures a second. In a fight mostly 25.5; the worst moment of a minute of non-stop explosions was 16.5, with 21 ms of physics for the pieces |
| Crossroads: 1,767 parts, up to 1,149 in view (1 January 2027) | 30 ms, a steady 25.5 pictures a second |
| Haunted Mansion: 2,738 parts, 359 in view | 27 ms, 25.5 |
| Rocket Arena (1,797 parts) and Sword Fight in the Dark (208) | 13 and 9 ms, 50.9 |
| A made-up level with 2,133 parts, up to 887 in view (1 January 2027) | 21 ms, a steady 25.5 pictures a second |
| Sky Steps: 122 parts, 115 in view | 14 ms of the 19.6 ms for one picture, so 50.9 pictures a second |
| Loose parts tumbling at the same time | about 25 at the full 50.9 pictures; 45 took 18 ms, so 25 pictures a second. Parts at rest cost almost nothing |
| Hundreds of loose parts at once | they take turns, so a large collapse runs in slow motion |
| Very many small things in view | the smallest on the screen are left out when a picture would take longer than 39 ms with everything. Large and near things and characters always stay |
| Drawing 300 parts, with the way to the screen | 11.4 ms |
| Drawing 1000 parts, with the way to the screen | 19.7 ms |
| `Instance.new("Part")` | 15 to 37 microseconds |
| Setting `Parent` | 11 to 15 |
| Setting a property | 4 |
| Reading `part.Position.X` | 3 |
| Adding and multiplying `Vector3` | 0.6 |
| `CFrame * CFrame.Angles(...)` | 11 |

### The classic levels
Measured on the GIGA on 2 January 2027 with `aordos.ps1 test levels`: 26 seconds of walking in circles, jumping and using every tool. Memory is the most that was needed.

| Level | Parts | Opens in | Pictures a second | At the slowest | Engine | Luau |
|---|---|---|---|---|---|---|
| Pirates Heaven | 12,974 | 1.1 s | 25.5 | 25.5 | 3825 KB | 99 KB |
| Lost Thoughts Fortress | 9,577 | 1.0 s | 25.5 | 25.5 | 3031 KB | 134 KB |
| Ninjas vs. Samurai | 8,205 | 1.5 s | 20.9 | 17.0 | 2148 KB | 210 KB |
| Wishing Castle | 8,204 | 1.1 s | 22.5 | 16.6 | 2843 KB | 175 KB |
| World Headquarters | 8,083 | 2.3 s | 25.4 | 24.4 | 2402 KB | 336 KB |
| Four Towers | 7,913 | 1.1 s | 16.9 | 16.6 | 2443 KB | 205 KB |
| Eagles Castle | 7,820 | 0.7 s | 25.0 | 19.4 | 2193 KB | 96 KB |
| Vacation Sim | 7,769 | 2.6 s | 25.4 | 25.0 | 2858 KB | 1140 KB |
| Roblox HQ 2.0 | 6,643 | 0.8 s | 25.5 | 25.5 | 1668 KB | 531 KB |
| Elemental Lake | 4,968 | 1.1 s | 37.4 | 14.9 | 1880 KB | 479 KB |
| Haunted Mansion | 2,738 | 0.6 s | 25.2 | 20.6 | 1103 KB | 319 KB |
| Chaos Canyon | 2,101 | 0.7 s | 25.5 | 25.5 | 957 KB | 252 KB |
| Crossroads | 1,766 | 0.8 s | 23.4 | 17.0 | 844 KB | 286 KB |
| Timmy and the Killbots | 1,000 | 0.3 s | 25.5 | 25.5 | 499 KB | 458 KB |

- After an explosion in a large level one picture comes late: working out what still holds together takes 35 to 75 ms.
- World Headquarters has 936 loose parts. It needs about 10 seconds until they lie still, and is slower until then.

## Tests
`aordos.ps1 test games` runs `tests/games/selftest.luau`, which checks 88 things against Roblox's behaviour, `tests/games/classics.luau` with 39 for old levels, and nine games that misbehave on purpose. Add a check to the self-test for everything new.
