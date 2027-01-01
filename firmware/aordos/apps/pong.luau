--@name Pong
--@color #E8622C
--@fullscreen
--@part Block 0,0.2,0 4.2,0.4,3.6 #2A2F4A
--@part Block 0,2,-0.2 3.6,3.6,2.8 #E8622C
--@part Block 0,5.1,-0.7 3.6,3,1.8 #E8622C
--@part Block -1.85,3.6,-0.4 0.3,6.6,3 #C44A1C
--@part Block 1.85,3.6,-0.4 0.3,6.6,3 #C44A1C
--@part Block 0,5.1,0.3 3.2,2.3,0.3 #10142A -10,0,0
--@part Block -1.15,5.1,0.5 0.22,0.85,0.12 #F5EFE1 -10,0,0 glow
--@part Block 1.15,5.5,0.42 0.22,0.85,0.12 #F5EFE1 -10,0,0 glow
--@part Block 0.2,5,0.52 0.3,0.3,0.12 #FFD45C -10,0,0 glow
--@part Block 0,6.95,-0.2 4,0.9,2.2 #FFC93C 0,0,0 glow
--@part Block 0,3.55,1.5 3.6,0.4,1.4 #2A2F4A 10,0,0
--@part Cylinder -0.9,4,1.5 0.7,0.2,0.2 #D0D4E4 0,0,90
--@part Ball -0.9,4.45,1.5 0.6,0.6,0.6 #D8423A
--@part Ball 0.6,3.8,1.6 0.5,0.4,0.5 #4CD07D 0,0,0 glow
--@part Ball 1.25,3.8,1.6 0.5,0.4,0.5 #5AB4FF 0,0,0 glow
--@part Block 0,1.6,1.25 1.5,1.7,0.1 #C44A1C
--@part Block 0,2.1,1.33 0.7,0.14,0.1 #FFC93C 0,0,0 glow
-- You against the computer, on a glowing table. Drag anywhere to move your paddle on the left.
-- The game itself is flat: a field of 800 x 428. Only drawing turns it into a table.

local app = {}

local W, H = 800, 428
local PAPER, INK = Color3.fromHex("#F5EFE1"), Color3.fromHex("#141828")
local PADDLE_W, PADDLE_H, RADIUS = 16, 96, 11
local WIN = 7

-- What makes a level hard. Change these numbers to tune the game.
--   ball: speed at the start, faster: how much each hit adds, top: highest speed
--   computer: how fast its paddle moves
--   miss: how far it may aim beside the ball. Above 59 it sometimes misses completely
--   smart: it works out where the ball will arrive instead of following it
--   color, neon: of its button and of the lights on the table
local LEVELS = {
	{ name = "Easy", text = "Slow ball", color = Color3.fromHex("#2F8F5F"), neon = Color3.fromHex("#4CF09A"), ball = 320, faster = 1.04, top = 620, computer = 190, miss = 70, smart = false },
	{ name = "Normal", text = "A fair match", color = Color3.fromHex("#2A55E0"), neon = Color3.fromHex("#48C8FF"), ball = 400, faster = 1.06, top = 850, computer = 340, miss = 58, smart = false },
	{ name = "Hard", text = "Fast and clever", color = Color3.fromHex("#C8324A"), neon = Color3.fromHex("#FF4F7B"), ball = 500, faster = 1.07, top = 1050, computer = 450, miss = 62, smart = true },
}

local level = LEVELS[2]
local mode = "menu" -- "menu", "play" or "over". In the menu, the computer plays against itself
local you = { x = 36, y = H / 2, score = 0 }
local computer = { x = W - 36, y = H / 2, score = 0 }
local ball = { x = W / 2, y = H / 2, vx = 0, vy = 0 }
local speed = 0
local pause = 0 -- seconds until the ball moves
local aim, aim2 = 0, 0 -- how far the computer aims beside the ball; aim2 is for the left side in the menu
local hold = nil -- the finger on the paddle
local keys = {}

---------------------------------------------------------------- The table

local vec = vector.create
local function rgb(hex) return Color3.fromHex(hex) end
local SCALE = 0.03 -- studs for one unit of the field
local function onTable(x, y, height) return vec((x - W / 2) * SCALE, height, (y - H / 2) * SCALE) end
local function part(group, shape, x, y, z, sx, sy, sz, color, turn, solid, glows)
	return stage.part(group, shape, vec(x, y, z), vec(sx, sy, sz), if type(color) == "string" then rgb(color) else color, turn, solid, glows)
end
local UPRIGHT = vec(0, 0, 90)

local random = 11
local function dice(from, to)
	random = (random * 1103515245 + 12345) % 2147483648
	return from + (to - from) * (random / 2147483648)
end

local room = stage.group() -- drawn once
-- an arcade carpet: dark, with bright shapes that mean nothing at all
part(room, "Block", 0, -5.1, 0, 60, 0.2, 50, "#1A1840")
local CARPET = { "#FF4F9A", "#38D6E8", "#FFC93C", "#7A5CFF", "#4CF09A", "#FF8A3C" }
for i = 0, 119 do
	local x, z = (i % 15 - 7) * 3.1 + dice(-1, 1), (i // 15 - 4.2) * 3.3 + dice(-1, 1)
	local turn, kind = dice(0, 180), i % 5
	local color = rgb(CARPET[math.floor(dice(1, 6.99))]):Lerp(rgb("#1A1840"), 0.25)
	if kind == 0 then part(room, "Block", x, -4.95, z, dice(1.2, 2), 0.05, 0.22, color, vec(0, turn, 0), 1, true)
	elseif kind == 1 then part(room, "Cylinder", x, -4.95, z, 0.05, 0.8, 0.8, color, UPRIGHT, 1, true)
	elseif kind == 2 then for k = 0, 2 do part(room, "Block", x + k * 0.55, -4.95, z + k % 2 * 0.45, 0.75, 0.05, 0.18, color, vec(0, if k % 2 == 0 then -40 else 40, 0), 1, true) end
	elseif kind == 3 then part(room, "Block", x, -4.95, z, 0.75, 0.05, 0.75, color, vec(0, turn, 0), 1, true) part(room, "Block", x, -4.92, z, 0.45, 0.05, 0.45, "#1A1840", vec(0, turn, 0), 1, true)
	else part(room, "Block", x, -4.95, z, 0.16, 0.05, 1, color, vec(0, turn, 0), 1, true) part(room, "Block", x, -4.94, z, 1, 0.05, 0.16, color, vec(0, turn, 0), 1, true) end
end
-- the shadow of the table, its legs and its body
part(room, "Block", 0.6, -4.85, 0.9, 27.5, 0.05, 16, "#05061A", nil, 0.55, true)
part(room, "Block", 0, -1.1, 0, 26.6, 1.5, 15.4, "#3B2A6B")
part(room, "Block", 0, -0.42, 0, 27.2, 0.3, 16, "#5B43A0")
part(room, "Block", 0, -0.2, 0, 24.6, 0.3, 13.5, "#0B1030")
for i = -7, 7 do part(room, "Block", i * 1.6, -0.04, 0, 0.03, 0.02, 13.2, "#1B2658", nil, 1, true) end -- a faint grid
for i = -3, 3 do part(room, "Block", 0, -0.04, i * 1.85, 24.4, 0.02, 0.03, "#1B2658", nil, 1, true) end
for side = -1, 1, 2 do -- the edge
	part(room, "Block", 0, 0.12, side * 7.2, 26.4, 0.75, 0.75, "#6D53BE")
	part(room, "Block", side * 12.85, 0.12, 0, 0.75, 0.75, 13.7, "#6D53BE")
	for other = -1, 1, 2 do part(room, "Cylinder", side * 12.85, 0.2, other * 7.2, 0.9, 1.3, 1.3, "#8C73DD", UPRIGHT) part(room, "Cylinder", side * 12.85, 0.68, other * 7.2, 0.06, 0.7, 0.7, "#FFC93C", UPRIGHT, 1, true) end
end
-- the lights that take the colour of the level
local neon = {}
local function light(group, x, y, z, sx, sy, sz, strength) table.insert(neon, { part = part(group, "Block", x, y, z, sx, sy, sz, "#FFFFFF", nil, 1, true), strength = strength }) end
for i = -5, 5 do light(room, 0, -0.02, i * 1.2, 0.12, 0.03, 0.65, 0.75) end
for i = 0, 23 do -- the circle in the middle
	local a = i / 24 * 2 * math.pi
	table.insert(neon, { part = part(room, "Block", math.sin(a) * 2.3, -0.02, math.cos(a) * 2.3, 0.64, 0.03, 0.1, "#FFFFFF", vec(0, i * 15, 0), 1, true), strength = 0.6 })
end
light(room, -12.3, -0.02, 0, 0.1, 0.03, 13, 0.5)
light(room, 12.3, -0.02, 0, 0.1, 0.03, 13, 0.5)
light(room, 0, -0.42, 8.03, 27.2, 0.12, 0.05, 1)
for side = -1, 1, 2 do
	light(room, 0, 0.5, side * 6.9, 25, 0.1, 0.16, 0.7)
	light(room, side * 12.55, 0.5, 0, 0.16, 0.1, 13.7, 0.7)
end
-- the scoreboard, turned towards you
local TILT = vec(-62, 0, 0)
local board = stage.group(room)
stage.move(board, vec(0, 1.1, -8.9), TILT)
part(board, "Block", 0, 0, -0.2, 9, 2.7, 0.3, "#3A2C74")
part(board, "Block", 0, 0, -0.08, 8.6, 2.35, 0.2, "#0B0E22")
part(board, "Block", 0, 0.35, 0.06, 0.24, 0.24, 0.04, "#F5EFE1", nil, 1, true)
part(board, "Block", 0, -0.35, 0.06, 0.24, 0.24, 0.04, "#F5EFE1", nil, 1, true)
-- each digit is seven little lamps: top, upper left, upper right, middle, lower left, lower right, bottom
local SEGMENTS = { { 0, 0.82, 0.78, 0.18 }, { -0.47, 0.42, 0.18, 0.7 }, { 0.47, 0.42, 0.18, 0.7 }, { 0, 0, 0.78, 0.18 }, { -0.47, -0.42, 0.18, 0.7 }, { 0.47, -0.42, 0.18, 0.7 }, { 0, -0.82, 0.78, 0.18 } }
local DIGITS = { [0] = "1110111", "0010010", "1011101", "1011011", "0111010", "1101011", "1101111", "1010010", "1111111", "1111011" }
local digits = {}
for i, x in { -2.2, 2.2 } do
	digits[i] = {}
	for k, s in SEGMENTS do digits[i][k] = part(board, "Block", x + s[1], s[2], 0.06, s[3], s[4], 0.04, "#1A2040", nil, 1, true) end
end

local rails = { stage.group(), stage.group(), stage.group(), stage.group() } -- top, bottom, left, right: they light up when they are hit
local railParts = {
	part(rails[1], "Block", 0, 0.52, -6.9, 25, 0.1, 0.16, "#FFFFFF", nil, 1, true),
	part(rails[2], "Block", 0, 0.52, 6.9, 25, 0.1, 0.16, "#FFFFFF", nil, 1, true),
	part(rails[3], "Block", -12.55, 0.52, 0, 0.16, 0.1, 13.7, "#FFFFFF", nil, 1, true),
	part(rails[4], "Block", 12.55, 0.52, 0, 0.16, 0.1, 13.7, "#FFFFFF", nil, 1, true),
}
local flash = { 0, 0, 0, 0 }

local paddles = {}
for i, color in { "#FFC93C", "#FF6FA8" } do
	local group = stage.group()
	part(group, "Block", 0.1, 0.02, 0.12, 0.7, 0.03, PADDLE_H * SCALE + 0.15, "#000010", nil, 0.5, true)
	part(group, "Block", 0, 0.3, 0, PADDLE_W * SCALE + 0.08, 0.55, PADDLE_H * SCALE, color)
	paddles[i] = { group = group, light = part(group, "Block", 0, 0.6, 0, 0.26, 0.08, PADDLE_H * SCALE - 0.25, "#FFFFFF", nil, 1, true), color = rgb(color), glow = 0 }
end
local TRAIL = 7
local trail = {}
for i = 1, TRAIL do
	local group = stage.group()
	trail[i] = { group = group, part = part(group, "Cylinder", 0, 0, 0, 0.05, 0.72 - i * 0.06, 0.72 - i * 0.06, "#FF8A3C", UPRIGHT, 0.5, true), x = 0, y = 0 }
end
local ballGroup = stage.group()
part(ballGroup, "Cylinder", 0.12, -0.38, 0.14, 0.04, 0.8, 0.8, "#000010", UPRIGHT, 0.5, true)
part(ballGroup, "Ball", 0, 0, 0, 0.82, 0.82, 0.82, "#FFF3D6", nil, 1, true)

local sparks = {}
for i = 1, 26 do
	local group = stage.group()
	sparks[i] = { group = group, part = part(group, "Block", 0, 0, 0, 0.2, 0.2, 0.2, "#FFFFFF", nil, 1, true), life = 0, x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0 }
	stage.show(group, false)
end
local nextSpark = 1
local function burst(x, y, count, color, power)
	for _ = 1, count do
		local s = sparks[nextSpark]
		nextSpark = nextSpark % #sparks + 1
		local a = math.random() * 2 * math.pi
		local p = onTable(x, y, 0.5)
		s.life, s.x, s.y, s.z = 0.3 + math.random() * 0.4, p.x, p.y, p.z
		s.vx, s.vy, s.vz = math.cos(a) * power * math.random(), 3 + math.random() * power, math.sin(a) * power * math.random()
		stage.paint(s.part, color)
		stage.show(s.group, true)
	end
end

stage.sky(rgb("#0A0A24"), rgb("#1A1840"))
stage.light(vec(0.3, 0.9, 0.5), Color3.new(0.55, 0.55, 0.68), Color3.new(0.5, 0.48, 0.45))
stage.camera(vec(0, 26, 10.6), vec(0, 0, -0.75), 38)

local shownLevel, shownScore = nil, nil
local function paintRoom() -- colours that belong to the backdrop
	local score = you.score * 10 + computer.score
	if shownLevel == level and shownScore == score then return end
	for _, n in neon do stage.paint(n.part, rgb("#0B1030"):Lerp(level.neon, n.strength)) end
	for i, player in { you, computer } do
		for k, lamp in digits[i] do
			local on = string.sub(DIGITS[player.score], k, k) == "1"
			stage.paint(lamp, if on then paddles[i].color else rgb("#1A2040"))
		end
	end
	shownLevel, shownScore = level, score
	stage.backdrop(room)
end

---------------------------------------------------------------- The game

-- Buttons: a list of { x, y, w, h, action } for the screen that is showing
local pressed = nil
local menu, over = {}, {}

local function serve(direction)
	ball.x, ball.y = W / 2, H / 2
	speed = level.ball
	local angle = (math.random() - 0.5) * 0.9
	ball.vx, ball.vy = math.cos(angle) * direction, math.sin(angle)
	aim, aim2 = (math.random() * 2 - 1) * level.miss, (math.random() * 2 - 1) * level.miss
	pause = 0.8
	for _, t in trail do t.x, t.y = ball.x, ball.y end
end

local function play()
	mode, hold = "play", nil
	you.score, computer.score = 0, 0
	you.y, computer.y = H / 2, H / 2
	serve(if math.random() < 0.5 then 1 else -1)
end
local function showMenu()
	mode, hold = "menu", nil
	you.score, computer.score = 0, 0
	serve(1)
end

for i, entry in LEVELS do
	table.insert(menu, {
		x = 61 + (i - 1) * 232, y = 266, w = 214, h = 108, level = entry,
		action = function()
			level = entry
			play()
		end,
	})
end
table.insert(over, { x = 142, y = 268, w = 250, h = 68, text = "Play again", action = play })
table.insert(over, { x = 408, y = 268, w = 250, h = 68, text = "Difficulty", action = showMenu })

local function buttonAt(x, y)
	for _, b in if mode == "menu" then menu elseif mode == "over" and pause <= 0 then over else {} do
		if x >= b.x and x < b.x + b.w and y >= b.y and y < b.y + b.h then return b end
	end
	return nil
end

local function move(paddle, y)
	paddle.y = math.clamp(y, PADDLE_H / 2, H - PADDLE_H / 2)
end

local function pressKey(key)
	if mode == "menu" then
		local i = table.find(LEVELS, level) or 2
		if key == "left" then level = LEVELS[math.max(i - 1, 1)] end
		if key == "right" then level = LEVELS[math.min(i + 1, #LEVELS)] end
		if key == "enter" or key == "space" then play() end
	elseif mode == "over" and pause <= 0 then
		if key == "enter" or key == "space" then play() end
	end
end

local FINGER = 1.36 -- the table is smaller than the field, so the paddle stays under the finger
function app.input(event)
	if event.kind == "keyDown" then
		keys[event.key] = true
		pressKey(event.key)
	elseif event.kind == "keyUp" then
		keys[event.key] = nil
	elseif event.kind == "touchDown" and screen.onHomeButton(event.x, event.y) then
		app.homeFinger = event.finger
	elseif event.finger == app.homeFinger then
		if event.kind == "touchUp" then
			app.homeFinger = nil
			if screen.onHomeButton(event.x, event.y) then system.home() end
		end
	elseif mode == "play" then
		if event.kind == "touchDown" then
			hold = { finger = event.finger, offset = you.y - event.y * FINGER }
		elseif hold and hold.finger == event.finger then
			if event.kind == "touchMove" then
				move(you, event.y * FINGER + hold.offset)
				hold.offset = you.y - event.y * FINGER -- at the edge, turning back works at once
			else
				hold = nil
			end
		end
	elseif event.kind == "touchDown" then
		pressed = buttonAt(event.x, event.y)
	elseif event.kind == "touchMove" then
		if pressed and buttonAt(event.x, event.y) ~= pressed then pressed = nil end
	else
		local b = pressed
		pressed = nil
		if b then b.action() end
	end
end

local function bounce(paddle, direction)
	local hit = (ball.y - paddle.y) / (PADDLE_H / 2) -- -1 at the top, 1 at the bottom
	local angle = math.clamp(hit, -1, 1) * 0.95
	speed = math.min(speed * level.faster, level.top)
	ball.vx, ball.vy = math.cos(angle) * direction, math.sin(angle)
	if direction == 1 then aim = (math.random() * 2 - 1) * level.miss else aim2 = (math.random() * 2 - 1) * level.miss end
	local side = if paddle == you then 1 else 2
	paddles[side].glow = 1
	burst(ball.x, ball.y, 7, paddles[side].color, 6)
end

local function step(dt)
	local before = ball.x
	ball.x += ball.vx * speed * dt
	ball.y += ball.vy * speed * dt
	if ball.y < RADIUS then
		ball.y, ball.vy, flash[1] = RADIUS, math.abs(ball.vy), 1
	end
	if ball.y > H - RADIUS then
		ball.y, ball.vy, flash[2] = H - RADIUS, -math.abs(ball.vy), 1
	end

	local edge = you.x + PADDLE_W / 2 + RADIUS
	if ball.vx < 0 and before >= edge and ball.x < edge and math.abs(ball.y - you.y) < PADDLE_H / 2 + RADIUS then
		ball.x = edge
		bounce(you, 1)
	end
	edge = computer.x - PADDLE_W / 2 - RADIUS
	if ball.vx > 0 and before <= edge and ball.x > edge and math.abs(ball.y - computer.y) < PADDLE_H / 2 + RADIUS then
		ball.x = edge
		bounce(computer, -1)
	end
end

-- Where the ball will be when it reaches the computer, with bounces off the walls
local function arrival()
	local y = ball.y + ball.vy / ball.vx * (computer.x - ball.x) - RADIUS
	local room = H - 2 * RADIUS
	y = y % (2 * room)
	return (if y > room then 2 * room - y else y) + RADIUS
end

local function moveComputer(dt)
	local target = H / 2
	if ball.vx > 0 then target = (if level.smart then arrival() else ball.y) + aim end
	move(computer, computer.y + math.clamp(target - computer.y, -level.computer * dt, level.computer * dt))
	if mode == "menu" then
		target = if ball.vx < 0 then ball.y + aim2 else H / 2
		move(you, you.y + math.clamp(target - you.y, -level.computer * dt, level.computer * dt))
	end
end

local function point(player, direction)
	local side = if player == you then 4 else 3
	flash[side] = 1
	burst(if side == 4 then W - 10 else 10, ball.y, 14, paddles[if player == you then 1 else 2].color, 9)
	if mode == "menu" then
		serve(direction)
		return
	end
	player.score += 1
	if player.score == WIN then
		mode, pause, hold = "over", 0.5, nil
	else
		serve(direction)
	end
end

local cheer = 0
function app.start() showMenu() end
function app.update(dt)
	for i = 1, 4 do flash[i] = math.max(0, flash[i] - dt * 3.5) end
	for _, p in paddles do p.glow = math.max(0, p.glow - dt * 4) end
	for _, s in sparks do
		if s.life > 0 then
			s.life -= dt
			s.vy -= 20 * dt
			s.x += s.vx * dt
			s.y += s.vy * dt
			s.z += s.vz * dt
			if s.y < 0.1 then s.y, s.vy = 0.1, -s.vy * 0.4 end
			if s.life <= 0 then stage.show(s.group, false) end
		end
	end
	if mode == "over" and you.score == WIN then -- fireworks for the winner
		cheer -= dt
		if cheer <= 0 then
			cheer = 0.35
			burst(math.random(120, W - 120), math.random(60, H - 60), 9, rgb(CARPET[math.random(1, #CARPET)]), 9)
		end
	end
	if mode ~= "over" then
		if mode == "play" then
			if keys.up or keys.w then move(you, you.y - 560 * dt) end
			if keys.down or keys.s then move(you, you.y + 560 * dt) end
		end
		moveComputer(dt)
	end
	if pause > 0 then
		pause -= dt
		return
	end
	if mode == "over" then return end
	for _ = 1, 4 do step(dt / 4) end
	for i = TRAIL, 2, -1 do trail[i].x, trail[i].y = trail[i - 1].x, trail[i - 1].y end
	trail[1].x, trail[1].y = ball.x, ball.y
	if ball.x < -RADIUS then point(computer, 1) elseif ball.x > W + RADIUS then point(you, -1) end
end

---------------------------------------------------------------- Drawing

local function text(s, x, y, size, color)
	screen.alpha(0.5)
	screen.text(s, x, y + 3, INK, size, "center")
	screen.alpha(1)
	screen.text(s, x, y, color or PAPER, size, "center")
end

local function note(s, y) -- small text on a dark strip, so the lines of the table do not disturb it
	local wide = #s * 12 + 32
	screen.alpha(0.75)
	screen.rect(400 - wide / 2, y - 5, wide, 36, INK, 14)
	screen.alpha(1)
	screen.text(s, 400, y, PAPER, "small", "center")
end

local function drawTable()
	paintRoom()
	for i, p in railParts do -- they only exist while they flash: what does not move belongs to the room
		stage.show(rails[i], flash[i] > 0)
		if flash[i] > 0 then stage.paint(p, level.neon:Lerp(Color3.new(1, 1, 1), 0.4 + flash[i] * 0.6), math.min(1, flash[i] * 1.5)) end
	end
	for i, player in { you, computer } do
		stage.move(paddles[i].group, onTable(player.x, player.y, 0))
		stage.paint(paddles[i].light, paddles[i].color:Lerp(Color3.new(1, 1, 1), 0.45 + paddles[i].glow * 0.55))
	end
	local flying = mode ~= "over"
	stage.show(ballGroup, flying)
	stage.move(ballGroup, onTable(ball.x, ball.y, 0.42))
	for i, t in trail do
		stage.show(t.group, flying and pause <= 0)
		stage.move(t.group, onTable(t.x, t.y, 0.06))
		stage.paint(t.part, level.neon:Lerp(rgb("#FF8A3C"), i / TRAIL), 0.5 * (1 - i / (TRAIL + 1)))
	end
	for _, s in sparks do
		if s.life > 0 then stage.move(s.group, vec(s.x, s.y, s.z), vec(s.life * 400, s.life * 300, 0), math.min(1, s.life * 3)) end
	end
	stage.draw()
end

function app.draw()
	drawTable()
	screen.homeButton(app.homeFinger ~= nil)
	if mode == "menu" then
		text("PONG", 400, 178, "large")
		for _, b in menu do
			local down = if b == pressed then 4 else 0
			if b.level == level then screen.rect(b.x - 5, b.y - 5 + down, b.w + 10, b.h + 10, PAPER, 25) end
			screen.button("", b.x, b.y, b.w, b.h, b.level.color, b == pressed)
			screen.text(b.level.name, b.x + b.w / 2, b.y + down + 14, PAPER, "large", "center")
			screen.text(b.level.text, b.x + b.w / 2, b.y + down + 70, PAPER, "small", "center")
		end
		note(`First to {WIN} points wins`, 391)
	elseif mode == "over" then
		text(if you.score == WIN then "You win!" else "The computer wins", 400, 176, "large", if you.score == WIN then paddles[1].color else PAPER)
		for _, b in over do screen.button(b.text, b.x, b.y, b.w, b.h, level.color, b == pressed) end
	elseif you.score + computer.score == 0 and pause > 0 then
		note("Drag up and down", 391)
	end
end

return app
