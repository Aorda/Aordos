--@name System
--@color #2F7D5B
--@fullscreen
--@part Block 0,0.25,0 4.4,0.5,3.4 #3A4060
--@part Block 0,3.9,0 6.4,7,1 #2F62E8 -7,0,0
--@part Block 0,5.3,0.42 5.8,3.5,0.5 #10142A -7,0,0
--@part Block 0,5.75,0.66 5.3,2,0.1 #6FB7F2 -7,0,0 glow
--@part Block 0,4.6,0.74 5.3,0.9,0.1 #4CB86A -7,0,0 glow
--@part Ball 1.5,6,0.68 0.8,0.8,0.12 #FFD45C -7,0,0 glow
--@part Block -1.2,5.2,0.78 0.8,0.9,0.1 #F5EFE1 -7,0,0 glow
--@part Block -2.25,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block -0.75,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0.75,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 2.25,2.95,0.85 1.1,0.62,0.3 #FF8A3C -7,0,0
--@part Block -2.25,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block -0.75,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0.75,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 2.25,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0,1.15,1.07 3.6,0.6,0.3 #F5EFE1 -7,0,0
-- The workshop of Aordos. Five glass tubes show how full its storage and memory are, right now.

local app = {}

local PAPER, INK, SOFT = Color3.fromHex("#F5EFE1"), Color3.fromHex("#141828"), Color3.fromHex("#B9D6CC")
local vec = vector.create
local function rgb(hex) return Color3.fromHex(hex) end
local function part(group, shape, x, y, z, sx, sy, sz, color, turn, solid, glows)
	return stage.part(group, shape, vec(x, y, z), vec(sx, sy, sz), rgb(color), turn, solid, glows)
end
local UPRIGHT, FACING = vec(0, 0, 90), vec(0, 90, 0)

local EYE, FAR = 5.2, 19 -- the camera looks straight ahead, so places on the screen are easy to work out
local FOCUS = 240 / math.tan(math.rad(18))
local BENCH = 2.02 -- how high the workbench is
local TUBE_Z, TUBE_H, TUBE_D = 1.2, 4.9, 1.5
local PER_STUD = FOCUS / (FAR - TUBE_Z)

local function kb(bytes)
	if bytes < 1024 * 1024 then return string.format("%dKB", bytes // 1024) end
	local s = string.gsub(string.format("%.1fMB", bytes / 1024 / 1024), "%.0MB", "MB")
	return s
end
local TUBES = {
	{ name = { "Program", "storage" }, x = 324, color = "#FFC93C", light = "#FFE9A0", read = function(i) return i.programSize, i.programSpace end },
	{ name = { "Built-in", "chip" }, x = 428, color = "#FF9A3C", light = "#FFD7A8", read = function(i) return i.chipUsed, i.chipSpace end },
	{ name = { "Slow", "memory" }, x = 532, color = "#3FB6F2", light = "#B5E8FF", read = function(i) return i.slowMemory, i.slowMemoryTotal end },
	{ name = { "Fast", "memory" }, x = 636, color = "#FF6FA8", light = "#FFC4DC", read = function(i) return i.fastMemoryTotal - i.fastMemoryFree, i.fastMemoryTotal end },
	{ name = { "This", "app" }, x = 740, color = "#4CD98A", light = "#BFF5D6", read = function(i) return i.appMemory, i.appMemoryLimit end },
}

---------------------------------------------------------------- The workshop, drawn once

local room = stage.group()
part(room, "Block", 0, 7.5, -8, 30, 9.6, 0.2, "#2B6158") -- a board with holes for the tools
for x = -14, 14 do
	for y = 0, 8 do part(room, "Block", x, 3.6 + y, -7.88, 0.16, 0.16, 0.04, "#1C443D", nil, 1, true) end
end
for _, y in { 2.7, 12.4 } do part(room, "Block", 0, y, -7.8, 30.4, 0.3, 0.4, "#C98A4B") end
-- the bench
part(room, "Block", 0, 1.86, 1.5, 34, 0.3, 8.4, "#D9985A")
part(room, "Block", 0, 1.86, 5.72, 34, 0.34, 0.14, "#F0B878")
part(room, "Block", 0, -0.4, 5.55, 34, 4.4, 0.3, "#A8632E")
part(room, "Block", 0, 1.56, 5.72, 34, 0.1, 0.06, "#7A431C")
for i = -3, 3 do part(room, "Block", i * 3.1, -0.4, 5.72, 0.07, 4, 0.04, "#8C4F22") end

-- tools on the wall
local function hang(x, y) part(room, "Cylinder", x, y, -7.6, 0.4, 0.14, 0.14, "#C9CEDC", FACING) end
hang(-9.7, 12)
part(room, "Block", -9.7, 10.6, -7.6, 0.34, 2.6, 0.2, "#C07A41") -- hammer
part(room, "Block", -9.7, 11.8, -7.55, 1.7, 0.62, 0.3, "#5A6178")
part(room, "Wedge", -10.65, 11.8, -7.55, 0.3, 0.62, 0.7, "#5A6178", vec(0, 90, 0))
hang(-7.8, 12)
part(room, "Block", -7.8, 10.7, -7.6, 0.42, 2.2, 0.16, "#C9CEDC", vec(0, 0, 8)) -- wrench
part(room, "Cylinder", -7.96, 11.8, -7.58, 0.2, 1.05, 1.05, "#C9CEDC", FACING)
part(room, "Block", -8.02, 12.1, -7.45, 0.4, 0.6, 0.1, "#2B6158", vec(0, 0, 8))
part(room, "Cylinder", -7.65, 9.6, -7.58, 0.2, 0.85, 0.85, "#C9CEDC", FACING)
part(room, "Cylinder", -7.65, 9.6, -7.5, 0.2, 0.4, 0.4, "#2B6158", FACING)
for i, color in { "#E8483F", "#FFC93C", "#48C8FF" } do -- screwdrivers
	local x = -6.9 + i * 0.8
	part(room, "Cylinder", x, 11.4, -7.5, 1.2, 0.5, 0.5, color, UPRIGHT)
	part(room, "Cylinder", x, 10.1, -7.5, 1.5, 0.16, 0.16, "#C9CEDC", UPRIGHT)
	part(room, "Block", x, 9.3, -7.5, 0.26, 0.2, 0.06, "#C9CEDC")
end
-- small things on the bench
part(room, "Block", -3.7, 2.12, 2.6, 1.3, 0.2, 1.1, "#1E2233", vec(0, 24, 0)) -- a chip
part(room, "Block", -3.7, 2.06, 2.6, 1.7, 0.08, 0.9, "#C9CEDC", vec(0, 24, 0))
part(room, "Cylinder", -3.35, 2.24, 2.75, 0.04, 0.16, 0.16, "#F5EFE1", UPRIGHT)
for i, at in { { -5.2, 3.6 }, { -4.7, 4.1 }, { -2.7, 3.9 } } do
	part(room, "Cylinder", at[1], 2.1, at[2], 0.16, 0.34, 0.34, "#DDE2EE", UPRIGHT)
	part(room, "Block", at[1], 2.2, at[2], 0.24, 0.04, 0.06, "#5A6178", vec(0, i * 50, 0))
end
part(room, "Cylinder", -3.5, 2.5, -1.2, 0.9, 1, 1, "#E8622C", UPRIGHT) -- wire
part(room, "Cylinder", -3.5, 3, -1.2, 0.12, 1.4, 1.4, "#3A4060", UPRIGHT)
part(room, "Cylinder", -3.5, 2.1, -1.2, 0.12, 1.4, 1.4, "#3A4060", UPRIGHT)
-- lamp
part(room, "Block", 5.4, 12.4, -2, 0.07, 2.6, 0.07, "#1E2233")
part(room, "Cylinder", 5.4, 11.7, -2, 0.36, 1.1, 1.1, "#D8322B", UPRIGHT)
part(room, "Cylinder", 5.4, 11.38, -2, 0.44, 3, 3, "#E8483F", UPRIGHT)
part(room, "Ball", 5.4, 11.15, -2, 1.1, 0.6, 1.1, "#FFF1B8", nil, 1, true)
part(room, "Ball", 5.4, 11, -1.6, 3.4, 1.8, 0.1, "#FFE9A0", nil, 0.2, true)
-- the back of the tubes
for _, t in TUBES do
	t.at = (t.x - 400) / PER_STUD
	part(room, "Cylinder", t.at, BENCH + 0.2, TUBE_Z, 0.4, 2.1, 2.1, "#3A4060", UPRIGHT)
	part(room, "Cylinder", t.at, BENCH + 0.44, TUBE_Z, 0.12, 1.8, 1.8, "#C9CEDC", UPRIGHT)
	part(room, "Cylinder", t.at, BENCH + 0.5 + TUBE_H / 2, TUBE_Z, TUBE_H, TUBE_D + 0.14, TUBE_D + 0.14, "#DFF6FF", UPRIGHT, 0.22, true)
end

---------------------------------------------------------------- What moves

for i, t in TUBES do
	t.group = stage.group()
	t.liquid = part(t.group, "Cylinder", 0, 0, 0, 1, TUBE_D, TUBE_D, t.color, UPRIGHT)
	t.top = stage.group()
	part(t.top, "Cylinder", 0, 0, 0, 0.05, TUBE_D, TUBE_D, t.light, UPRIGHT, 1, true)
	t.level, t.wanted = 0, 0
	t.bubbles = {}
	for k = 1, 3 do
		local group = stage.group()
		t.bubbles[k] = { group = group, x = (k - 2) * 0.36, speed = 0.5 + k * 0.17 + i * 0.05, y = k / 3, part = part(group, "Ball", 0, 0, 0, 0.16 + k * 0.03, 0.16 + k * 0.03, 0.1, t.light, nil, 0.8, true) }
	end
	local shine = stage.group()
	part(shine, "Block", t.at - 0.42, BENCH + 0.5 + TUBE_H / 2, TUBE_Z + 0.85, 0.14, TUBE_H - 0.5, 0.02, "#FFFFFF", nil, 0.4, true)
	part(shine, "Cylinder", t.at, BENCH + 0.5 + TUBE_H, TUBE_Z, 0.3, 1.9, 1.9, "#3A4060", UPRIGHT)
	part(shine, "Cylinder", t.at, BENCH + 0.72 + TUBE_H, TUBE_Z, 0.16, 1.1, 1.1, t.color, UPRIGHT)
end
local device = stage.model("system")

stage.sky(rgb("#1F4B45"), rgb("#3C7F72"))
stage.light(vec(0.3, 0.8, 0.6), Color3.new(0.62, 0.63, 0.66), Color3.new(0.46, 0.44, 0.38))
stage.camera(vec(0, EYE, FAR), vec(0, EYE, 0), 36)
stage.backdrop(room)

local info = system.info()
local time, nextRead = 0, 0

function app.update(dt)
	time += dt
	if time >= nextRead then
		nextRead = time + 0.5
		info = system.info()
		for _, t in TUBES do
			t.used, t.total = t.read(info)
			t.wanted = math.clamp(t.used / t.total, 0.015, 1)
		end
	end
	for _, t in TUBES do
		t.level += (t.wanted - t.level) * math.min(1, dt * 3)
		for _, b in t.bubbles do
			b.y += b.speed * dt / TUBE_H
			if b.y > t.level then b.y = 0 end
		end
	end
end

function app.input(event)
	if event.kind == "touchDown" then
		app.pressed = screen.onHomeButton(event.x, event.y)
		if not app.pressed then app.read = true end -- a tap puts the message away
	elseif event.kind == "touchUp" then
		if app.pressed and screen.onHomeButton(event.x, event.y) then system.home() end
		app.pressed = false
	end
end

local function text(s, x, y, color, size, align)
	screen.alpha(0.45)
	screen.text(s, x, y + 2, INK, size, align)
	screen.alpha(1)
	screen.text(s, x, y, color, size, align)
end

-- What is wrong with the files on the chip, and what to do, in words
local function message(s)
	local lines = { "" }
	for word in string.gmatch(s, "%S+") do
		local longer = if lines[#lines] == "" then word else lines[#lines] .. " " .. word
		if screen.textSize(longer, "small") > 660 then table.insert(lines, word) else lines[#lines] = longer end
	end
	local h = #lines * 28 + 104
	screen.rect(40, 84, 720, h, PAPER, 18)
	screen.text("Something is missing", 70, 98, INK, "normal")
	for i, line in lines do screen.text(line, 70, 114 + i * 28, INK, "small") end
	screen.text("Tap to put this away", 730, 84 + h - 36, Color3.fromHex("#A8632E"), "small", "right")
end

function app.draw()
	local bottom = BENCH + 0.5
	for _, t in TUBES do
		local h = math.max(0.06, t.level * (TUBE_H - 0.15))
		stage.resize(t.liquid, vec(h, TUBE_D, TUBE_D))
		stage.move(t.group, vec(t.at, bottom + h / 2, TUBE_Z))
		stage.move(t.top, vec(t.at, bottom + h, TUBE_Z))
		for _, b in t.bubbles do
			stage.show(b.group, h > 0.4 and b.y * TUBE_H < h - 0.15)
			stage.move(b.group, vec(t.at + b.x + math.sin(time * 2 + b.y * 9) * 0.06, bottom + b.y * TUBE_H, TUBE_Z + 0.8))
		end
	end
	stage.move(device, vec(-6.5, BENCH, 0.6), vec(0, math.sin(time * 0.6) * 24 + 8, 0), 0.7)
	stage.draw()

	for _, t in TUBES do
		text(t.name[1], t.x, 88, PAPER, "small", "center")
		text(t.name[2], t.x, 110, PAPER, "small", "center")
		text(kb(t.used or 0), t.x, 421, PAPER, "small", "center")
		text("of " .. kb(t.total or 0), t.x, 446, Color3.fromHex("#F0C795"), "small", "center")
	end
	local s = info.uptime // 1
	text(string.format("%.0f pictures a second", info.fps), 28, 421, PAPER, "small")
	text(string.format("on for %d:%02d:%02d", s // 3600, s // 60 % 60, s % 60), 28, 446, Color3.fromHex("#F0C795"), "small")
	if info.chipProblem and not app.read then message(info.chipProblem) end
	screen.homeButton(app.pressed)
end

return app
