--@name Pong
--@color #E8622C
--@|............
--@|.#..........
--@|.#..........
--@|.#.....##...
--@|.#.....##...
--@|............
--@|..........#.
--@|..........#.
--@|..........#.
--@|..........#.
--@|............
--@|............
-- Drag on the left half to move your paddle. A finger on the right half
-- takes over from the computer, so two people can play.

local app = {}

local W, H = screen.width, screen.height
local BACK = Color3.fromHex("#12172B")
local NET = Color3.fromHex("#2C3558")
local PAPER = Color3.fromHex("#F5EFE1")
local BALL = Color3.fromHex("#E8622C")
local SOFT = Color3.fromHex("#8B96BF")

local PADDLE_W, PADDLE_H, RADIUS = 16, 96, 11
local WIN = 7

local left = { x = 36, y = H / 2, score = 0 }
local right = { x = W - 36, y = H / 2, score = 0 }
local ball = { x = W / 2, y = H / 2, vx = 0, vy = 0 }
local speed = 0
local pause = 1 -- seconds until the ball moves
local winner = nil
local twoPlayers = false
local fingers = {} -- which paddle each finger holds
local keys = {}

local function serve(direction)
	ball.x, ball.y = W / 2, H / 2
	speed = 380
	local angle = (math.random() - 0.5) * 0.9
	ball.vx, ball.vy = math.cos(angle) * direction, math.sin(angle)
	pause = 0.8
end

local function newGame()
	left.score, right.score, winner = 0, 0, nil
	serve(if math.random() < 0.5 then 1 else -1)
end

local function move(paddle, y)
	paddle.y = math.clamp(y, PADDLE_H / 2, H - PADDLE_H / 2)
end

function app.start()
	newGame()
end

function app.input(event)
	if event.kind == "touchDown" then
		if winner and pause <= 0 then
			newGame()
			return
		end
		local paddle = if event.x < W / 2 then left else right
		if paddle == right then twoPlayers = true end
		fingers[event.finger] = { paddle = paddle, offset = paddle.y - event.y }
	elseif event.kind == "touchMove" then
		local hold = fingers[event.finger]
		if hold then move(hold.paddle, event.y + hold.offset) end
	elseif event.kind == "touchUp" then
		fingers[event.finger] = nil
	elseif event.kind == "keyDown" then
		keys[event.key] = true
	elseif event.kind == "keyUp" then
		keys[event.key] = nil
	end
end

local function bounce(paddle, direction)
	local hit = (ball.y - paddle.y) / (PADDLE_H / 2) -- -1 at the top, 1 at the bottom
	local angle = math.clamp(hit, -1, 1) * 0.95
	speed = math.min(speed * 1.06, 900)
	ball.vx, ball.vy = math.cos(angle) * direction, math.sin(angle)
end

local function step(dt)
	local before = ball.x
	ball.x += ball.vx * speed * dt
	ball.y += ball.vy * speed * dt
	if ball.y < RADIUS then ball.y, ball.vy = RADIUS, math.abs(ball.vy) end
	if ball.y > H - RADIUS then ball.y, ball.vy = H - RADIUS, -math.abs(ball.vy) end

	local edge = left.x + PADDLE_W / 2 + RADIUS
	if ball.vx < 0 and before >= edge and ball.x < edge and math.abs(ball.y - left.y) < PADDLE_H / 2 + RADIUS then
		ball.x = edge
		bounce(left, 1)
	end
	edge = right.x - PADDLE_W / 2 - RADIUS
	if ball.vx > 0 and before <= edge and ball.x > edge and math.abs(ball.y - right.y) < PADDLE_H / 2 + RADIUS then
		ball.x = edge
		bounce(right, -1)
	end
end

local function point(paddle, direction)
	paddle.score += 1
	if paddle.score == WIN then
		winner, pause = paddle, 0.6
	else
		serve(direction)
	end
end

function app.update(dt)
	if keys.up or keys.w then move(left, left.y - 520 * dt) end
	if keys.down or keys.s then move(left, left.y + 520 * dt) end

	if not twoPlayers and not winner then
		-- The computer follows the ball, but only so fast
		local target = if ball.vx > 0 then ball.y else H / 2
		move(right, right.y + math.clamp(target - right.y, -330 * dt, 330 * dt))
	end

	if pause > 0 then
		pause -= dt
		return
	end
	if winner then return end
	for _ = 1, 4 do step(dt / 4) end
	if ball.x < -RADIUS then point(right, 1) elseif ball.x > W + RADIUS then point(left, -1) end
end

function app.draw()
	screen.clear(BACK)
	for y = 10, H, 34 do
		screen.rect(W / 2 - 2, y, 4, 18, NET, 2)
	end
	screen.text(left.score, W / 2 - 60, 8, NET, "huge", "right")
	screen.text(right.score, W / 2 + 60, 8, NET, "huge")

	screen.rect(left.x - PADDLE_W / 2, left.y - PADDLE_H / 2, PADDLE_W, PADDLE_H, PAPER, 6)
	screen.rect(right.x - PADDLE_W / 2, right.y - PADDLE_H / 2, PADDLE_W, PADDLE_H, PAPER, 6)

	if winner then
		local title = if winner == left then (if twoPlayers then "Left wins" else "You win") else (if twoPlayers then "Right wins" else "Computer wins")
		screen.rect(W / 2 - 10, 170, 20, 120, BACK) -- hides the net behind the text
		screen.text(title, W / 2, 180, PAPER, "large", "center")
		screen.text("Tap to play again", W / 2, 240, SOFT, "normal", "center")
	else
		screen.circle(ball.x, ball.y, RADIUS, BALL)
		if left.score + right.score == 0 and pause > 0 then
			screen.text("Drag here", W / 4, H - 60, SOFT, "small", "center")
			screen.text("Second player", W * 3 / 4, H - 60, SOFT, "small", "center")
		end
	end
end

return app
