--@name Home
--@fullscreen
--@hidden
-- The home screen: clock on the left, apps on the right.

local app = {}

local BLUE = Color3.fromHex("#2448D8")
local PAPER = Color3.fromHex("#F5EFE1")
local SOFT = Color3.fromHex("#A9BAF5")
local TILE, GAP, COLUMNS = 120, 20, 3
local LEFT, TOP, ROW = 376, 40, 186

local tiles = {}
local pressed = nil -- the tile under the finger

function app.start()
	for i, info in system.apps() do
		local column, row = (i - 1) % COLUMNS, (i - 1) // COLUMNS
		table.insert(tiles, { info = info, x = LEFT + column * (TILE + GAP), y = TOP + row * ROW })
	end
end

local function tileAt(x, y)
	for _, tile in tiles do
		if x >= tile.x and x < tile.x + TILE and y >= tile.y and y < tile.y + TILE + 34 then
			return tile
		end
	end
	return nil
end

function app.input(event)
	if event.kind == "touchDown" then
		pressed = tileAt(event.x, event.y)
	elseif event.kind == "touchMove" then
		if pressed and tileAt(event.x, event.y) ~= pressed then pressed = nil end
	elseif event.kind == "touchUp" then
		if pressed then system.open(pressed.info.id) end
		pressed = nil
	end
end

function app.draw()
	screen.clear(BLUE)

	local now = system.clock()
	screen.text(if now then os.date("!%H:%M", now) else "--:--", 36, 30, PAPER, "huge")
	if now then
		screen.text(os.date("!%A", now), 42, 146, PAPER)
		screen.text(os.date("!%d %B %Y", now), 42, 178, SOFT)
	else
		screen.text("Clock not set", 42, 146, SOFT)
	end
	screen.text("Aordos", 42, 384, PAPER, "large")
	screen.text("2.0", 200, 400, SOFT)

	for _, tile in tiles do
		local inset = if tile == pressed then 5 else 0
		screen.rect(tile.x + inset, tile.y + inset, TILE - 2 * inset, TILE - 2 * inset, tile.info.color, 28)
		screen.icon(tile.info.id, tile.x + 24, tile.y + 24, 6, PAPER)
		screen.text(tile.info.name, tile.x + TILE / 2, tile.y + TILE + 6, PAPER, "small", "center")
	end
end

return app
