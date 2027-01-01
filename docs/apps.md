# Making an Aordos app
An app is one Luau text file. Aordos compiles it on the GIGA when you open it. Working examples: `firmware/aordos/apps`.

```lua
--@name Hello
--@color #E8622C
--@part Block 0,2,0 4,4,4 #E8622C
--@part Ball 0,5,0 2,2,2 #FFD45C 0,0,0 glow
local app = {}
local x, y = 400, 200

function app.input(event)
	if event.kind == "touchDown" or event.kind == "touchMove" then
		x, y = event.x, event.y
	end
end

function app.draw()
	screen.clear(Color3.fromHex("#12172B"))
	screen.circle(x, y, 40, Color3.fromRGB(245, 239, 225))
	screen.text("Hello from Aordos", screen.width / 2, 20, Color3.new(1, 1, 1), "large", "center")
end

return app
```

Try it on the GIGA without uploading the firmware. It stays until the next restart:
```powershell
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 push hello.luau
```
To keep it, also without power:
```powershell
powershell -ExecutionPolicy Bypass -File tools\aordos.ps1 put hello.luau
```
It then lies in the folder `mine` on the GIGA's built-in chip. `aordos.ps1 do "files remove mine/hello.luau"` takes it away again.

## Where apps and games live
Home and System are part of the program, so Aordos always starts. Everything else is a file on the built-in chip, in one of two folders:

| Folder | |
|---|---|
| `system` | Aordos' own apps, games, levels and pictures. `aordos.ps1 sync` makes it equal to `firmware/aordos/apps`, `games` and `pictures`, and sends only what changed. `run` and `upload` do that too |
| `mine` | your own files, sent with `put`. No tool deletes them by itself; only `files setup again` erases everything |

- `NAME.luau` is an app or a game, `NAME.rbxl` a Roblox level. Both with the same name go together: the `.luau` is the game's card. A level also works alone. `put` sends both if they lie beside each other.
- Names have up to 15 characters: small letters, digits, `-` and `_`. `put` refuses other names instead of changing them, so one file never replaces another by mistake.
- A file in `mine` takes the place of one with the same name in `system`, but never of Home or System. A game cannot have the name of one of Aordos' own apps.
- An app that you tried with `push` makes room as soon as you store a newer one with `put` or `sync`.
- At the start Aordos reads only the lines at the top of each file. The rest is read when you open it, and checked: a damaged file gives an error, not a crash. `sync` replaces damaged files in `system`. A damaged file in `mine` has to be removed by you, and until then saving other files may fail.
- If a sync is cut off in the middle, System says so, and the next `sync` does the rest.

## The functions Aordos calls
All are optional. The file must end with `return app`.

| Function | When |
|---|---|
| `app.start()` | once, when the app opens |
| `app.update(dt)` | before every picture; `dt` is the time since the last one in seconds |
| `app.draw()` | for every picture, about 50 times a second. The old picture is gone, so draw everything |
| `app.input(event)` | for every touch and key |
| `app.stop()` | once, when the app closes. All memory is given back by itself |

**Events:** `event.kind` is `"touchDown"`, `"touchMove"`, `"touchUp"` (with `finger` 1 to 5, `x`, `y`), or `"keyDown"`, `"keyUp"` (with `key`, such as `"a"`, `"space"`, `"left"`). Escape always goes home, so apps never see it.

## Drawing
Positions start at the top left. Edges are smooth, and positions may have decimals.

| Command | |
|---|---|
| `screen.width`, `screen.height` | 800 x 428, or 800 x 480 for a fullscreen app |
| `screen.clear(color)` | fills everything |
| `screen.alpha(amount)` | how solid everything after it is, from 0 to 1. Goes back to 1 for every picture |
| `screen.rect(x, y, width, height, color, radius?)` | `radius` rounds the corners |
| `screen.circle(x, y, radius, color)` | |
| `screen.around(x, y, radius, color)` | fills everything outside a circle |
| `screen.line(x1, y1, x2, y2, color, thickness?)` | |
| `screen.button(text, x, y, width, height, color, pressed?)` | a button that looks the same in all apps |
| `screen.homeButton(pressed?, gray?)`, `screen.onHomeButton(x, y)` | the little planet in the top left corner, for fullscreen apps. Call `system.home()` when a finger goes down and up on it |
| `screen.text(text, x, y, color, size?, align?)` | size `"small"`, `"normal"`, `"large"` or `"huge"` (digits only); align `"left"`, `"center"`, `"right"` |
| `screen.textSize(text, size?)` | returns width and height |
| `screen.icon(appId, x, y, size)` | the icon of an app, 12 to 200 pixels large. The GIGA draws it from the app's model the first time a size is used. An app keeps up to 4 sizes |

**Colours:** `Color3.new`, `Color3.fromRGB`, `Color3.fromHex`, `Color3.fromHSV`. The same type as in Roblox, with `.R`, `.G`, `.B`, `:Lerp`, `:ToHSV` and `:ToHex`.

## Time and system
| Command | |
|---|---|
| `task.spawn`, `task.delay`, `task.defer`, `task.cancel`, `task.wait` | as in Roblox. `task.wait` only works inside `task.spawn` or `task.delay` |
| `system.clock()` | seconds since 1970 in local time, or `nil` if the clock is not set. Use it with `os.date("!%H:%M", ...)` |
| `system.open(appId, argument?)`, `system.home()` | switches apps; the text in `argument` is given to `app.start` |
| `system.apps()`, `system.games()` | list of apps, or of 3D games, with `id`, `name`, `color` |
| `system.info()` | memory, storage and speed. `chipUsed` and `chipSpace` tell how full the built-in chip is; `chipProblem` is a text when its files are missing, otherwise `nil` |
| `system.save(name, value)`, `system.load(name)` | remembers a text (up to 999 characters), a number or `true`/`false` when the power is off. Every app has its own names. Saving `nil` forgets it. Save when something happens, not for every picture: each save wears the memory a little |
| `system.notice(text, seconds?)` | shows a short message above the app's building on the home screen, from then on, for example "I'm hungry" in 5 hours. Up to 40 characters, one per app. `system.notice()` takes it back. It needs the clock |
| `print(...)` | shows up on the PC with `aordos.ps1 log` |

The normal Luau libraries work: `math`, `string`, `table`, `coroutine`, `buffer`, `vector`, `os.date` and so on.

After 3 minutes without a finger or key, Aordos rests: the screen turns black, its light goes off, and the app waits. The first touch only wakes it up and is not given to the app.

## Running a 3D game inside an app
The Worlds app does this with the `engine` library; see `firmware/aordos/apps/worlds.luau`. `engine.open(gameId)`, `engine.update(dt)`, `engine.input(event)`, `engine.close()`, `engine.state()` for controls, health, leaderstats, `tools` (each with `name` and `held`), `text` and `hint`, `engine.equip(number)` to take a tool or put it away, `engine.message(n)`, `engine.numbers()`.

`engine.draw(shapes?)` draws the world. The optional function may draw shapes into the 3D picture before it is enlarged, which costs a quarter of the time. Text and icons come after `engine.draw`.

## Lines at the top of the file
| Line | |
|---|---|
| `--@name Pong` | the name under the icon |
| `--@color #E8622C` | the colour of the tile |
| `--@part Block 0,2,0 4,4,4 #E8622C` | one part of the app's model, see below |
| `--@fullscreen` | hides the status bar. Swipe down from the top edge to bring it back |
| `--@hidden` | not shown on the home screen |
| `--@by Shedletsky, 2012` | who made it; shown under the name of a game in Worlds |

## The model of an app
Every app has a small 3D model made of parts, as in Roblox. It is the building on the home screen **and** the picture on the icon. Without one, the app gets a crate in its colour.

```
--@part Shape position size #colour [turn] [glow or how solid]
--@part Block 0,5.1,0.3 3.2,2.3,0.3 #10142A -10,0,0
--@part Ball 0.6,3.8,1.6 0.5,0.4,0.5 #4CD07D 0,0,0 glow
```
- Shapes: `Block`, `Ball`, `Cylinder`, `Wedge`, `CornerWedge`. Positions are the middle of the part, in studs. The ground is at y = 0 and the front looks towards +z.
- `turn` is in degrees: around y first, then x, then z. It must be there when `glow` or a number from 0 to 1 follows.
- `--@photo okan-head 0,5.65,0.3 3` adds a picture: its name, the position of its middle, its height, and if needed how it is turned.
- About 7 studs wide and 7 high looks right. At most 60 parts; 10 to 20 are enough. Let parts reach a little into each other, or a thin line can show between them.

## 3D in an app
The `stage` library draws 3D at full size with smooth edges. The home screen is made with it. For games with physics and scripts, use Worlds instead.

| Command | |
|---|---|
| `stage.group(parent?)` | a new group. Moving a group moves everything in it, also the groups inside it |
| `stage.part(group, shape, position, size, color, turn?, solid?, glows?)` | adds a part and returns its number. Positions and sizes are `vector.create(x, y, z)` |
| `stage.model(appId, parent?)` | a new group with the model of an app |
| `stage.photo(group, name, position, height, turn?)` | puts a picture into the scene; other things can stand in front of it. Returns the part and the width. When it stands upright and one of its pixels is about one on the screen, it is shown perfectly sharp |
| `stage.mesh(group, corners, faces, colors)` | your own shape: a list of vectors, a list of faces with 3 to 8 corner numbers each, and a colour for every face. Corners go anticlockwise seen from outside. Up to 700 corners. It is drawn before everything else, so use it for scenery |
| `stage.move(group, position, turn?, size?)` | |
| `stage.show(group, on)` | |
| `stage.paint(part, color, solid?, glows?)` | |
| `stage.resize(part, size)` | |
| `stage.close()` | everything on the stage is gone. Needed before a game opens, because the engine uses the same memory |
| `stage.sky(above, atTheHorizon)`, `stage.light(towardsTheSun, colorInTheShade, colorOfTheSun)` | |
| `stage.camera(eye, target, angle?)` | |
| `stage.backdrop(group)` | draws this group once and uses the finished picture from then on, so a room full of details costs almost nothing. Where nothing moves in front of it, the graphics unit even does the work alone. Everything else must be in front of it. Call it again when something in it has changed, or after `stage.gray`. In quick pictures it is a little softer |
| `stage.gray(amount)` | 0 = in colour, 1 = the whole scene in black and white |
| `stage.draw(quick?)` | draws it all over the whole screen. Everything else comes after it. With `true` it draws only every second column and doubles it, in little more than half the time: use that while things move fast |
| `stage.find(group, position?)` | where a point of a group is on the screen: x, y and the distance |

## Pictures
Pictures are ordinary JPEG files ("baseline", not "progressive"), read by the GIGA itself. Put `name.jpg` into `firmware/aordos/pictures` and run `aordos.ps1 sync`. If some of it should be see-through, add `name-mask.jpg` of the same size: white is solid, black is see-through. `tools/make-picture.ps1` cuts, shrinks and saves both from a PNG or WebP with transparency. Keep them small, because reading a large one takes time: Okan at 233x330 is 16 KB.

## Limits
- 2 MB of memory per app.
- One call into the app may take 2 seconds, then Aordos stops it.
- A mistake shows the error screen with the line number. `aordos.ps1 test` checks this with 19 apps, most of which misbehave on purpose. If an app still manages to crash the GIGA, Aordos restarts and names the app.
- Very long scripts are refused when compiling them takes more than 3 MB. 3,300 lines worked, 5,200 lines with a function each did not.
