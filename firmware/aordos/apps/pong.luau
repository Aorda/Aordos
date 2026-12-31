--@name Pong
--@color #E8622C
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
-- You against the computer. Drag anywhere to move your paddle on the left.

local app = {}

local W, H = screen.width, screen.height
local BACK = Color3.fromHex("#12172B")
local NET = Color3.fromHex("#2C3558")
local PAPER = Color3.fromHex("#F5EFE1")
local BALL = Color3.fromHex("#E8622C")
local SOFT = Color3.fromHex("#8B96BF")

local PADDLE_W, PADDLE_H, RADIUS = 16, 96, 11
local WIN = 7

-- What makes a level hard. Change these numbers to tune the game.
--   ball: speed at the start, faster: how much each hit adds, top: highest speed
--   computer: how fast its paddle moves
--   miss: how far it may aim beside the ball. Above 59 it sometimes misses completely
--   smart: it works out where the ball will arrive instead of following it
local LEVELS = {
	{ name = "Easy", text = "Slow ball", color = Color3.fromHex("#2F7D5B"), ball = 320, faster = 1.04, top = 620, computer = 190, miss = 70, smart = false },
	{ name = "Normal", text = "A fair match", color = Color3.fromHex("#2448D8"), ball = 400, faster = 1.06, top = 850, computer = 340, miss = 58, smart = false },
	{ name = "Hard", text = "Fast and clever", color = Color3.fromHex("#B8323F"), ball = 500, faster = 1.07, top = 1050, computer = 450, miss = 62, smart = true },
}

local level = LEVELS[2]
local mode = "menu" -- "menu", "play" or "over"
local you = { x = 36, y = H / 2, score = 0 }
local computer = { x = W - 36, y = H / 2, score = 0 }
local ball = { x = W / 2, y = H / 2, vx = 0, vy = 0 }
local speed = 0
local pause = 0 -- seconds until the ball moves
local aim = 0 -- how far the computer aims beside the ball
local hold = nil -- the finger on the paddle
local keys = {}

-- Buttons: a list of { x, y, w, h, action } for the screen that is showing
local pressed = nil
local menu, over = {}, {}

local function serve(direction)
	ball.x, ball.y = W / 2, H / 2
	speed = level.ball
	local angle = (math.random() - 0.5) * 0.9
	ball.vx, ball.vy = math.cos(angle) * direction, math.sin(angle)
	aim = (math.random() * 2 - 1) * level.miss
	pause = 0.8
end

local function play()
	mode, hold = "play", nil
	you.score, computer.score = 0, 0
	you.y, computer.y = H / 2, H / 2
	serve(if math.random() < 0.5 then 1 else -1)
end

for i, entry in LEVELS do
	table.insert(menu, {
		x = 40 + (i - 1) * 247, y = 156, w = 226, h = 190, level = entry,
		action = function()
			level = entry
			play()
		end,
	})
end
table.insert(over, { x = 130, y = 292, w = 260, h = 70, text = "Play again", action = play })
table.insert(over, { x = 410, y = 292, w = 260, h = 70, text = "Difficulty", action = function() mode = "menu" end })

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

function app.input(event)
	if event.kind == "keyDown" then
		keys[event.key] = true
		pressKey(event.key)
	elseif event.kind == "keyUp" then
		keys[event.key] = nil
	elseif mode == "play" then
		if event.kind == "touchDown" then
			hold = { finger = event.finger, offset = you.y - event.y }
		elseif hold and hold.finger == event.finger then
			if event.kind == "touchMove" then
				move(you, event.y + hold.offset)
				hold.offset = you.y - event.y -- at the edge, turning back works at once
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
	if direction == 1 then aim = (math.random() * 2 - 1) * level.miss end
end

local function step(dt)
	local before = ball.x
	ball.x += ball.vx * speed * dt
	ball.y += ball.vy * speed * dt
	if ball.y < RADIUS then ball.y, ball.vy = RADIUS, math.abs(ball.vy) end
	if ball.y > H - RADIUS then ball.y, ball.vy = H - RADIUS, -math.abs(ball.vy) end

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
end

local function point(player, direction)
	player.score += 1
	if player.score == WIN then
		mode, pause, hold = "over", 0.5, nil
	else
		serve(direction)
	end
end

function app.update(dt)
	if mode == "menu" then return end
	if mode == "play" then
		if keys.up or keys.w then move(you, you.y - 560 * dt) end
		if keys.down or keys.s then move(you, you.y + 560 * dt) end
		moveComputer(dt)
	end
	if pause > 0 then
		pause -= dt
		return
	end
	if mode == "over" then return end
	for _ = 1, 4 do step(dt / 4) end
	if ball.x < -RADIUS then point(computer, 1) elseif ball.x > W + RADIUS then point(you, -1) end
end

local function drawMenu()
	screen.text("Pong", W / 2, 34, PAPER, "large", "center")
	screen.text("Choose the difficulty", W / 2, 92, SOFT, "normal", "center")
	for _, b in menu do
		local inset = if b == pressed then 5 else 0
		if b.level == level then screen.rect(b.x - 5, b.y - 5, b.w + 10, b.h + 10, PAPER, 25) end
		screen.rect(b.x + inset, b.y + inset, b.w - 2 * inset, b.h - 2 * inset, b.level.color, 20)
		screen.text(b.level.name, b.x + b.w / 2, b.y + 52, PAPER, "large", "center")
		screen.text(b.level.text, b.x + b.w / 2, b.y + 112, PAPER, "small", "center")
	end
	screen.text(`First to {WIN} points wins`, W / 2, 376, SOFT, "small", "center")
end

function app.draw()
	screen.clear(BACK)
	if mode == "menu" then
		drawMenu()
		return
	end
	if mode == "play" then
		for y = 10, H, 34 do
			screen.rect(W / 2 - 2, y, 4, 18, NET, 2)
		end
	end
	screen.text(you.score, W / 2 - 60, 8, NET, "huge", "right")
	screen.text(computer.score, W / 2 + 60, 8, NET, "huge")
	screen.rect(you.x - PADDLE_W / 2, you.y - PADDLE_H / 2, PADDLE_W, PADDLE_H, PAPER, 6)
	screen.rect(computer.x - PADDLE_W / 2, computer.y - PADDLE_H / 2, PADDLE_W, PADDLE_H, PAPER, 6)

	if mode == "over" then
		screen.text(if you.score == WIN then "You win" else "Computer wins", W / 2, 160, PAPER, "large", "center")
		screen.text(level.name, W / 2, 218, SOFT, "normal", "center")
		for _, b in over do
			screen.rect(b.x, b.y, b.w, b.h, if b == pressed then SOFT else NET, 16)
			screen.text(b.text, b.x + b.w / 2, b.y + 19, PAPER, "normal", "center")
		end
	else
		screen.circle(ball.x, ball.y, RADIUS, BALL)
		if you.score + computer.score == 0 and pause > 0 then
			screen.text("Drag up and down", W / 4, H - 60, SOFT, "small", "center")
			screen.text(level.name, W * 3 / 4, H - 60, SOFT, "small", "center")
		end
	end
end

return app
