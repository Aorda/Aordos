--@name Feed Okan
--@color #E9A825
--@fullscreen
--@part Block 0,0.2,0 6.4,0.4,4.2 #8A8FA8
--@part Block 0,2,-0.2 5.6,3.4,3.4 #FFE3B0
--@part Block 0,3.85,-0.2 6,0.45,3.9 #C8362F
--@part Block -2.2,3.1,1.95 1.1,0.2,1.3 #E8483F 28,0,0
--@part Block -1.1,3.1,1.95 1.1,0.2,1.3 #FFF6E6 28,0,0
--@part Block 0,3.1,1.95 1.1,0.2,1.3 #E8483F 28,0,0
--@part Block 1.1,3.1,1.95 1.1,0.2,1.3 #FFF6E6 28,0,0
--@part Block 2.2,3.1,1.95 1.1,0.2,1.3 #E8483F 28,0,0
--@part Block 0.9,1.7,1.52 2.6,1.5,0.1 #8ED0FF 0,0,0 glow
--@part Block -1.6,1.4,1.52 1.3,2.1,0.1 #7A4E30
--@part Block 0,5.75,0 3.5,3.6,0.3 #C8362F
--@part Block 0,5.75,0.1 3.1,3.2,0.3 #FFD45C 0,0,0 glow
--@photo okan-head 0,5.65,0.3 3
-- Okan is happy when he has eaten and hungry when it was too long ago, just like in Aordos 1.0.
-- Aordos 1.0 had no colours. So when Okan is hungry, the world loses its colours, until you feed him.

local app = {}

local PAPER, INK = Color3.fromHex("#F5EFE1"), Color3.fromHex("#141828")
local HOUR = 3600
local MOST = 10 * HOUR -- as full as he can get
local vec = vector.create
local function rgb(hex) return Color3.fromHex(hex) end

---------------------------------------------------------------- What he says

local LINES = {
	hungry = { "Still hungry.", "I could eat all of this.", "My stomach just said something.", "Remember when we had colours?" },
	happy = { "This is my happy face.", "Life is good.", "Hi, Arda.", "What are we doing today?" },
	full = { "I'm full. Maybe later.", "Not now. Really." },
}

---------------------------------------------------------------- The food: shape, position, size, colour, turn

local UPRIGHT, FACING = vec(0, 0, 90), vec(0, 90, 0) -- cylinders: standing, or with a round side towards you
local FOODS = {
	{ name = "burger", hours = 5, after = "Good burger.", crumbs = "#E0A458", height = 0.75, parts = {
		{ "Cylinder", 0, 0.18, 0, 0.36, 1.75, 1.75, "#D9964A", UPRIGHT },
		{ "Cylinder", 0, 0.48, 0, 0.3, 1.85, 1.85, "#6B3F22", UPRIGHT },
		{ "Block", 0, 0.66, 0, 1.45, 0.08, 1.45, "#FFC93C", vec(0, 38, 0) },
		{ "Cylinder", 0, 0.76, 0, 0.14, 1.98, 1.98, "#6CC24A", UPRIGHT },
		{ "Cylinder", 0, 0.88, 0, 0.14, 1.7, 1.7, "#E2483D", UPRIGHT },
		{ "Ball", 0, 1.02, 0, 1.85, 1.15, 1.85, "#E8AE5E" },
		{ "Ball", -0.35, 1.5, 0.35, 0.14, 0.1, 0.14, "#FFF3D6" }, { "Ball", 0.3, 1.52, 0.3, 0.14, 0.1, 0.14, "#FFF3D6" }, { "Ball", 0, 1.42, 0.62, 0.14, 0.1, 0.14, "#FFF3D6" },
	} },
	{ name = "pizza", hours = 4, after = "Never too much cheese.", crumbs = "#FFD166", height = 1, tilt = vec(-24, 0, 0), parts = {
		{ "Cylinder", 0, 1, 0, 0.26, 2.05, 2.05, "#D08B42", FACING },
		{ "Cylinder", 0, 1, 0.06, 0.26, 1.72, 1.72, "#FFD166", FACING },
		{ "Cylinder", -0.35, 1.35, 0.1, 0.24, 0.42, 0.42, "#C8402F", FACING }, { "Cylinder", 0.38, 1.28, 0.1, 0.24, 0.42, 0.42, "#C8402F", FACING },
		{ "Cylinder", -0.42, 0.72, 0.1, 0.24, 0.42, 0.42, "#C8402F", FACING }, { "Cylinder", 0.24, 0.58, 0.1, 0.24, 0.42, 0.42, "#C8402F", FACING },
		{ "Block", 0.02, 1.02, 0.17, 0.2, 0.12, 0.12, "#4FA84A", vec(0, 0, 30) }, { "Block", 0.55, 0.88, 0.17, 0.2, 0.12, 0.12, "#4FA84A", vec(0, 0, -40) },
	} },
	{ name = "döner", hours = 6, after = "With everything. Perfect.", crumbs = "#8A5A34", height = 1.05, tilt = vec(0, 0, -16), parts = {
		{ "Cylinder", 0, 1.1, 0, 1.9, 0.95, 0.95, "#EBC790", UPRIGHT },
		{ "Cylinder", 0, 0.62, 0, 1.24, 1.06, 1.06, "#F7F3EA", UPRIGHT },
		{ "Cylinder", 0, 0.78, 0, 0.2, 1.09, 1.09, "#D8423A", UPRIGHT },
		{ "Ball", -0.18, 2.05, 0.05, 0.5, 0.42, 0.5, "#7A4A2A" }, { "Ball", 0.2, 2.08, 0.1, 0.46, 0.4, 0.46, "#94602F" },
		{ "Ball", 0, 2.12, -0.2, 0.5, 0.42, 0.4, "#7CC757" }, { "Ball", 0.05, 2.06, 0.32, 0.34, 0.28, 0.3, "#E2483D" }, { "Ball", -0.3, 2.04, 0.25, 0.28, 0.2, 0.26, "#FFFFFF" },
	} },
	{ name = "ramen", hours = 4, after = "Hot. Worth it.", crumbs = "#FFE0A0", height = 0.7, parts = {
		{ "Cylinder", 0, 0.12, 0, 0.24, 1.1, 1.1, "#8E2B26", UPRIGHT },
		{ "Cylinder", 0, 0.55, 0, 0.7, 1.95, 1.95, "#C8362F", UPRIGHT },
		{ "Cylinder", 0, 0.88, 0, 0.1, 2.05, 2.05, "#FFF6E6", UPRIGHT },
		{ "Cylinder", 0, 0.92, 0, 0.06, 1.8, 1.8, "#E39A3B", UPRIGHT },
		{ "Ball", -0.3, 0.96, 0.25, 0.85, 0.24, 0.6, "#FFE3A3" }, { "Ball", 0.15, 0.96, -0.3, 0.9, 0.24, 0.5, "#FFD98A" },
		{ "Ball", 0.42, 1, 0.3, 0.5, 0.3, 0.42, "#FFFFFF" }, { "Ball", 0.42, 1.07, 0.32, 0.26, 0.24, 0.24, "#FFB02E" },
		{ "Cylinder", 0.62, 1.35, -0.35, 1.7, 0.09, 0.09, "#5A3A22", vec(0, 0, 58) }, { "Cylinder", 0.8, 1.35, -0.2, 1.7, 0.09, 0.09, "#5A3A22", vec(0, 0, 52) },
	} },
	{ name = "apple", hours = 1.5, after = "Healthy. Fine.", crumbs = "#FFF3D6", height = 0.7, parts = {
		{ "Ball", 0, 0.72, 0, 1.5, 1.42, 1.5, "#E0382F" },
		{ "Cylinder", 0.05, 1.5, 0, 0.45, 0.11, 0.11, "#6B4426", vec(0, 0, 76) },
		{ "Ball", 0.34, 1.58, 0, 0.56, 0.14, 0.3, "#5DBB63", vec(0, 0, 20) },
		{ "Ball", -0.34, 1, 0.52, 0.26, 0.34, 0.12, "#FF8A7D" },
	} },
}

---------------------------------------------------------------- The diner. The camera looks straight ahead, so places on the screen are easy to work out

local EYE, FAR = 5.2, 19 -- how high the camera is, and how far from Okan
local FOCUS = 240 / math.tan(math.rad(18))
local OKAN_X, OKAN_Y = -1.8, 5.3
local PLATE_Z, PLATE_Y = 3.7, 2.02
local MOUTH_X, MOUTH_Y = 404, 190 -- on the screen
local PER_STUD = FOCUS / (FAR - PLATE_Z) -- pixels of one stud, where the food is

local function part(group, shape, x, y, z, sx, sy, sz, color, turn, solid, glows)
	return stage.part(group, shape, vec(x, y, z), vec(sx, sy, sz), rgb(color), turn, solid, glows)
end

local room = stage.group() -- everything behind Okan. It is drawn only once, see refresh()
local front = stage.group()

-- the counter
part(front, "Block", 0, 1.86, 3.5, 34, 0.3, 4.4, "#D9985A")
part(room, "Block", 0, -0.4, 5.55, 34, 4.4, 0.3, "#A8632E")
part(front, "Block", 0, 1.86, 5.72, 34, 0.34, 0.14, "#F0B878")
part(room, "Block", 0, 1.56, 5.72, 34, 0.1, 0.06, "#7A431C")
for i = -3, 3 do part(room, "Block", i * 3.1, -0.4, 5.72, 0.07, 4, 0.04, "#8C4F22") end
local function bottle(x, z, color, top) -- ketchup and mustard
	part(room, "Cylinder", x, 2.5, z, 0.95, 0.48, 0.48, color, UPRIGHT)
	part(room, "Cylinder", x, 3.05, z, 0.2, 0.34, 0.34, color, UPRIGHT)
	part(room, "Cylinder", x, 3.28, z, 0.34, 0.14, 0.14, top, UPRIGHT)
end
bottle(1.8, 1.4, "#D8322B", "#FFFFFF")
bottle(2.45, 1.4, "#F5B921", "#D8322B")
for i, color in { "#FFFFFF", "#4A5070" } do -- salt and pepper
	part(room, "Cylinder", -5.9 + i * 0.5, 2.32, 1.4, 0.6, 0.36, 0.36, color, UPRIGHT)
	part(room, "Cylinder", -5.9 + i * 0.5, 2.68, 1.4, 0.16, 0.38, 0.38, "#B8BFD0", UPRIGHT)
end
part(room, "Block", 5.05, 2.42, 1.4, 1.1, 0.8, 0.5, "#B8BFD0") -- napkins
part(room, "Block", 5.05, 2.62, 1.4, 0.9, 0.9, 0.34, "#FFFFFF")

-- wallpaper, and tiles on the lower wall
for i = -8, 8 do part(room, "Block", i * 1.9, 9, -8.2, 0.95, 9, 0.1, "#FFFFFF", nil, 0.13, true) end
part(room, "Block", 0, 2.6, -8, 31, 4.3, 0.1, "#F4EDE0")
part(room, "Block", 0, 4.85, -7.9, 31, 0.3, 0.3, "#C8362F")
for row = 0, 3 do
	part(room, "Block", 0, 1.35 + row * 0.95, -7.93, 31, 0.06, 0.04, "#D9CDB8")
	for i = -7, 7 do part(room, "Block", i * 1.9 + row % 2 * 0.95, 1.83 + row * 0.95, -7.93, 0.06, 0.95, 0.04, "#D9CDB8") end
end

-- the window: outside is the real time of day
part(room, "Block", -10.2, 8, -8, 6.2, 5.8, 0.2, "#FFF6E6")
local glass = part(room, "Block", -10.2, 8, -7.88, 5.6, 5.2, 0.05, "#6FB7F2", nil, 1, true)
local starParts = {}
for i, at in { { -12.2, 9.9 }, { -11.3, 8.9 }, { -10.6, 10.1 }, { -8.2, 8.5 }, { -12.4, 8.3 } } do
	starParts[i] = part(room, "Block", at[1], at[2], -7.84, 0.13, 0.13, 0.02, "#FFFFFF", vec(0, 0, 45), 0, true)
end
local light = part(room, "Ball", -8.9, 9.5, -7.83, 1.2, 1.2, 0.03, "#FFE9A0", nil, 1, true)
local hills = {
	part(room, "Ball", -11.5, 5.7, -7.82, 4.4, 1.9, 0.03, "#4FA84A", nil, 1, true),
	part(room, "Ball", -9.2, 5.55, -7.8, 3.7, 1.65, 0.03, "#5DBB63", nil, 1, true),
	part(room, "Ball", -11.9, 7.35, -7.78, 0.95, 1.1, 0.03, "#2F9E57", nil, 1, true),
}
part(room, "Block", -11.9, 6.8, -7.79, 0.14, 0.6, 0.02, "#7A4E30", nil, 1, true)
part(room, "Block", -10.2, 5.05, -7.76, 6.2, 0.7, 0.1, "#FFF6E6") -- hides what sticks out below the glass
part(room, "Block", -10.2, 8, -7.65, 0.18, 5.4, 0.1, "#FFF6E6")
part(room, "Block", -10.2, 8, -7.65, 5.8, 0.18, 0.1, "#FFF6E6")
for side = -1, 1, 2 do -- curtains
	for i = 0, 2 do part(room, "Block", -10.2 + side * (3.25 - i * 0.42), 7.9, -7.5 + i % 2 * 0.12, 0.44, 6.2, 0.2, if i % 2 == 0 then "#D8423A" else "#B8332C") end
end
part(room, "Block", -10.2, 11.05, -7.35, 7.6, 0.24, 0.24, "#7A431C")
part(room, "Block", -10.2, 5, -7.2, 7, 0.25, 1.1, "#E9D9BB")
part(room, "Cylinder", -8.2, 5.5, -7, 0.8, 0.85, 0.85, "#E8622C", UPRIGHT) -- a plant
for i, leaf in { { -0.35, 0, "#3DAE55" }, { 0.35, 0.05, "#2F9E57" }, { 0, 0.45, "#58B947" } } do
	part(room, "Ball", -8.2 + leaf[1], 6.2 + leaf[2], -7, 0.8, 0.95, 0.7, leaf[3])
end

-- a small picture: the black and white screen of Aordos 1.0, with a heart
part(room, "Block", -5.35, 9.3, -7.9, 2.3, 1.8, 0.2, "#7A431C")
part(room, "Block", -5.35, 9.3, -7.78, 1.95, 1.45, 0.1, "#10142A")
for y, row in { ".#.#.", "#####", "#####", ".###.", "..#.." } do
	for x = 1, 5 do
		if string.sub(row, x, x) == "#" then part(room, "Block", -5.35 + (x - 3) * 0.2, 9.3 - (y - 3) * 0.2, -7.71, 0.17, 0.17, 0.02, "#F5EFE1", nil, 1, true) end
	end
end

-- a shelf with jars, and cups below it
part(room, "Block", 9.6, 5.9, -7.4, 8.6, 0.25, 1.2, "#C07A41")
for side = -1, 1, 2 do part(room, "Block", 9.6 + side * 3.5, 5.5, -7.6, 0.2, 0.6, 0.7, "#8C4F22") end
for i, look in { { "#E8622C", 1.4 }, { "#5DBB63", 1 }, { "#FFC93C", 1.6 }, { "#8B4DF0", 1.1 }, { "#3F9BDC", 1.45 } } do
	local x, h = 5.2 + i * 1.45, look[2]
	part(room, "Cylinder", x, 6.02 + h / 2, -7.4, h, 0.95, 0.95, look[1], UPRIGHT)
	part(room, "Block", x, 6.02 + h / 2, -6.92, 0.5, 0.42, 0.04, "#FFF6E6")
	part(room, "Cylinder", x, 6.1 + h, -7.4, 0.2, 0.8, 0.8, "#FFF6E6", UPRIGHT)
end
for i, color in { "#F5EFE1", "#5AB4FF", "#F5EFE1", "#FF8A3C" } do
	local x = 6.3 + i * 1.3
	part(room, "Block", x, 5.62, -7.2, 0.06, 0.4, 0.06, "#4A5070")
	part(room, "Cylinder", x, 5.1, -7.2, 0.72, 0.66, 0.66, color, UPRIGHT)
	part(room, "Block", x + 0.42, 5.12, -7.2, 0.16, 0.4, 0.12, color)
end

-- lamps
local bulbs = {}
for i, x in { -4.6, 6.1 } do
	part(room, "Block", x, 12.3, -3, 0.07, 2.2, 0.07, "#2A2F4A")
	part(room, "Cylinder", x, 11.15, -3, 0.35, 0.8, 0.8, "#1F6F78", UPRIGHT)
	part(room, "Cylinder", x, 10.86, -3, 0.4, 1.9, 1.9, "#2A8F98", UPRIGHT)
	bulbs[i] = { part(room, "Ball", x, 10.6, -3, 0.8, 0.55, 0.8, "#FFF1B8", nil, 1, true), part(room, "Ball", x, 10.5, -2.7, 2.1, 1.5, 0.1, "#FFE9A0", nil, 0.16, true) }
end

-- a clock that is right
part(room, "Cylinder", 12.1, 10.9, -7.9, 0.2, 3, 3, "#2A2F4A", FACING)
part(room, "Cylinder", 12.1, 10.9, -7.8, 0.2, 2.6, 2.6, "#FFFFFF", FACING)
for i = 0, 11 do
	local a = math.rad(i * 30)
	part(room, "Block", 12.1 + math.sin(a) * 1.08, 10.9 + math.cos(a) * 1.08, -7.68, if i % 3 == 0 then 0.12 else 0.07, if i % 3 == 0 then 0.26 else 0.14, 0.02, "#4A5070", vec(0, 0, -i * 30))
end
local hands = { stage.group(room), stage.group(room) }
part(hands[1], "Block", 0, 0.3, 0, 0.14, 0.72, 0.03, "#141828")
part(hands[2], "Block", 0, 0.45, 0.02, 0.09, 1.05, 0.03, "#141828")
part(room, "Cylinder", 12.1, 10.9, -7.6, 0.06, 0.24, 0.24, "#D8322B", FACING)

local steam = {} -- above the ramen
for i = 1, 4 do
	local group = stage.group()
	steam[i] = { group = group, part = part(group, "Ball", 0, 0, 0, 0.6, 0.7, 0.5, "#FFFFFF", nil, 0.3, true) }
end

local okan = stage.group()
stage.photo(okan, "okan", vec(0, 0, 0), 330 / FOCUS * FAR) -- his hands are behind the counter, so the picture ends there

local foods = {}
for i, food in FOODS do
	local x = (i - 3) * 3.15
	local plate = stage.group()
	part(plate, "Cylinder", 0, 0.05, 0, 0.1, 2.5, 2.5, "#FFFFFF", UPRIGHT)
	part(plate, "Cylinder", 0, 0.09, 0, 0.1, 1.7, 1.7, "#E6E9F2", UPRIGHT)
	stage.move(plate, vec(x, PLATE_Y, PLATE_Z))
	local group = stage.group()
	local inner = stage.group(group)
	if food.tilt then stage.move(inner, vec(0, 0, 0), food.tilt) end
	for _, p in food.parts do part(inner, p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]) end
	foods[i] = { food = food, group = group, homeX = x, x = x, y = PLATE_Y + 0.12, size = 1, wanted = 1 }
end

local crumbs = {}
for i = 1, 20 do
	local group = stage.group()
	crumbs[i] = { group = group, part = part(group, "Block", 0, 0, 0, 0.16, 0.16, 0.16, "#FFFFFF"), life = 0, x = 0, y = 0, vx = 0, vy = 0 }
	stage.show(group, false)
end
local nextCrumb = 1

stage.light(vec(0.3, 0.8, 0.6), Color3.new(0.66, 0.66, 0.7), Color3.new(0.42, 0.4, 0.36))
stage.camera(vec(0, EYE, FAR), vec(0, EYE, 0), 36)

---------------------------------------------------------------- How he is doing

local left = 0 -- seconds until he is hungry; below 0 he has been hungry for that long
local meals = 0
local gray = 1
local sameFood, sameCount = nil, 0
local time = 0
local bounce = 0
local speech, speechTime, speechUntil = nil, 0, 0
local lastLine = {}

local function save()
	system.save("okan", string.format("%d %d %d", left, system.clock() or 0, meals))
end
local function load()
	local saved = system.load("okan")
	if not saved then return end
	local a, at, m = string.match(saved, "^(%-?%d+) (%d+) (%d+)$")
	if not a then return end
	left, meals = tonumber(a), tonumber(m)
	local now = system.clock()
	if now and tonumber(at) > 0 then left -= math.max(0, now - tonumber(at)) end -- without a clock, no time passes while it is off
end

local function say(line, seconds)
	if speech == line and speechUntil > time then return end
	speech, speechTime, speechUntil = line, time, time + seconds
end
local function sayOne(kind)
	local i = (lastLine[kind] or 0) % #LINES[kind] + 1
	lastLine[kind] = i
	say(LINES[kind][i], 4)
end

function app.start()
	load()
	gray = if left > 0 then 0 else 1
end
function app.stop() save() end

local function feed(f)
	if f.eating or f.wanted == 0 then return end
	if left > MOST - HOUR then
		sayOne("full")
		f.back = true
		return
	end
	f.eating, f.held, f.back = 0, false, false
end

local function swallowed(f)
	left = math.min(math.max(left, 0) + f.food.hours * HOUR, MOST)
	meals += 1
	if sameFood == f.food.name then sameCount += 1 else sameFood, sameCount = f.food.name, 1 end
	say(if sameCount == 3 then "Only " .. f.food.name .. " today?" else f.food.after, 3.5)
	system.notice("I'm hungry", left)
	save()
	f.eating, f.size, f.wanted, f.away = nil, 0, 0, 1.2
	f.x, f.y = f.homeX, PLATE_Y + 0.12
end

---------------------------------------------------------------- Moving

local function throwCrumbs(color)
	for _ = 1, 6 do
		local c = crumbs[nextCrumb]
		nextCrumb = nextCrumb % #crumbs + 1
		c.life, c.x, c.y = 0.9, (MOUTH_X - 400) / PER_STUD, EYE - (MOUTH_Y - 240) / PER_STUD
		c.vx, c.vy = math.random() * 7 - 2.5, 2 + math.random() * 4
		stage.paint(c.part, rgb(color))
		stage.show(c.group, true)
	end
end

local moving = 0 -- seconds since something moved
function app.update(dt)
	time += dt
	left -= dt
	local wanted = if left <= 0 then 1 else math.clamp(1 - left / HOUR, 0, 1) * 0.5
	gray += (wanted - gray) * math.min(1, dt * 1.6)
	if math.abs(wanted - gray) < 0.01 then gray = wanted end
	bounce = math.max(0, bounce - dt * 5)
	moving += dt

	for _, f in foods do
		if f.eating then
			-- to his mouth, then three bites
			local before = f.eating
			f.eating += dt
			local mx, my = (MOUTH_X - 400) / PER_STUD, EYE - (MOUTH_Y - 240) / PER_STUD - f.food.height * 0.8
			local pull = math.min(1, dt * 14)
			f.x += (mx - f.x) * pull
			f.y += (my - f.y) * pull
			for bite = 1, 3 do
				local at = 0.12 + bite * 0.3
				if before < at and f.eating >= at then
					f.size = 1 - bite * 0.3
					bounce = 1
					throwCrumbs(f.food.crumbs)
				end
			end
			if f.eating > 1.15 then swallowed(f) end
			moving = 0
		elseif f.away then
			f.away -= dt
			if f.away <= 0 then f.away, f.wanted = nil, 1 end
		elseif not f.held then
			local pull = math.min(1, dt * 12)
			f.x += (f.homeX - f.x) * pull
			f.y += (PLATE_Y + 0.12 - f.y) * pull
			f.size += (f.wanted - f.size) * pull
			if math.abs(f.x - f.homeX) + math.abs(f.size - f.wanted) + math.abs(f.y - PLATE_Y - 0.12) > 0.01 then moving = 0 else f.x, f.y, f.size = f.homeX, PLATE_Y + 0.12, f.wanted end
		else moving = 0 end
	end
	for _, c in crumbs do
		if c.life > 0 then
			c.life -= dt
			c.vy -= 22 * dt
			c.x += c.vx * dt
			c.y += c.vy * dt
			if c.life <= 0 or c.y < PLATE_Y then
				c.life = 0
				stage.show(c.group, false)
			end
			moving = 0
		end
	end
end

---------------------------------------------------------------- Touch and keys

local chosen, showChosen = 3, false

local function foodAt(x, y)
	for _, f in foods do
		local fx, fy = 400 + f.x * PER_STUD, 240 - (f.y + f.food.height - EYE) * PER_STUD
		if not f.eating and f.wanted > 0 and math.abs(x - fx) < 74 and math.abs(y - fy) < 74 then return f end
	end
	return nil
end
local function onHome(x, y) return x < 92 and y < 88 end

function app.input(event)
	if event.kind == "keyDown" then
		local k = event.key
		if k == "left" or k == "right" then
			if showChosen then chosen = (chosen + (if k == "right" then 0 else -2)) % #foods + 1 end
			showChosen = true
		elseif k == "enter" or k == "space" then
			if showChosen then feed(foods[chosen]) else showChosen = true end
		end
		return
	end
	if event.kind == "touchDown" and not app.finger then
		app.finger, app.downX, app.downY, app.moved, showChosen = event.finger, event.x, event.y, false, false
		app.food = foodAt(event.x, event.y)
		if app.food then app.food.held = true end
	elseif event.finger == app.finger and event.kind ~= "keyUp" then
		if math.abs(event.x - app.downX) + math.abs(event.y - app.downY) > 16 then app.moved = true end
		local f = app.food
		if f and f.held and app.moved then
			f.x, f.y = (event.x - 400) / PER_STUD, EYE - (event.y - 240) / PER_STUD - f.food.height
			local dx, dy = event.x - MOUTH_X, event.y - MOUTH_Y
			if dx * dx + dy * dy < 62 * 62 then feed(f) f.held = false end
		end
		if event.kind == "touchUp" then
			app.finger = nil
			if f then
				local near = math.abs(event.x - MOUTH_X) < 130 and math.abs(event.y - MOUTH_Y) < 150
				if f.held and (near or not app.moved) then feed(f) end -- a tap feeds him too
				f.held = false
			elseif not app.moved then
				if onHome(event.x, event.y) then system.home()
				elseif event.x > 214 and event.x < 450 and event.y > 60 then
					bounce = 0.6
					sayOne(if left <= 0 then "hungry" else "happy")
				end
			end
			app.food = nil
		end
	end
end

---------------------------------------------------------------- Drawing

local function mixed(a, b, t) return a:Lerp(b, t) end
local shownHour, shownGray = nil, nil
local function paintWindow(hour)
	local day = math.clamp(math.min(hour - 5.5, 20.5 - hour) / 1.5, 0, 1) -- 0 at night, 1 by day
	local dusk = math.clamp(1 - math.abs(day - 0.5) * 2, 0, 1)
	stage.paint(glass, mixed(mixed(rgb("#1B2258"), rgb("#6FB7F2"), day), rgb("#FF9A62"), dusk * 0.7))
	stage.paint(light, mixed(rgb("#F2EFE6"), rgb("#FFE27A"), day))
	for _, star in starParts do stage.paint(star, PAPER, 1 - day) end
	for i, color in { "#4FA84A", "#5DBB63", "#2F9E57" } do stage.paint(hills[i], mixed(rgb("#1E3A52"), rgb(color), 0.25 + day * 0.75)) end
	for _, bulb in bulbs do stage.paint(bulb[2], rgb("#FFE9A0"), 0.34 - day * 0.24) end
	stage.move(hands[1], vec(12.1, 10.9, -7.66), vec(0, 0, -hour * 30))
	stage.move(hands[2], vec(12.1, 10.9, -7.66), vec(0, 0, -hour % 1 * 360))
	stage.sky(mixed(rgb("#E8B878"), rgb("#FBE6BE"), day), mixed(rgb("#D29A5E"), rgb("#F3CF97"), day)) -- the wall is simply the sky
end

local function clockTime(at) return os.date("!%H:%M", at) end
local function status(now)
	local far = math.abs(left)
	if now and far < 20 * HOUR then return (if left > 0 then "Happy until " else "Hungry since ") .. clockTime(now + left) end
	if left <= 0 and far < 60 then return "Hungry" end
	local text = if far < HOUR then `{far // 60} min` elseif far < 48 * HOUR then `{far // HOUR} h` else `{far // (24 * HOUR)} days`
	return (if left > 0 then "Happy for " else "Hungry for ") .. text
end

local function drawBubble()
	local line = if speechUntil > time then speech else (if left <= 0 then "I'm hungry." else "I'm happy.")
	if line ~= app.line then app.line, app.lineTime = line, time end
	local rows, row = {}, ""
	for word in string.gmatch(line, "%S+") do
		if #row + #word > 20 then
			table.insert(rows, row)
			row = ""
		end
		row ..= (if row == "" then "" else " ") .. word
	end
	table.insert(rows, row)
	local wide = 0
	for _, r in rows do wide = math.max(wide, (screen.textSize(r))) end
	local grow = math.min(1, (time - app.lineTime) / 0.16)
	local w, h = (wide + 44) * grow, (#rows * 33 + 26) * grow
	local x, middle = 474, 142
	-- the tail points to his mouth
	screen.line(x + 16, middle + 8, 450, 168, PAPER, 17 * grow)
	screen.line(452, 166, 434, 180, PAPER, 9 * grow)
	screen.line(436, 178, 424, 187, PAPER, 4 * grow)
	screen.rect(x, middle - h / 2, w, h, PAPER, 24 * grow)
	if grow < 1 then return end
	local letters = (time - app.lineTime - 0.16) * 45 // 1 -- he talks fast
	for i, r in rows do
		screen.text(string.sub(r, 1, math.max(0, letters)), x + 22, middle - h / 2 + 12 + (i - 1) * 33, INK)
		letters -= #r
	end
end

function app.draw()
	local now = system.clock()
	local hour = if now then now / 60 // 1 / 60 % 24 else 14
	stage.gray(gray)
	if hour ~= shownHour or math.abs(gray - (shownGray or 9)) > 0.03 or (gray ~= shownGray and gray % 1 == 0) then
		if hour ~= shownHour then paintWindow(hour) end
		shownHour, shownGray = hour, gray
		stage.backdrop(room)
	end

	stage.move(okan, vec(OKAN_X, OKAN_Y - math.sin(bounce * math.pi) * 0.14, 0))
	for _, f in foods do
		local still = f.still -- it lies on its plate, where it was in the last picture
		f.still = not f.held and not f.eating and f.size == 1 and f.x == f.homeX
		if still and f.still then continue end
		stage.show(f.group, f.size > 0.02)
		stage.move(f.group, vec(f.x, f.y, PLATE_Z + (if f.held or f.eating then 0.6 else 0)), if f.held then vec(0, 0, math.sin(time * 5) * 5) else nil, f.size * (if f.held then 1.08 else 1))
	end
	local ramen = foods[4]
	for i, puff in steam do
		local t = (time * 0.45 + i / #steam) % 1
		stage.show(puff.group, ramen.still == true)
		stage.move(puff.group, vec(ramen.homeX + math.sin(time * 1.3 + i * 2) * 0.22, 3.1 + t * 1.5, PLATE_Z), nil, 0.5 + t * 0.7)
		stage.paint(puff.part, Color3.new(1, 1, 1), 0.24 * math.sin(t * math.pi))
	end
	for _, c in crumbs do
		if c.life > 0 then stage.move(c.group, vec(c.x, c.y, PLATE_Z + 1), vec(c.life * 500, c.life * 300, 0), 1) end
	end
	stage.draw(moving < 0.1 or bounce > 0) -- fast pictures while something moves

	drawBubble()
	if showChosen then
		local x = 400 + foods[chosen].homeX * PER_STUD
		screen.circle(x, 286 + math.sin(time * 6) * 4, 7, PAPER)
	end

	-- on the front of the counter: how long it lasts
	screen.text(status(now), 40, 428, PAPER)
	screen.text(if meals == 1 then "1 meal" else `{meals} meals`, 760, 428, PAPER, "normal", "right")
	local full = math.clamp(left / MOST, 0, 1)
	screen.alpha(0.25)
	screen.rect(40, 464, 720, 7, INK, 3.5)
	screen.alpha(1)
	if full > 0.01 then screen.rect(40, 464, math.max(7, 720 * full), 7, rgb("#FFC93C"):Lerp(PAPER, gray), 3.5) end

	-- the way home
	local pressed = app.finger and not app.food and onHome(app.downX, app.downY)
	screen.alpha(if pressed then 0.55 else 0.3)
	screen.rect(20, 22, 54, 54, INK, 17)
	screen.alpha(1)
	screen.rect(39, 32, 7, 14, rgb("#FFC93C"):Lerp(PAPER, gray), 2)
	screen.circle(47, 53, 12, rgb("#5DBB63"):Lerp(rgb("#9A9A9A"), gray))
	screen.circle(43, 56, 4.5, rgb("#3F9BDC"):Lerp(rgb("#808080"), gray))
end

return app
