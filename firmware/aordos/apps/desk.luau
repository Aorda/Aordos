--@name Desk
--@color #2C7BB6
--@fullscreen
--@part Block 0,1.9,0 6.2,0.4,3.6 #C98A4B
--@part Block -2.7,0.9,1.3 0.4,1.8,0.4 #A8632E
--@part Block 2.7,0.9,1.3 0.4,1.8,0.4 #A8632E
--@part Block -2.7,0.9,-1.3 0.4,1.8,0.4 #A8632E
--@part Block 2.7,0.9,-1.3 0.4,1.8,0.4 #A8632E
--@part Cylinder -0.5,4,0.1 0.6,3.4,3.4 #2C7BB6 90,0,0
--@part Cylinder -0.5,4,0.35 0.3,2.8,2.8 #F5EFE1 90,0,0
--@part Block -0.5,4.5,0.55 0.22,1.2,0.1 #141828
--@part Block -0.1,4,0.55 0.9,0.2,0.1 #D8432F
--@part Cylinder -1.5,5.9,0.1 0.5,1.1,1.1 #FFC93C 0,0,40
--@part Cylinder 0.5,5.9,0.1 0.5,1.1,1.1 #FFC93C 0,0,-40
--@part Cylinder 2.2,2.6,0.4 1,0.9,0.9 #D8432F 0,0,90
--@part Ball 2.2,3.6,0.4 1.5,1.5,1.5 #4CB86A
--@part Block -2.5,2.25,0.7 1,0.3,1.3 #5B4BD6 15,0,0
-- A clock for the desk: focus timer, weather, messages from the PC, and how many people play your Roblox games.

local ui = system.library("ui")
local C = ui.colors
local app = {}
local BLUE, TILE, LINE = Color3.fromHex("#4FA3E0"), Color3.fromHex("#1B2340"), Color3.fromHex("#323C62")
local FOCUS, BREAK = "Focus is over. Time for a break!", "The break is over."

---------------------------------------------------------------- Focus timer: an ordinary timer of Aordos, so it rings in every app

local LENGTHS = { 15, 25, 50 }
local length = system.load("length") or 25
local function today() return os.date("!%Y-%m-%d", system.clock() or 0) end
local function rounds() local day, n = string.match(system.load("rounds") or "", "^(%S+) (%d+)$") return if day == today() then tonumber(n) else 0 end
local running, wasFocus = nil, false -- { id, left, focus }
local function look()
	running = nil
	for _, t in system.timers() do
		if t.text == FOCUS or t.text == BREAK then running = { id = t.id, left = t.left, focus = t.text == FOCUS } end
	end
	if wasFocus and not running then system.save("rounds", today() .. " " .. rounds() + 1) end -- it rang while this app was open
	wasFocus = running ~= nil and running.focus
end
local function stopTimer() wasFocus = false if running then system.cancelTimer(running.id) running = nil end end

---------------------------------------------------------------- From the internet

local place = nil -- { name, lat, lon }
local weather, weatherAt = nil, -1e9
local games, players, gamesAt = {}, {}, -1e9 -- the numbers of the games, and what Roblox says about them
local problem = nil
for id in string.gmatch(system.load("games") or "", "%d+") do table.insert(games, id) end
do
	local name, lat, lon = string.match(system.load("place") or "", "^(.-)|(%-?[%d.]+)|(%-?[%d.]+)$")
	if name then place = { name = name, lat = lat, lon = lon } end
end
local SKY = { [0] = "clear", [1] = "mostly clear", [2] = "some clouds", [3] = "cloudy", [45] = "fog", [48] = "fog", [71] = "snow", [73] = "snow", [75] = "heavy snow", [77] = "snow", [85] = "snow", [86] = "snow", [95] = "thunderstorm", [96] = "thunderstorm", [99] = "thunderstorm" }
local function sky(code) return SKY[code] or (if code >= 51 and code <= 57 then "drizzle" elseif code >= 61 and code <= 82 then "rain" else "") end

local function askWeather()
	weatherAt = os.clock()
	web.request({ url = "https://api.open-meteo.com/v1/forecast?latitude=" .. place.lat .. "&longitude=" .. place.lon .. "&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min,weather_code&timezone=auto&forecast_days=2" }, function(a)
		local d = a.ok and json.decode(a.body)
		if type(d) == "table" and d.current then
			weather = { night = d.current.is_day == 0, now = d.current.temperature_2m, code = d.current.weather_code, low = d.daily.temperature_2m_min, high = d.daily.temperature_2m_max, codes = d.daily.weather_code }
		end
	end)
end
local function askGames()
	gamesAt = os.clock()
	web.request({ url = "https://games.roblox.com/v1/games?universeIds=" .. table.concat(games, ",") }, function(a)
		local d = a.ok and json.decode(a.body)
		if type(d) ~= "table" or type(d.data) ~= "table" then return end
		for _, g in d.data do
			local p = players[tostring(g.id)] or { history = {} }
			p.name, p.playing, p.visits = (string.gsub(string.gsub(g.name, "[\240-\247][\128-\191]*", ""), "^%s+", "")), g.playing, g.visits
			table.insert(p.history, g.playing)
			if #p.history > 60 then table.remove(p.history, 1) end
			players[tostring(g.id)] = p
		end
	end)
end
local function choosePlace()
	ui.prompt("Weather for which city?", "city", "", "Search", function(name)
		if name == "" then return end
		web.request({ url = "https://geocoding-api.open-meteo.com/v1/search?count=1&format=json&name=" .. string.gsub(name, "[^%w]", function(c) return string.format("%%%02X", string.byte(c)) end) }, function(a)
			local d = a.ok and json.decode(a.body)
			local r = type(d) == "table" and type(d.results) == "table" and d.results[1]
			if not r then ui.ask("Not found", a.error or "There is no city with this name.", { "OK" }) return end
			place = { name = r.name, lat = string.format("%.2f", r.latitude), lon = string.format("%.2f", r.longitude) }
			system.save("place", place.name .. "|" .. place.lat .. "|" .. place.lon)
			weather = nil
			askWeather()
		end)
	end)
end
local function saveGames() system.save("games", table.concat(games, ",")) gamesAt = -1e9 end
local function addGame()
	ui.prompt("Which Roblox game?", "the number in its link", "", "Add", function(text)
		local number = string.match(text, "%d%d%d+")
		if not number then return end
		web.request({ url = "https://apis.roblox.com/universes/v1/places/" .. number .. "/universe" }, function(a)
			local d = a.ok and json.decode(a.body)
			local id = type(d) == "table" and type(d.universeId) == "number" and string.format("%d", d.universeId)
			if not id then ui.ask("Not found", a.error or "Roblox does not know this number. It stands in the link of the game, behind /games/", { "OK" }) return end
			if not table.find(games, id) then table.insert(games, id) saveGames() end
		end)
	end)
end

---------------------------------------------------------------- The screen

local page = "desk"
local stay = system.load("stay") == true
local touched, dim, bright = os.clock(), false, system.brightness()
local function short(n) return if n >= 1e9 then string.format("%.1fB", n / 1e9) elseif n >= 1e6 then string.format("%.1fM", n / 1e6) elseif n >= 1e4 then string.format("%.0fK", n / 1e3) else string.format("%d", n) end

local function weatherSign(code, night, x, y) -- small drawings: sun, moon, cloud, rain, snow, lightning
	if code <= 2 then
		screen.circle(x, y, 15, if night then C.paper else C.yellow)
		if night then screen.circle(x + 7, y - 5, 12, TILE) else for i = 0, 7 do local a = i * math.pi / 4 screen.line(x + math.cos(a) * 20, y + math.sin(a) * 20, x + math.cos(a) * 25, y + math.sin(a) * 25, C.yellow, 3) end end
	end
	if code >= 2 then
		local c = if code == 2 then C.paper else C.dim
		local cy = if code == 2 then y + 8 else y - 4
		screen.circle(x - 11, cy + 3, 9, c) screen.circle(x + 2, cy - 4, 12, c) screen.circle(x + 14, cy + 3, 9, c) screen.rect(x - 12, cy + 2, 27, 10, c)
		if code >= 95 then screen.line(x + 3, y + 10, x - 2, y + 18, C.yellow, 3) screen.line(x - 2, y + 18, x + 4, y + 18, C.yellow, 3) screen.line(x + 4, y + 18, x - 1, y + 26, C.yellow, 3)
		elseif (code >= 71 and code <= 77) or code == 85 or code == 86 then for i = -1, 1 do screen.circle(x + i * 9, y + 18 + math.abs(i) * 4, 2.5, C.white) end
		elseif code >= 51 then for i = -1, 1 do screen.line(x + i * 9 + 2, y + 13, x + i * 9 - 2, y + 22, BLUE, 3) end end
	end
end

local function clockTile(x, y, w, h)
	local t = system.clock()
	screen.rect(x, y, w, h, TILE, 22)
	screen.text(if t then os.date("!%H:%M", t) else "--:--", x + 84, y + 8, C.paper, "huge")
	if t then
		local s = t % 60
		screen.rect(x + 86, y + 118, 262, 5, LINE, 2)
		screen.rect(x + 86, y + 118, math.max(5, 262 * s / 60), 5, BLUE, 2)
		screen.text(os.date("!%d", t), x + w - 24, y + 22, C.paper, "large", "right")
		screen.text(os.date("!%b", t), x + w - 24, y + 76, C.dim, "small", "right")
		screen.text(os.date("!%A", t), x + 86, y + 130, C.dim, "small")
	else screen.text("The clock sets itself with Wi-Fi.", x + 24, y + 130, C.dim, "small") end
	local tapped = ui.touch(x, y + 160, w, h - 160)
	screen.rect(x + 20, y + 162, w - 40, 2, LINE)
	local wy = y + 196
	if not place then screen.text("Tap to choose a city for the weather", x + 24, wy - 13, BLUE, "small")
	elseif not weather then screen.text(place.name .. " ...", x + 24, wy - 13, C.dim, "small")
	else
		weatherSign(weather.code, weather.night, x + 48, wy)
		screen.text(string.format("%.0f°", weather.now), x + 92, wy - 16, C.paper, "normal")
		screen.text(ui.cut(place.name .. ", " .. sky(weather.code), 27), x + 152, wy - 24, C.paper, "small")
		screen.text(string.format("%.0f to %.0f°, tomorrow %.0f to %.0f°", weather.low[1], weather.high[1], weather.low[2], weather.high[2]), x + 152, wy + 1, C.dim, "small")
	end
	if tapped then choosePlace() end
end

local function focusTile(x, y, w, h)
	local tapped, pressed = ui.touch(x, y, w, h)
	screen.rect(x, y, w, h, if pressed then LINE else TILE, 22)
	local cx, cy, r = x + w / 2, y + 104, 84
	local total = if running and not running.focus then 300 else length * 60
	local left = if running then math.min(running.left, total) else total
	local color = if running and not running.focus then C.green else C.orange
	for i = 0, 59 do
		local a = i / 60 * 2 * math.pi - math.pi / 2
		local on = i / 60 < left / total
		screen.line(cx + math.cos(a) * (r - 10), cy + math.sin(a) * (r - 10), cx + math.cos(a) * r, cy + math.sin(a) * r, if on and running then color else LINE, 4)
	end
	local s = math.ceil(left)
	screen.text(string.format("%d:%02d", s // 60, s % 60), cx, cy - 26, C.paper, "large", "center")
	screen.text(if not running then "start" elseif running.focus then "focus" else "break", cx, cy + 20, if running then color else C.dim, "small", "center")
	local n = rounds()
	local by = y + h - 40
	if running then screen.text(if n > 0 then n .. " done today" else "tap to stop", cx, by, C.dim, "small", "center") else
		for i, m in LENGTHS do
			local bx = x + 16 + (i - 1) * (w - 32) / 3
			if ui.touch(bx, by - 10, (w - 32) / 3, 46) then length = m system.save("length", m) tapped = false end
			if length == m then screen.rect(bx + 4, by - 5, (w - 32) / 3 - 8, 34, LINE, 10) end
			screen.text(tostring(m), bx + (w - 32) / 6, by, if length == m then C.paper else C.dim, "small", "center")
		end
	end
	if tapped and ui.finger.y0 < by - 10 or tapped and running then
		if running then stopTimer() else system.timer(length * 60, FOCUS) end
		look()
	end
end

local function gamesTile(x, y, w, h)
	local tapped, pressed = ui.touch(x, y, w, h)
	screen.rect(x, y, w, h, if pressed then LINE else TILE, 22)
	screen.text("Roblox", x + 22, y + 12, C.dim, "small")
	if #games == 0 then
		screen.text("Tap to add your game and", x + 22, y + 62, BLUE, "small")
		screen.text("see how many people play.", x + 22, y + 90, BLUE, "small")
	elseif #games == 1 then
		local p = players[games[1]]
		screen.text(ui.cut(if p then p.name else "...", 27), x + 22, y + 40, C.paper, "small")
		if p then
			screen.text(short(p.playing), x + 22, y + 70, C.green, "large")
			screen.text("playing, " .. short(p.visits) .. " visits", x + 22, y + 126, C.dim, "small")
			local most = 1
			for _, v in p.history do most = math.max(most, v) end
			for i = 2, #p.history do screen.line(x + w - 170 + (i - 2) * 2.5, y + 116 - p.history[i - 1] / most * 36, x + w - 167.5 + (i - 2) * 2.5, y + 116 - p.history[i] / most * 36, C.green, 2.5) end
		end
	else
		for i = 1, math.min(3, #games) do
			local p = players[games[i]]
			local ry = y + 42 + (i - 1) * 38
			screen.text(ui.cut(if p then p.name else "...", 19), x + 22, ry, C.paper, "small")
			if p then screen.text(short(p.playing), x + w - 22, ry - 3, C.green, "normal", "right") end
		end
	end
	if tapped then if #games == 0 then addGame() else page = "games" end end
end

local function messagesTile(x, y, w, h)
	local tapped, pressed = ui.touch(x, y, w, h)
	screen.rect(x, y, w, h, if pressed then LINE else TILE, 22)
	screen.text("From your PC", x + 22, y + 12, C.dim, "small")
	local all = system.messages()
	if #all == 0 then
		screen.text("No messages. Send one with", x + 22, y + 62, C.paper, "small")
		screen.text("aordos.ps1 notify \"text\"", x + 22, y + 90, BLUE, "small")
	end
	local ry = y + 42
	for i, m in all do
		local lines = ui.wrap(m.text, 22)
		if ry + 26 > y + h - 8 then break end
		if m.at then screen.text(os.date("!%H:%M", m.at), x + 22, ry, C.dim, "small") end
		for k = 1, if i == 1 then math.min(2, #lines) else 1 do
			if ry + 26 <= y + h - 4 then screen.text(if k == 2 and #lines > 2 or i > 1 and #lines > 1 then ui.cut(lines[k] .. "...", 22) else lines[k], x + 92, ry, if i == 1 then C.paper else C.dim, "small") end
			ry += 26
		end
		ry += 6
	end
	if tapped and #all > 0 then page = "messages" end
end

local view = {}
local function header(title)
	screen.rect(0, 0, screen.width, 64, TILE)
	screen.text(title, 84, 16, C.paper, "normal")
	return ui.button("", 10, 6, 64, 52, { flat = true, glyph = "back", text = C.paper })
end
local pages = {}
function pages.desk()
	-- After a while everything moves by a few pixels, so that no edge burns into the screen
	local k = if dim then (os.clock() // 60) % 4 else 0
	local ox, oy = ({ 0, 4, 4, 0 })[k + 1], ({ 0, 0, 4, 4 })[k + 1]
	clockTile(14 + ox, 14 + oy, 502, 236)
	focusTile(528 + ox, 14 + oy, 254, 236)
	gamesTile(14 + ox, 262 + oy, 378, 160)
	messagesTile(404 + ox, 262 + oy, 378, 160)
	if not dim then
		screen.homeButton(select(2, ui.touch(0, 0, 84, 84)))
		if ui.touch(14, 430, 400, 48) then stay = not stay system.save("stay", stay) end
		ui.glyph(if stay then "check" else "close", 34, 451, if stay then C.green else C.dim, 16)
		screen.text("Stay on", 54, 438, if stay then C.paper else C.dim, "small")
		if problem then screen.text(problem, 782, 438, C.dim, "small", "right") end
	end
end
function pages.games()
	local y0, s = ui.scroll(view, 0, 64, 800, 416, #games * 76 + 100)
	for i, id in games do
		local p, y = players[id], y0 + 12 + (i - 1) * 76
		if ui.button("", 720, y + 4, 60, 60, { flat = true, glyph = "trash", text = C.paper }) then
			ui.ask("Remove this game?", if p then p.name else "", { "Keep it", "Remove" }, function(n) if n == 2 then table.remove(games, i) saveGames() if #games == 0 then page = "desk" end end end, true)
		end
		ui.row(if p then p.name else "...", if p then short(p.visits) .. " visits" else nil, 20, y, 690, 68, { card = TILE, ink = C.paper, soft = C.dim, right = if p then short(p.playing) .. " playing" else nil })
	end
	if #games < 8 and ui.button("Add a game", 20, y0 + 16 + #games * 76, 200, 58, { glyph = "plus", glyphSize = 16 }) then addGame() end
	ui.endScroll(s, C.dim)
	if header("Roblox games") then page = "desk" end
end
function pages.messages()
	local all, height = system.messages(), 20
	for _, m in all do m.lines = ui.wrap(m.text, 52) height += #m.lines * 26 + 30 end
	local y, s = ui.scroll(view, 0, 64, 800, 416, height)
	y += 12
	for _, m in all do
		local h = #m.lines * 26 + 20
		screen.rect(20, y, 760, h, TILE, 14)
		if m.at then screen.text(os.date("!%H:%M", m.at), 40, y + 10, C.dim, "small") end
		for i, l in m.lines do screen.text(l, 124, y + 10 + (i - 1) * 26, C.paper, "small") end
		y += h + 10
	end
	ui.endScroll(s, C.dim)
	if header("From your PC") then page = "desk" end
end

local nextLook, onHome = 0, false
function app.start() look() end
function app.update()
	local t = os.clock()
	if t < nextLook then return end
	nextLook = t + 0.2
	look()
	local net = web.state()
	problem = if net.online then nil elseif net.wifi == "joining" then "joining the Wi-Fi" else "no internet"
	if net.online then
		if place and t - weatherAt > (if weather then 900 else 60) then askWeather() end
		if #games > 0 and t - gamesAt > 60 then askGames() end
	end
	if stay then
		system.stayAwake()
		if not dim and t - touched > 180 then dim = true bright = system.brightness() system.brightness(math.min(bright, 0.3)) page = "desk" end
	end
end
function app.input(e)
	touched = os.clock()
	if dim then
		if e.kind == "touchUp" or e.kind == "keyDown" then dim = false system.brightness(bright) end
		return -- this touch only makes it bright again
	end
	if page == "desk" and not ui.asking() then
		if e.kind == "touchDown" then onHome = screen.onHomeButton(e.x, e.y) elseif e.kind == "touchUp" and onHome and screen.onHomeButton(e.x, e.y) then system.home() return end
	end
	ui.input(e)
end
function app.draw()
	ui.begin()
	screen.clear(C.night)
	pages[page]()
	ui.finish()
end

return app
