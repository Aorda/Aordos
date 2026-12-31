--@name Home
--@fullscreen
--@hidden
-- The home screen is a small planet, and every app is a building on it.
-- Touch: swipe to roll the planet, tap a building to go in, swipe up to see all apps.
-- Keyboard: left and right walk, enter goes in, up shows all apps, and typing a name finds an app.

local app = {}

local OWNER = "Arda"
local PAPER = Color3.fromHex("#F5EFE1")
local INK = Color3.fromHex("#141828")

local RADIUS = 20 -- of the planet, in studs
local STEP = 28 -- degrees between two apps
local SWIPE = 250 -- pixels from one app to the next
local LEAVE = 0.34 -- seconds from tapping an app to opening it

local apps = system.apps()
local vec = vector.create
local function mix(a, b, t) return a + (b - a) * t end
local function rgb(hex) return Color3.fromHex(hex) end
local function shade(color, amount) return Color3.new(color.R * amount, color.G * amount, color.B * amount) end

local random = 7
local function dice(from, to) -- not math.random, so it is the same planet every time
	random = (random * 1103515245 + 12345) % 2147483648
	return from + (to - from) * (random / 2147483648)
end

---------------------------------------------------------------- Things on the planet

local lamps, windows = {}, {} -- they light up at night
local LEAVES = { rgb("#2F9E57"), rgb("#3DAE55"), rgb("#58B947"), rgb("#F08A4B") }

local function part(group, shape, x, y, z, sx, sy, sz, color, turn, solid, glows)
	return stage.part(group, shape, vec(x, y, z), vec(sx, sy, sz), color, turn, solid, glows)
end
local UPRIGHT = vec(0, 0, 90) -- cylinders lie on their side, as in Roblox
local function shadow(group, size) part(group, "Cylinder", 0, 0.06, 0, 0.05, size, size, INK, UPRIGHT, 0.25, true) end

local function tree(group)
	shadow(group, 2.4)
	part(group, "Cylinder", 0, 0.9, 0, 2, 0.45, 0.45, rgb("#8A5A34"), UPRIGHT)
	local leaf = LEAVES[math.floor(dice(1, 4.4))]
	part(group, "Ball", 0, 2.5, 0, 2.4, 2.4, 2.4, leaf)
	part(group, "Ball", 0.3, 3.6, 0.1, 1.6, 1.6, 1.6, shade(leaf, 1.12))
end
local function pine(group)
	shadow(group, 2.2)
	part(group, "Cylinder", 0, 0.5, 0, 1.2, 0.4, 0.4, rgb("#7A4E30"), UPRIGHT)
	for i = 0, 1 do part(group, "Ball", 0, 1.7 + i * 1.3, 0, 2.5 - i * 0.8, 2.4 - i * 0.2, 2.5 - i * 0.8, shade(rgb("#24835A"), 1 + i * 0.16)) end
end
local function rock(group)
	part(group, "Ball", 0, 0.2, 0, 1.8, 1.2, 1.4, rgb("#9AA3B5"))
	part(group, "Ball", 0.9, 0.1, 0.3, 0.9, 0.7, 0.8, rgb("#B3BBCB"))
end
local function house(group)
	shadow(group, 3)
	part(group, "Block", 0, 0.8, 0, 2, 1.7, 1.8, rgb("#F5E6CC"))
	part(group, "Wedge", 0, 2.1, -0.55, 2.4, 1, 1.1, rgb("#D8503F"))
	part(group, "Wedge", 0, 2.1, 0.55, 2.4, 1, 1.1, rgb("#D8503F"), vec(0, 180, 0))
	table.insert(windows, part(group, "Block", 0.45, 0.95, 0.9, 0.55, 0.55, 0.1, PAPER))
	part(group, "Block", -0.45, 0.5, 0.9, 0.55, 1, 0.1, rgb("#8A5A34"))
end
local function lamp(group)
	part(group, "Cylinder", 0, 1, 0, 2, 0.16, 0.16, rgb("#4A5070"), UPRIGHT)
	table.insert(lamps, part(group, "Block", 0, 2.15, 0, 0.5, 0.5, 0.5, PAPER, vec(45, 45, 0)))
end

-- A ball with its poles in front and behind, so it can roll sideways. paint(ring, i) gives the colour of a face
local function ball(group, radius, rings, around, paint)
	local corners, faces, colors = {}, {}, {}
	for _, ring in rings do
		local p = math.rad(ring)
		for i = 0, around - 1 do
			local a = i / around * 2 * math.pi
			table.insert(corners, vec(math.sin(a) * math.cos(p) * radius, math.cos(a) * math.cos(p) * radius, math.sin(p) * radius))
		end
	end
	for r = 1, #rings - 1 do
		for i = 0, around - 1 do
			local j, low, high = (i + 1) % around, (r - 1) * around + 1, r * around + 1
			table.insert(faces, { low + i, high + i, high + j, low + j })
			table.insert(colors, paint(r, i))
		end
	end
	return stage.mesh(group, corners, faces, colors)
end

-- Where something stands: along is the way around the planet, side is towards the viewer (both in degrees)
local function ground(along, side, height)
	local a, s, r = math.rad(along), math.rad(side), RADIUS + (height or 0)
	return vec(math.sin(a) * math.cos(s) * r, math.cos(a) * math.cos(s) * r, math.sin(s) * r)
end

---------------------------------------------------------------- Building it all

local planet, stars, sun, moon
local clouds, buildings = {}, {}
local you, head, arms, legs

local function build()
	planet = stage.group()
	local GRASS, MEADOW, SAND, WATER = rgb("#5DBB63"), rgb("#7CCB5E"), rgb("#EBD49A"), rgb("#3F9BDC")
	ball(planet, RADIUS, { -40, -24, -11, 0, 10.5, 16.5, 24, 34, 46, 62, 80, 89.9 }, 36, function(ring, i) -- its back is never seen
		local color = if (i * 7 + ring * 3) % 5 < 2 then MEADOW else GRASS
		if ring == 5 then color = SAND -- the path in front of the buildings
		elseif (ring >= 7 and math.sin(i * 0.52 + ring * 0.9 + 1.8) > 0.55) or (ring == 1 and math.sin(i * 0.35) > 0.4) then color = WATER end
		return shade(color, dice(0.93, 1.04))
	end)
	for i = 0, 27 do
		local thing = stage.group(planet)
		local make = if i % 9 == 4 then house elseif i % 7 == 3 then rock elseif i % 3 == 0 then pine else tree
		make(thing)
		local along, side = i * 360 / 28 + dice(-3, 3), if i % 5 < 2 then dice(26, 40) else dice(-28, -15)
		stage.move(thing, ground(along, side), vec(side, dice(-40, 40), -along), dice(0.75, 1.15))
	end
	for i = 0, 11 do
		local post = stage.group(planet)
		lamp(post)
		stage.move(post, ground(i * 30 + 14, 9), vec(9, 0, -i * 30 - 14))
	end

	for i, info in apps do
		local whole = stage.group()
		part(whole, "Cylinder", 0, 0.02, 0, 0.5, 8.4, 7.4, rgb("#D9CDB4"), UPRIGHT)
		stage.move(stage.model(info.id, whole), vec(0, 0.25, 0), nil, 0.9)
		buildings[i] = { info = info, group = whole, shown = false, away = 0 }
	end

	you = stage.group()
	part(you, "Cylinder", 0, 0.06, 0, 0.05, 1.5, 1.5, INK, UPRIGHT, 0.3, true)
	part(you, "Block", 0, 1.55, 0, 1, 1.05, 0.5, rgb("#2448D8"))
	head = stage.group(you)
	part(head, "Block", 0, 0.32, 0, 0.66, 0.62, 0.62, rgb("#FFCF4A"))
	for side = -1, 1, 2 do part(head, "Block", side * 0.15, 0.4, 0.31, 0.09, 0.17, 0.04, INK, nil, 1, true) end
	part(head, "Block", 0, 0.17, 0.31, 0.26, 0.05, 0.04, INK, nil, 1, true) -- a smile
	for side = -1, 1, 2 do part(head, "Block", side * 0.15, 0.2, 0.31, 0.06, 0.06, 0.04, INK, nil, 1, true) end
	stage.move(head, vec(0, 2.08, 0))
	local function limb(color, width) -- hangs from its upper end
		local group = stage.group(you)
		part(group, "Block", 0, -0.48, 0, width, 1, 0.46, color)
		return group
	end
	arms = { limb(rgb("#FFCF4A"), 0.42), limb(rgb("#FFCF4A"), 0.42) }
	legs = { limb(rgb("#2E8B57"), 0.46), limb(rgb("#2E8B57"), 0.46) }

	stars = stage.group()
	for _ = 1, 32 do
		local size = dice(0.16, 0.42)
		part(stars, "Block", dice(-60, 60), dice(-4, 44), -70, size, size, 0.1, Color3.new(1, 1, dice(0.75, 1)), vec(0, 0, 45), dice(0.5, 1), true)
	end
	sun = stage.group()
	stage.paint(ball(sun, 5, { 0, 30, 60, 89.9 }, 24, function() return rgb("#FFE9A0") end), PAPER, 1, true)
	moon = stage.group()
	stage.paint(ball(moon, 4.2, { 0, 25, 50, 75, 89.9 }, 20, function(ring, i)
		return shade(rgb("#F2EFE6"), if (i * 5 + ring * 3) % 7 < 2 then 0.88 else dice(0.96, 1))
	end), PAPER, 1, true)
	for i = 1, 3 do
		local group = stage.group()
		part(group, "Ball", 0, 0.4, 0, 5.6, 3.8, 3, PAPER)
		part(group, "Ball", 3, -0.2, 0.6, 4.6, 2.8, 3, PAPER)
		if i ~= 2 then part(group, "Ball", -2.8, -0.3, 0.6, 4, 2.4, 3, PAPER) end
		clouds[i] = { group = group, x = i * 36 - 20, y = dice(4, 10), z = dice(-42, -30), speed = dice(0.5, 1) }
	end
end

---------------------------------------------------------------- The sky follows the clock

-- hour, sky above, sky at the horizon, light in the shade, light of the sun
local NIGHT = { "#080C26", "#2A2F70", Color3.new(0.44, 0.47, 0.72), Color3.new(0.20, 0.22, 0.34) }
local NOON = { "#3A86E0", "#D4EBFA", Color3.new(0.62, 0.64, 0.68), Color3.new(0.44, 0.42, 0.34) }
local DAY = {
	{ 0, NIGHT }, { 5, NIGHT },
	{ 6.7, { "#4460B4", "#FFB08A", Color3.new(0.56, 0.52, 0.62), Color3.new(0.46, 0.33, 0.22) } },
	{ 8.5, NOON }, { 16, NOON },
	{ 18.8, { "#3C4596", "#FF9A62", Color3.new(0.55, 0.48, 0.60), Color3.new(0.46, 0.30, 0.18) } },
	{ 20.5, { "#141A48", "#6A4A92", Color3.new(0.46, 0.46, 0.70), Color3.new(0.22, 0.20, 0.30) } },
	{ 22, NIGHT }, { 24, NIGHT },
}
for _, look in { NIGHT, NOON, DAY[3][2], DAY[6][2], DAY[7][2] } do look[1], look[2] = rgb(look[1]), rgb(look[2]) end

local night = false
local skyAbove, skyBelow = INK, INK
local function paintSky(hour, hasStage)
	local i = 1
	while DAY[i + 1][1] <= hour and i < #DAY - 1 do i += 1 end
	local a, b = DAY[i][2], DAY[i + 1][2]
	local t = (hour - DAY[i][1]) / (DAY[i + 1][1] - DAY[i][1])
	skyAbove, skyBelow = a[1]:Lerp(b[1], t), a[2]:Lerp(b[2], t)
	if not hasStage then return end
	stage.sky(skyAbove, skyBelow)
	stage.light(vec(0.4, 0.75, 0.5), a[3]:Lerp(b[3], t), a[4]:Lerp(b[4], t))
	night = hour < 6 or hour > 20
	stage.show(stars, night)
	stage.show(moon, night)
	stage.show(sun, not night)
	local along = if night then ((hour - 20) % 24) / 10 else (hour - 6) / 14 -- from rising to setting
	stage.move(if night then moon else sun, vec(12 + along * 20, 2 + math.sin(math.clamp(along, 0, 1) * math.pi) * 10.5, -60))
	for _, lit in lamps do stage.paint(lit, if night then rgb("#FFE08A") else PAPER, 1, night) end
	for _, lit in windows do stage.paint(lit, if night then rgb("#FFD45C") else rgb("#6FB7F2"), 1, night) end
	for _, cloud in clouds do stage.show(cloud.group, not night) end
end

local function greeting(now)
	if not now then return "Welcome, " .. OWNER end
	local date, hour = os.date("!%d%m", now), now / 3600 % 24
	if (date == "3112" and hour >= 18) or date == "0101" then return "Happy New Year, " .. OWNER end
	return (if hour < 5 or hour >= 18 then "Good evening, " elseif hour < 12 then "Good morning, " else "Good afternoon, ") .. OWNER
end

---------------------------------------------------------------- Moving around

local flat = false -- true when the planet could not be made: then there is only the page with all apps
local time = 0
local place, speed, target = 0, 0, 0 -- where you are: 0 is the first app, 1 the second, and so on around the planet
local walked, facing = 0, 0 -- for the legs, and the way you look
local arriving, fromSpace = 1, false -- arriving goes from 1 to 0 while the camera flies to its place
local leaving, leavingTime, leavingX, leavingY = nil, 0, 400, 240 -- the app that is being opened

local page, pageOpen = 0, false -- 0 = planet, 1 = all apps
local query, found = "", apps
local chosen, showChosen = 1, false -- in the list of all apps, for the keyboard
local scroll, scrollSpeed = 0, 0

local COLUMNS, TILE, CELL, ROW, TOP = 5, 104, 146, 158, 104
local function cellAt(i) return 35 + (i - 1) % COLUMNS * CELL + (CELL - TILE) / 2, TOP + (i - 1) // COLUMNS * ROW - scroll end
local function furthest() return math.max(0, math.ceil(#found / COLUMNS) * ROW + TOP - 470) end

local function buildingAt(k) -- nil beyond the first or last app, when there are too few to go around the planet
	if #buildings == 0 or (#buildings < 3 and (k < 0 or k >= #buildings)) then return nil end
	return buildings[k % #buildings + 1]
end

function app.start(from)
	flat = from == "!flat"
	if not flat then
		local ok, why = pcall(build)
		if not ok then
			flat = true
			print("Home without the planet: " .. tostring(why))
		end
	end
	for i, info in apps do
		if info.id == from then place, target = i - 1, i - 1 end
	end
	fromSpace = from == nil
	if flat then page, pageOpen, arriving = 1, true, 0 end
end

local function open(info, x, y)
	if leaving then return end
	leaving, leavingTime, leavingX, leavingY = info, 0, x, y
end

local function search(text)
	query = text
	found = {}
	local wanted = string.lower(text)
	for way = 1, 2 do -- first the names that begin with it, then the others
		for _, info in apps do
			local at = string.find(string.lower(info.name), wanted, 1, true)
			if at and (at == 1) == (way == 1) then table.insert(found, info) end
		end
	end
	chosen, scroll = 1, 0
end
local function showPage(on)
	if flat then return end
	pageOpen = on
	scrollSpeed = 0
	if not on then showChosen = false end
	search("")
end

function app.update(dt)
	time += dt
	arriving = math.max(0, arriving - dt / (if fromSpace then 1.7 else 0.5))
	page += ((if pageOpen then 1 else 0) - page) * math.min(1, dt * 11)
	if math.abs(page - (if pageOpen then 1 else 0)) < 0.004 then page = if pageOpen then 1 else 0 end
	if leaving then
		leavingTime += dt
		if leavingTime > LEAVE then system.open(leaving.id) end
	end

	local before = place
	if app.dragging == "planet" then
		place = app.dragFrom - (app.x - app.downX) / SWIPE
		if #buildings < 3 then place = math.clamp(place, -0.3, #buildings - 0.7) end
		speed = speed * 0.7 + (place - before) / math.max(dt, 0.005) * 0.3
	else
		-- a spring that does not swing, in small steps so it is the same at every speed
		for _ = 1, 4 do
			speed += (70 * (target - place) - 16.7 * speed) * dt / 4
			place += speed * dt / 4
		end
		if math.abs(target - place) < 0.002 and math.abs(speed) < 0.02 then place, speed = target, 0 end
	end
	local moved = place - before
	walked += moved * 9
	local wanted = if math.abs(speed) > 0.12 then (if speed > 0 then 90 else -90) else 0
	facing += (wanted - facing) * math.min(1, dt * 12)

	if app.dragging ~= "page" then
		scroll += scrollSpeed * dt
		scrollSpeed *= math.max(0, 1 - dt * 4)
		if scroll < 0 or scroll > furthest() then scroll += (math.clamp(scroll, 0, furthest()) - scroll) * math.min(1, dt * 14) end
	end
end

---------------------------------------------------------------- Touch and keys

local function onButton(x, y) return x > 716 and y < 88 and not flat end

local function tapped(x, y)
	if onButton(x, y) then showPage(not pageOpen) return end
	if pageOpen then
		for i, info in found do
			local cx, cy = cellAt(i)
			if x >= cx - 16 and x < cx + TILE + 16 and y >= cy - 8 and y < cy + TILE + 36 then open(info, cx + TILE / 2, cy + TILE / 2) return end
		end
		return
	end
	local best, bestAway = nil, 110
	for _, b in buildings do
		if b.shown then
			local cx, cy = stage.find(b.group, vec(0, 3.6, 0))
			if cx and math.abs(y - cy) < 130 and math.abs(x - cx) < bestAway then best, bestAway = b, math.abs(x - cx) app.hitX, app.hitY = cx, cy end
		end
	end
	if best then
		target = math.floor(place + best.away + 0.5)
		open(best.info, app.hitX, app.hitY)
	end
end

local function key(k)
	if pageOpen then
		showChosen = true
		if k == "left" then chosen -= 1
		elseif k == "right" then chosen += 1
		elseif k == "up" then
			if chosen <= COLUMNS then showPage(false) return end
			chosen -= COLUMNS
		elseif k == "down" then chosen += COLUMNS
		elseif k == "escape" then showPage(false) return
		elseif k == "backspace" then
			if query == "" then showPage(false) else search(string.sub(query, 1, -2)) end
			return
		elseif k == "enter" then
			local info = found[chosen]
			if info then
				local cx, cy = cellAt(chosen)
				open(info, cx + TILE / 2, cy + TILE / 2)
			end
			return
		elseif #k == 1 then search(query .. k)
		elseif k == "space" and query ~= "" then search(query .. " ") end
		chosen = math.clamp(chosen, 1, math.max(1, #found))
		local _, cy = cellAt(chosen) -- keep it in view
		if cy < TOP then scroll -= TOP - cy elseif cy > 330 then scroll += cy - 330 end
		scroll = math.clamp(scroll, 0, furthest())
	elseif k == "left" or k == "right" then
		target += if k == "right" then 1 else -1
		if #buildings < 3 then target = math.clamp(target, 0, math.max(0, #buildings - 1)) end
	elseif k == "enter" or k == "space" then
		local b = buildingAt(target)
		if b then open(b.info, 400, 210) end
	elseif k == "up" or k == "down" then showPage(true) showChosen = true
	elseif #k == 1 then
		showPage(true)
		showChosen = true
		search(k)
	end
end

function app.input(event)
	if leaving then return end
	if event.kind == "keyDown" then key(event.key) return end
	if event.kind == "keyUp" then return end
	if event.kind == "touchDown" then
		if app.finger then return end
		app.finger, app.downX, app.downY, app.x, app.y, app.dragging = event.finger, event.x, event.y, event.x, event.y, nil
		app.dragFrom, scrollSpeed = place, 0
	elseif event.finger == app.finger then
		local dx, dy = event.x - app.downX, event.y - app.downY
		if not app.dragging and math.max(math.abs(dx), math.abs(dy)) > 14 then
			if pageOpen then app.dragging = "page"
			elseif math.abs(dx) >= math.abs(dy) then app.dragging, app.downX, app.dragFrom = "planet", event.x, place
			else app.dragging = "up" end
		end
		if app.dragging == "page" then
			local step = app.y - event.y
			scroll += if scroll < 0 or scroll > furthest() then step * 0.4 else step
			scrollSpeed = scrollSpeed * 0.6 + step * 50 * 0.4
		end
		app.x, app.y = event.x, event.y
		if event.kind == "touchUp" then
			local was = app.dragging
			app.finger, app.dragging = nil, nil
			if not was then tapped(event.x, event.y)
			elseif was == "planet" then
				local far = place + math.clamp(speed * 0.22, -1.4, 1.4)
				target = math.floor(far + 0.5)
				if #buildings < 3 then target = math.clamp(target, 0, math.max(0, #buildings - 1)) end
			elseif was == "up" and dy < -40 then showPage(true)
			elseif was == "page" and dy > 90 and scroll <= 0 then showPage(false) end
		end
	end
end

---------------------------------------------------------------- Drawing

local function text(s, x, y, size, align, solid, noShadow)
	solid = solid or 1
	if solid < 0.03 then return end
	if not noShadow then
		screen.alpha(0.35 * solid)
		screen.text(s, x, y + 2, INK, size, align)
	end
	screen.alpha(solid)
	screen.text(s, x, y, PAPER, size, align)
	screen.alpha(1)
end

local function drawPlanet()
	stage.move(planet, vec(0, -RADIUS, 0), vec(0, 0, place * STEP))
	for _, b in buildings do b.shown = false end
	local nearest = math.floor(place + 0.5)
	for k = nearest - 1, nearest + 1 do
		local b, away = buildingAt(k), k - place
		if b and not b.shown then
			b.shown, b.away = true, away
			local size = 1.06 - 0.12 * math.min(1, math.abs(away))
			if b.info == leaving then size *= 1 + 0.12 * math.sin(math.min(1, leavingTime / 0.2) * math.pi) end -- it takes a breath
			stage.move(b.group, ground(away * STEP, 0) - vec(0, RADIUS, 0), vec(0, 0, -away * STEP), size)
		end
	end
	for _, b in buildings do stage.show(b.group, b.shown) end

	-- You walk on the path in front of the buildings
	local swing = math.sin(walked * 2.2) * math.min(1, math.abs(speed) * 1.2)
	local hop = if leaving then math.sin(math.min(1, leavingTime / 0.3) * math.pi) * 1.1 else math.abs(swing) * 0.12
	stage.move(you, ground(-12, 13.5, hop) - vec(0, RADIUS, 0), vec(6, facing + 14, 10), 1.15)
	for i = 1, 2 do
		local way = i * 2 - 3 -- left is -1, right is 1
		stage.move(legs[i], vec(way * 0.25, 1.05, 0), vec(way * swing * 42, 0, 0))
		stage.move(arms[i], vec(way * 0.72, 2.02, 0), vec(-way * swing * 42, 0, 0))
	end
	local began = if fromSpace then 1.2 else 0.3
	if time > began and time < began + 2 and math.abs(speed) < 0.1 then -- hello!
		stage.move(arms[2], vec(0.72, 2.02, 0), vec(0, 0, 152 + math.sin(time * 14) * 22))
	end
	if not night then
		for _, cloud in clouds do stage.move(cloud.group, vec((cloud.x + time * cloud.speed) % 120 - 60, cloud.y, cloud.z)) end
	end

	local ease = arriving * arriving * (3 - 2 * arriving)
	local eye, look = vec(0, 8.5, 31), vec(0, 2.6, 0)
	if fromSpace then eye, look = mix(eye, vec(30, 60, 190), ease), mix(look, vec(0, -14, 0), ease)
	else eye = mix(eye, vec(0, 5, 17), ease) end
	if leaving and page < 0.5 then
		local near = ground(((leavingX - 400) / SWIPE) * STEP, 0) - vec(0, RADIUS, 0)
		eye, look = mix(eye, near + vec(0, 4, 15), (leavingTime / LEAVE) ^ 2 * 0.8), mix(look, near + vec(0, 3, 0), leavingTime / LEAVE * 0.8)
	end
	stage.camera(eye + vec(0, page * 3, 0), look + vec(0, page * 16, 0), 34)
	-- Fast pictures while something moves, sharp ones when it rests
	stage.draw(app.dragging == "planet" or math.abs(speed) > 0.03 or arriving > 0 or leaving ~= nil or page ~= (if pageOpen then 1 else 0))
end

-- Messages of apps, such as "I'm hungry", float above their buildings
local noticesAt = -1
local function readNotices()
	if time < noticesAt then return end
	noticesAt = time + 5
	for i, info in system.apps() do
		if apps[i] and apps[i].id == info.id then apps[i].notice = info.notice end
	end
end
local function drawNotice(b, solid)
	local x, y = stage.find(b.group, vec(0, 7.8, 0))
	if not x then return end
	local wide = #b.info.notice * 12 + 26
	x, y = math.clamp(x, wide / 2 + 8, 712 - wide / 2), math.max(y, 56) + math.sin(time * 3) * 3
	screen.alpha(0.95 * solid)
	screen.rect(x - wide / 2, y - 40, wide, 34, PAPER, 15)
	screen.circle(x, y - 3, 4.5, PAPER)
	screen.circle(x, y + 7, 2.5, PAPER)
	screen.alpha(solid)
	screen.text(b.info.notice, x, y - 37, INK, "small", "center")
	screen.alpha(1)
end

local function drawNames(solid)
	for _, b in buildings do
		if b.shown then
			if b.info.notice then drawNotice(b, solid * math.clamp(1.9 - math.abs(b.away) * 1.2, 0, 1)) end
			local x, y = stage.find(b.group, vec(0, -0.4, 4.9))
			local middle = math.clamp(1.6 - math.abs(b.away) * 2.4, 0, 1)
			if x then
				text(b.info.name, x, y + 6, "large", "center", solid * middle)
				text(b.info.name, x, y + 2, "small", "center", solid * (1 - middle), night)
			end
		end
	end
end

local function drawPage(solid)
	local low = (1 - page) * 160 -- slides up
	for i, info in found do
		local x, y = cellAt(i)
		if y < 480 and y > -ROW then
			local see = solid * math.clamp((y - 50) / 50, 0, 1) -- fades out below the title
			if showChosen and i == chosen then
				screen.alpha(0.28 * see)
				screen.rect(x - 14, y + low - 12, TILE + 28, TILE + 46, PAPER, 24)
			end
			screen.alpha(see)
			screen.icon(info.id, x, y + low, TILE)
			if info.notice then screen.circle(x + TILE - 6, y + low + 6, 11, Color3.fromHex("#FF5A4D")) end
			screen.alpha(1)
			local name = if #info.name > 12 then string.sub(info.name, 1, 11) .. "…" else info.name
			text(name, x + TILE / 2, y + low + TILE + 6, "small", "center", see)
		end
	end
	if query ~= "" then
		screen.alpha(0.25 * solid)
		screen.rect(28, 22, math.max(260, #query * 24 + 60), 60, PAPER, 18)
		text(query .. (if time % 1 < 0.5 then "|" else " "), 46, 26, "large", "left", solid)
		if #found == 0 then text("No app has this name", 400, 220, "normal", "center", solid) end
	else
		text("All apps", 40, 26, "large", "left", solid)
	end
end

local function drawButton(solid) -- top right: to all apps, or back to the planet
	local pressed = app.finger and not app.dragging and onButton(app.x, app.y)
	screen.alpha((if pressed then 0.45 else 0.2) * solid)
	screen.rect(726, 22, 54, 54, PAPER, 17)
	screen.alpha(solid)
	if pageOpen then
		screen.rect(745, 32, 7, 14, Color3.fromHex("#FFC93C"), 2)
		screen.circle(753, 53, 12, Color3.fromHex("#5DBB63"))
		screen.circle(749, 56, 4.5, Color3.fromHex("#3F9BDC"))
	else
		for i = 0, 3 do screen.rect(740 + i % 2 * 15, 36 + i // 2 * 15, 11, 11, PAPER, 3.5) end
	end
	screen.alpha(1)
end

local shownHour = nil
function app.draw()
	readNotices()
	local now = system.clock()
	local hour = if now then now / 3600 % 24 else 14
	if hour ~= shownHour then
		paintSky(hour, not flat)
		shownHour = hour
	end
	if flat then
		screen.clear(skyAbove)
		screen.circle(400, 1290, 860, Color3.fromHex("#5DBB63"))
	else
		drawPlanet()
	end

	local solid = 1 - math.min(1, arriving * 2.5)
	if leaving then solid = math.max(0, 1 - leavingTime / 0.12) end
	local onPlanet = solid * math.max(0, 1 - page * 2)
	if onPlanet > 0 then
		drawNames(onPlanet)
		text(greeting(now), 40, 26, "normal", "left", onPlanet, night)
		if now then
			text(os.date("!%H:%M", now), 34, 50, "huge", "left", onPlanet, true)
			text(os.date("!%A ", now) .. tonumber(os.date("!%d", now)) .. os.date("! %B", now), 41, 158, "small", "left", onPlanet, night)
		else
			text("Aordos", 38, 58, "large", "left", onPlanet)
		end
	end
	if page > 0.02 then drawPage(math.min(page, if leaving then solid else 1)) end
	if not flat then drawButton(solid) end

	if leaving then -- a circle in the colour of the app grows until it covers everything
		local t = math.clamp((leavingTime - 0.06) / (LEAVE - 0.08), 0, 1)
		local x, y = mix(leavingX, 400, t), mix(leavingY, 240, t)
		if t > 0 then screen.circle(x, y, 20 + t * t * 480, leaving.color) end
		screen.alpha(math.min(1, t * 1.6))
		screen.icon(leaving.id, x - 60, y - 60, 120)
		screen.alpha(1)
	end
end

return app
