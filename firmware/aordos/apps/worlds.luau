--@name Worlds
--@color #7A3FB5
--@fullscreen
--@part Block 0,0.25,0.4 7.4,0.5,3.6 #5B4A8A
--@part Block 0,0.7,0.2 6.4,0.5,2.6 #6C59A3
--@part Block -2.4,3.3,0 1.3,5,1.5 #8672C4
--@part Block 2.4,3.3,0 1.3,5,1.5 #8672C4
--@part Block 0,6.2,0 6.8,1.2,1.7 #9A86D8
--@part Wedge -2.2,7.1,0 1.7,0.9,2.4 #8672C4 0,90,0
--@part Wedge 2.2,7.1,0 1.7,0.9,2.4 #8672C4 0,-90,0
--@part Block 0,7.1,0 2,1.1,1.9 #B8A6F0
--@part Block 0,3.3,0 3.7,4.8,0.3 #5B2FB8 0,0,0 glow
--@part Block 0,3.3,0.12 2.9,3.9,0.3 #8B4DF0 0,0,0 glow
--@part Block 0,3.3,0.24 2,2.9,0.3 #C08BFF 0,0,0 glow
--@part Block 0,3.3,0.36 1.1,1.8,0.3 #F3E2FF 0,0,0 glow
--@part Block -2.4,4.4,0.8 0.5,0.5,0.2 #5CE0E6 0,0,45 glow
--@part Block 2.4,4.4,0.8 0.5,0.5,0.2 #5CE0E6 0,0,45 glow
--@part Block 0,7.15,1 0.6,0.6,0.2 #5CE0E6 0,0,45 glow
-- Runs 3D games. The engine draws the world; this app draws the menus and controls around it.

local app = {}

local BACK = Color3.fromHex("#181230")
local CARD = Color3.fromHex("#7A3FB5")
local PAPER = Color3.fromHex("#F5EFE1")
local SOFT = Color3.fromHex("#A99BD0")
local INK = Color3.fromHex("#141828")
local RED = Color3.fromHex("#D8423A")
local GREEN = Color3.fromHex("#4CB86A")
local BLUE = Color3.fromHex("#2448D8")

local games = system.games()
local mode = "menu" -- "menu", "play", "pause" or "problem"
local current = nil
local problem = nil
local showNumbers = false
local buttons = {} -- for the screen that is showing: { x, y, w, h, action }
local pressed, pressedFinger = nil, nil
local lastMessages, messageTime = 0, 0

local function button(x, y, w, h, action)
	table.insert(buttons, { x = x, y = y, w = w, h = h, action = action })
end

local setMode

local function play(game)
	current = game
	lastMessages = 0
	local ok, reason = engine.open(game.id)
	if ok then setMode("play") else
		problem = reason
		setMode("problem")
	end
end

local function leave()
	engine.close()
	setMode("menu")
end

function setMode(new)
	mode, buttons, pressed = new, {}, nil
	if mode == "menu" then
		button(0, 0, 200, 64, system.home)
		for i, game in games do
			button(40 + (i - 1) % 4 * 186, 104 + (i - 1) // 4 * 206, 162, 200, function() play(game) end)
		end
	elseif mode == "play" then
		button(12, 12, 64, 64, function() setMode("pause") end)
	elseif mode == "pause" then
		button(250, 130, 300, 60, function() setMode("play") end)
		button(250, 202, 300, 60, function() play(current) end)
		button(250, 274, 300, 60, function() showNumbers = not showNumbers setMode("play") end)
		button(250, 346, 300, 60, leave)
	else
		button(250, 340, 300, 64, leave)
	end
end

function app.start(id)
	setMode("menu")
	if not id then return end
	local wanted = { id = id, name = id, color = CARD } -- hidden games are not in the list
	for _, game in games do
		if game.id == id then wanted = game end
	end
	play(wanted)
end

function app.stop()
	engine.close()
end

local function buttonAt(x, y)
	for _, b in buttons do
		if x >= b.x and x < b.x + b.w and y >= b.y and y < b.y + b.h then return b end
	end
	return nil
end

function app.input(event)
	if event.kind == "touchDown" and not pressed then
		pressed = buttonAt(event.x, event.y)
		pressedFinger = event.finger
		if pressed then return end
	elseif pressed and event.finger == pressedFinger and (event.kind == "touchMove" or event.kind == "touchUp") then
		if event.kind == "touchUp" then
			local b = pressed
			pressed = nil
			if buttonAt(event.x, event.y) == b then b.action() end
		end
		return
	end
	if mode == "play" then engine.input(event) end
end

function app.update(dt)
	if mode ~= "play" then return end
	engine.update(dt)
	messageTime -= dt
	local state = engine.state()
	if state.messages > lastMessages then
		lastMessages = state.messages
		messageTime = 5
	end
	if state.failure then
		problem = state.failure
		setMode("problem")
	end
end

local function label(b, text, color)
	local inset = if b == pressed then 4 else 0
	screen.rect(b.x + inset, b.y + inset, b.w - 2 * inset, b.h - 2 * inset, color, 14)
	screen.text(text, b.x + b.w / 2, b.y + b.h / 2 - 16, PAPER, "normal", "center")
end

local function drawMenu()
	screen.clear(BACK)
	screen.text("← Home", 20, 14, if pressed == buttons[1] then SOFT else PAPER)
	screen.text("Worlds", 400, 34, PAPER, "large", "center")
	for i, game in games do
		local b = buttons[i + 1]
		if not b then break end
		screen.alpha(if b == pressed then 0.7 else 1)
		screen.icon(game.id, b.x, b.y, b.w)
		screen.alpha(1)
		screen.text(game.name, b.x + b.w / 2, b.y + b.w + 6, PAPER, "small", "center")
	end
	if #games == 0 then screen.text("No games installed", 400, 220, SOFT, "normal", "center") end
end

-- See-through shapes go into the small 3D picture, before it is enlarged: a quarter of the work
local function drawControls(state)
	screen.alpha(0.35)
	screen.circle(state.jumpX, state.jumpY, if state.jumping then state.jumpSize - 5 else state.jumpSize, PAPER)
	if state.stickX then
		screen.circle(state.stickX, state.stickY, state.stickSize, PAPER)
		screen.alpha(0.8)
		local dx, dy = state.knobX - state.stickX, state.knobY - state.stickY
		local far = math.max(1, math.sqrt(dx * dx + dy * dy) / state.stickSize)
		screen.circle(state.stickX + dx / far, state.stickY + dy / far, 34, PAPER)
	else
		screen.circle(130, 360, state.stickSize, PAPER)
	end
end

-- The last lines that the game printed, while they are new
local function eachMessage(f)
	if messageTime <= 0 or mode ~= "play" then return end
	for i = math.max(1, lastMessages - 2), lastMessages do
		local text, isError = engine.message(i)
		if text then
			text = string.split(text, "\n")[1]
			if #text > 46 then text = string.sub(text, 1, 45) .. "…" end
			f(text, isError, 44 + (i - lastMessages + 2) * 30)
		end
	end
end

local function drawBehind(state)
	if mode == "play" then drawControls(state) end
	screen.alpha(0.5)
	screen.rect(12, 12, 56, 56, INK, 14) -- pause button
	for i in state.stats do screen.rect(600, 12 + (i - 1) * 36, 188, 32, INK, 8) end
	eachMessage(function(text, isError, y) screen.rect(400 - #text * 6 - 10, y, #text * 12 + 20, 28, if isError then RED else INK, 8) end)
	if showNumbers then screen.rect(0, 452, 800, 28, INK) end
	if mode == "pause" then screen.rect(0, 0, 800, 480, INK) end
end

local function drawAround(state)
	if mode == "play" then
		screen.text("Jump", state.jumpX, state.jumpY - 14, INK, "small", "center")
		if not state.stickX then screen.text("Move", 130, 346, INK, "small", "center") end
	end
	screen.rect(29, 28, 7, 24, PAPER, 2)
	screen.rect(44, 28, 7, 24, PAPER, 2)
	-- the player's numbers, top right
	for i, stat in state.stats do
		local y = 12 + (i - 1) * 36
		screen.text(stat.name, 612, y + 3, SOFT, "small")
		screen.text(stat.value, 778, y + 3, PAPER, "small", "right")
	end
	if state.health and state.health < state.maxHealth then
		screen.rect(300, 20, 200, 14, INK, 7)
		if state.health > 0 then screen.rect(300, 20, math.max(14, 200 * state.health / state.maxHealth), 14, if state.health > state.maxHealth * 0.3 then GREEN else RED, 7) end
	end
	eachMessage(function(text, _, y) screen.text(text, 400, y + 1, PAPER, "small", "center") end)
	if showNumbers then
		local n, i = engine.numbers(), system.info()
		screen.text(string.format("%.0f fps  %d of %d parts  script %.1f  physics %.1f  3D %.1f  copy %.1f ms", i.fps, n.drawn, n.parts, n.scriptMs, n.physicsMs, n.renderMs, n.copyMs), 10, 453, PAPER, "small")
	end
end

function app.draw()
	if mode == "menu" then
		drawMenu()
	elseif mode == "problem" then
		screen.clear(BACK)
		screen.text(current.name .. " stopped", 400, 90, PAPER, "large", "center")
		local line, y = "", 170
		for word in string.gmatch(problem, "%S+") do
			if #line + #word > 54 then
				screen.text(line, 400, y, SOFT, "small", "center")
				line, y = "", y + 28
			end
			line ..= word .. " "
		end
		screen.text(line, 400, y, SOFT, "small", "center")
		label(buttons[1], "Back", BLUE)
	else
		local state = engine.state()
		engine.draw(function() drawBehind(state) end)
		drawAround(state)
		if mode == "pause" then
			screen.text(current.name, 400, 62, PAPER, "large", "center")
			label(buttons[1], "Continue", GREEN)
			label(buttons[2], "Start again", BLUE)
			label(buttons[3], if showNumbers then "Hide numbers" else "Show numbers", BLUE)
			label(buttons[4], "Leave", RED)
		end
	end
end

return app
