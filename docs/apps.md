# Making an Aordos app
An app is one Luau text file. Aordos compiles it on the GIGA when you open it. Working examples: `firmware/aordos/apps`.

```lua
--@name Hello
--@color #E8622C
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
To make it a permanent part of Aordos, put the file in `firmware/aordos/apps` and run `aordos.ps1 run`. Once the SD card reader is wired, apps will live there instead.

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
| `screen.alpha(amount)` | how solid the shapes after it are, from 0 to 1. Goes back to 1 for every picture |
| `screen.rect(x, y, width, height, color, radius?)` | `radius` rounds the corners |
| `screen.circle(x, y, radius, color)` | |
| `screen.line(x1, y1, x2, y2, color, thickness?)` | |
| `screen.text(text, x, y, color, size?, align?)` | size `"small"`, `"normal"`, `"large"` or `"huge"` (digits only); align `"left"`, `"center"`, `"right"` |
| `screen.textSize(text, size?)` | returns width and height |
| `screen.icon(appId, x, y, scale, color)` | the 12x12 icon of an app |

**Colours:** `Color3.new`, `Color3.fromRGB`, `Color3.fromHex`, `Color3.fromHSV`. The same type as in Roblox, with `.R`, `.G`, `.B`, `:Lerp`, `:ToHSV` and `:ToHex`.

## Time and system
| Command | |
|---|---|
| `task.spawn`, `task.delay`, `task.defer`, `task.cancel`, `task.wait` | as in Roblox. `task.wait` only works inside `task.spawn` or `task.delay` |
| `system.clock()` | seconds since 1970 in local time, or `nil` if the clock is not set. Use it with `os.date("!%H:%M", ...)` |
| `system.open(appId, argument?)`, `system.home()` | switches apps; the text in `argument` is given to `app.start` |
| `system.apps()`, `system.games()` | list of apps, or of 3D games, with `id`, `name`, `color` |
| `system.info()` | memory, storage and speed |
| `print(...)` | shows up on the PC with `aordos.ps1 log` |

The normal Luau libraries work: `math`, `string`, `table`, `coroutine`, `buffer`, `vector`, `os.date` and so on.

## Running a 3D game inside an app
The Worlds app does this with the `engine` library; see `firmware/aordos/apps/worlds.luau`. `engine.open(gameId)`, `engine.update(dt)`, `engine.input(event)`, `engine.close()`, `engine.state()` for controls, health and leaderstats, `engine.message(n)`, `engine.numbers()`.

`engine.draw(shapes?)` draws the world. The optional function may draw shapes into the 3D picture before it is enlarged, which costs a quarter of the time. Text and icons come after `engine.draw`.

## Lines at the top of the file
| Line | |
|---|---|
| `--@name Pong` | the name under the icon |
| `--@color #E8622C` | the colour of the tile |
| <code>--@&#124;.##.........</code> | twelve of these, twelve characters each, draw the icon. `#` is filled |
| `--@fullscreen` | hides the status bar. Swipe down from the top edge to bring it back |
| `--@hidden` | not shown on the home screen |

## Limits
- 2 MB of memory per app.
- One call into the app may take 2 seconds, then Aordos stops it.
- A mistake shows the error screen with the line number. `aordos.ps1 test` checks this with 18 apps that misbehave on purpose. If an app still manages to crash the GIGA, Aordos restarts and names the app.
- Very long scripts are refused when compiling them takes more than 3 MB. 3,300 lines worked, 5,200 lines with a function each did not.
