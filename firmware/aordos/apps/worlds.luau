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
-- Runs 3D games. Behind the portal every game is an island in space. The engine draws the game itself; this app draws
-- the islands, and the menus and controls around a game.

local app = {}

local PAPER, INK, SOFT = Color3.fromHex("#F5EFE1"), Color3.fromHex("#141828"), Color3.fromHex("#BFAEEA")
local RED, GREEN, BLUE = Color3.fromHex("#D8423A"), Color3.fromHex("#3FA862"), Color3.fromHex("#2A55E0")
local BACK, CARD = Color3.fromHex("#1A0F3C"), Color3.fromHex("#7A3FB5")
local vec = vector.create
local function rgb(hex) return Color3.fromHex(hex) end
local function mix(a, b, t) return a + (b - a) * t end

local games = system.games()
table.sort(games, function(a, b) return a.name < b.name end)
local mode = "menu" -- "menu", "play", "pause" or "problem"
local current = nil
local problem = nil
local showNumbers = false
local buttons = {} -- for the screen that is showing: { x, y, w, h, action, text, color }
local pressed, pressedFinger = nil, nil
local lastMessages, messageTime = 0, 0
local time = 0
local curtain = nil -- the circle between the islands and a game: { from, to, at, seconds, color, info, done }

local function button(x, y, w, h, action, text, color)
	table.insert(buttons, { x = x, y = y, w = w, h = h, action = action, text = text, color = color })
end

---------------------------------------------------------------- The islands

local STEP, SWIPE = 13.5, 420 -- studs from one island to the next, and pixels to swipe
local DOTS = math.min(20, 420 / math.max(1, #games)) -- pixels from one of the dots at the top to the next
local function dotX(i) return 450 + (i - (#games + 1) / 2) * DOTS end
local islands, rocks, arm = {}, {}, nil
local place, speed, target = 0, 0, 0
local built = false
local random = 5
local function dice(from, to)
	random = (random * 1103515245 + 12345) % 2147483648
	return from + (to - from) * (random / 2147483648)
end
local UPRIGHT, FACING = vec(0, 0, 90), vec(0, 90, 0)
local function part(group, shape, x, y, z, sx, sy, sz, color, turn, solid, glows)
	return stage.part(group, shape, vec(x, y, z), vec(sx, sy, sz), if type(color) == "string" then rgb(color) else color, turn, solid, glows)
end

local function build()
	random, islands, rocks = 5, {}, {}
	local space = stage.group() -- drawn once
	for _ = 1, 90 do
		local s = dice(0.12, 0.4)
		part(space, "Block", dice(-42, 42), dice(-24, 30), -48, s, s, 0.1, Color3.new(1, dice(0.8, 1), 1), vec(0, 0, 45), dice(0.35, 1), true)
	end
	for i, at in { { -24, 12, 17, "#7A3FD8" }, { -16, 6, 13, "#A64BE0" }, { 22, -5, 19, "#4B3FD8" }, { 28, 4, 12, "#3F7AE0" }, { 4, 20, 15, "#C24BC8" } } do -- coloured clouds
		for k = 1, 3 do part(space, "Ball", at[1] + k, at[2] + k * 0.6, -46 + i * 0.1 + k * 0.02, at[3] * (1.35 - k * 0.25), at[3] * (0.95 - k * 0.2), 0.05, at[4], vec(0, 0, 20 * k), 0.09, true) end
	end
	-- a planet with a ring
	part(space, "Ball", 19, 13, -40, 8, 8, 8, "#E8935C")
	part(space, "Ball", 19, 13.6, -39.6, 8.06, 1.5, 7.9, "#F2B37E")
	part(space, "Cylinder", 19, 13, -40, 0.06, 17, 17, "#FFDDB0", vec(0, 16, 108), 0.45, true)
	part(space, "Cylinder", 19, 13, -39.95, 0.07, 13.4, 13.4, "#C98A5C", vec(0, 16, 108), 0.5, true)
	part(space, "Ball", -21, -9, -38, 3.4, 3.4, 3.4, "#5AB4FF")
	-- the portal you came through, far behind
	for ring = 1, 3 do
		local r = 9.6 - ring * 0.9
		for i = 0, 31 do
			local a = i / 32 * 2 * math.pi
			part(space, "Block", math.sin(a) * r, 5 + math.cos(a) * r, -24 + ring * 0.1, r * 0.2, if ring == 1 then 0.9 else 0.3, 0.3, ({ "#5B3FC0", "#A05CFF", "#E3C8FF" })[ring], vec(0, 0, -i * 11.25), if ring == 1 then 1 else 0.8, true)
		end
	end
	part(space, "Cylinder", 0, 5, -24.4, 0.1, 15.6, 15.6, "#8B4DF0", FACING, 0.22, true)
	part(space, "Cylinder", 0, 5, -24.3, 0.1, 9.6, 9.6, "#C08BFF", FACING, 0.2, true)

	for i, game in games do
		local whole = stage.group()
		part(whole, "Cylinder", 0, -0.3, 0, 0.6, 9.6, 8.6, "#63C46B", UPRIGHT)
		part(whole, "Cylinder", 0, -1, 0, 0.9, 8.8, 7.8, "#A8744A", UPRIGHT)
		part(whole, "Cylinder", 0.2, -1.9, 0, 1.1, 6.6, 5.8, "#8F5F3B", UPRIGHT)
		part(whole, "Ball", 0.1, -2.6, 0, 4.6, 3.4, 4, "#77492D")
		part(whole, "Ball", -2, -2, 0.8, 2.4, 2.2, 2.2, "#86553A")
		stage.move(stage.model(game.id, whole), vec(0.3, 0.1, -0.4), nil, 0.84)
		for _, at in { { -3.9, 1.2 }, { 3.7, 1.7 }, { -2.2, 3.1 }, { 2.3, 3 } } do part(whole, "Ball", at[1], 0.15, at[2], 0.7, 0.6, 0.7, "#3FA558") end
		islands[i] = { game = game, group = whole, away = 0 }
	end
	for i = 1, 6 do -- loose rocks that drift
		local group = stage.group()
		part(group, "Ball", 0, 0, 0, dice(0.6, 1.3), dice(0.5, 0.9), dice(0.6, 1), if i % 2 == 0 then "#8672C4" else "#6C59A3")
		rocks[i] = { group = group, x = (if i % 2 == 0 then 1 else -1) * dice(5.6, 11), y = dice(-3, 8), z = dice(-8, 1), spin = dice(-40, 40) }
	end
	local you = stage.group(islands[1] and islands[1].group) -- you came along
	stage.move(you, vec(-3.1, 0, 2.2), vec(0, 22, 0), 0.95)
	part(you, "Block", -0.25, 0.5, 0, 0.46, 1, 0.46, "#2E8B57")
	part(you, "Block", 0.25, 0.5, 0, 0.46, 1, 0.46, "#2E8B57")
	part(you, "Block", 0, 1.52, 0, 1, 1.05, 0.5, "#2448D8")
	part(you, "Block", 0, 2.36, 0, 0.66, 0.62, 0.62, "#FFCF4A")
	for side = -1, 1, 2 do part(you, "Block", side * 0.15, 2.44, 0.31, 0.09, 0.17, 0.04, INK, nil, 1, true) end
	part(you, "Block", 0, 2.21, 0.31, 0.26, 0.05, 0.04, INK, nil, 1, true) -- a smile
	for side = -1, 1, 2 do part(you, "Block", side * 0.15, 2.24, 0.31, 0.06, 0.06, 0.04, INK, nil, 1, true) end
	part(you, "Block", -0.72, 1.55, 0, 0.42, 1, 0.45, "#FFCF4A")
	arm = stage.group(you)
	part(arm, "Block", 0, -0.48, 0, 0.42, 1, 0.45, "#FFCF4A")

	stage.sky(rgb("#120A2E"), rgb("#4A2A8C"))
	stage.light(vec(0.4, 0.8, 0.55), Color3.new(0.58, 0.55, 0.72), Color3.new(0.5, 0.46, 0.42))
	stage.camera(vec(0, 5.6, 23), vec(0, 2.1, 0), 36)
	stage.backdrop(space)
	built = true
end

local function drawIslands()
	if not built then build() end
	for i, island in islands do
		local away = i - 1 - place
		island.away = away
		stage.show(island.group, math.abs(away) < 1.6)
		stage.move(island.group, vec(away * STEP, 0.6 + math.sin(time * 1.1 + i) * 0.22 - math.abs(away) * 1.2, -math.abs(away) * 7), vec(0, math.sin(time * 0.35 + i) * 9 - away * 30, 0), 1)
	end
	for i, r in rocks do stage.move(r.group, vec(r.x - place * 3, r.y + math.sin(time * 0.6 + i * 2) * 0.4, r.z), vec(time * r.spin, time * r.spin * 0.7, 0)) end
	if arm then stage.move(arm, vec(0.72, 2.02, 0), if time < 3 then vec(0, 0, 152 + math.sin(time * 14) * 22) else vec(0, 0, 0)) end
	stage.draw(app.dragging or math.abs(speed) > 0.03 or curtain ~= nil)
end

---------------------------------------------------------------- Starting and leaving a game

local setMode

local function start(game)
	current = game
	lastMessages = 0
	stage.close() -- the engine needs the memory
	built = false
	local ok, reason = engine.open(game.id)
	if ok then
		if system.load("last") ~= game.id then system.save("last", game.id) end
		setMode("play")
	else
		problem = reason
		setMode("problem")
	end
end
local function play(game)
	if curtain then return end
	curtain = { from = 0, to = 480, at = 0, seconds = 0.3, color = game.color, info = game, done = function()
		start(game)
		curtain = { from = 480, to = 0, at = 0, seconds = 0.28, color = game.color }
	end }
end

local function leave()
	engine.close()
	setMode("menu")
	curtain = { from = 480, to = 0, at = 0, seconds = 0.28, color = if current then current.color else CARD }
end

function setMode(new)
	mode, buttons, pressed = new, {}, nil
	if mode == "play" then
		button(12, 12, 64, 64, function() setMode("pause") end)
	elseif mode == "pause" then
		button(148, 246, 244, 70, function() setMode("play") end, "Continue", GREEN)
		button(408, 246, 244, 70, function() start(current) end, "Start again", BLUE)
		button(148, 332, 244, 70, function() showNumbers = not showNumbers setMode("play") end, if showNumbers then "Hide numbers" else "Show numbers", CARD)
		button(408, 332, 244, 70, leave, "Leave", RED)
	elseif mode == "problem" then
		button(270, 372, 260, 70, leave, "Back", BLUE)
	end
end

function app.start(id)
	setMode("menu")
	if not id then -- begins at the island where you were last
		local last = system.load("last")
		for i, game in games do
			if game.id == last then place, target = i - 1, i - 1 end
		end
		return
	end
	local wanted = { id = id, name = id, color = CARD } -- hidden games are not in the list
	for i, game in games do
		if game.id == id then wanted, place, target = game, i - 1, i - 1 end
	end
	start(wanted)
end

function app.stop()
	engine.close()
end

---------------------------------------------------------------- Touch and keys

-- The tools the player carries, in one or two rows along the bottom. Names of two words get two lines: "RocketLauncher"
local toolKey, toolPlaces = "", {}
local function placeTools(tools)
	local key = ""
	for _, t in tools do key ..= t.name .. "|" end
	if key == toolKey then return toolPlaces end
	local places, rows, width = {}, { {} }, 0
	for i = 1, math.min(9, #tools) do
		local name = string.gsub(tools[i].name, "^Linked", "")
		if name == "" then name = "Tool" end
		local first, second = string.match(name, "^(%u%l+)[ _]?(%u.*)$")
		if not first or #name < 8 then first, second = string.sub(name, 1, 10), nil elseif second then second = string.sub(second, 1, 9) end
		local w = math.max(#first, if second then #second else 0) * 12 + 18
		if width + w > 424 then
			table.insert(rows, {})
			width = 0
		end
		width += w + 6
		places[i] = { w = w, h = 46, first = first, second = second }
		table.insert(rows[#rows], places[i])
	end
	for r, row in rows do
		local all = -6
		for _, b in row do all += b.w + 6 end
		local x = 422 - all / 2
		for _, b in row do
			b.x, b.y = x, 428 - (#rows - r) * 51
			x += b.w + 6
		end
	end
	toolKey, toolPlaces = key, places
	return places
end

local function buttonAt(x, y)
	for _, b in buttons do
		if x >= b.x and x < b.x + b.w and y >= b.y and y < b.y + b.h then return b end
	end
	return nil
end

local function dotAt(x) return math.clamp(math.floor((x - dotX(1)) / DOTS + 0.5), 0, #games - 1) end
local function menuInput(event)
	if event.kind == "keyDown" then
		if event.key == "left" then target = math.max(0, target - 1)
		elseif event.key == "right" then target = math.min(math.max(0, #games - 1), target + 1)
		elseif (event.key == "enter" or event.key == "space") and games[target + 1] then play(games[target + 1])
		elseif #event.key == 1 then -- a letter: the next game that begins with it
			for i = 1, #games do
				local k = (target + i) % #games
				if string.lower(string.sub(games[k + 1].name, 1, 1)) == string.lower(event.key) then
					target = k
					break
				end
			end
		end
	elseif event.kind == "touchDown" and not app.finger then
		app.finger, app.downX, app.x, app.from, app.dragging = event.finger, event.x, event.x, place, false
		app.onHome = screen.onHomeButton(event.x, event.y)
		app.onDots = #games > 1 and event.y < 78 and event.x > dotX(1) - 30 and event.x < dotX(#games) + 30
		if app.onDots then target = dotAt(event.x) end
	elseif event.finger == app.finger and event.kind ~= "keyUp" then
		app.x = event.x
		if app.onDots then -- along the dots a finger passes many islands at once
			target = dotAt(event.x)
			if event.kind == "touchUp" then app.finger, app.onDots = nil, false end
			return
		end
		if math.abs(event.x - app.downX) > 14 and not app.onHome then app.dragging = true end
		if event.kind == "touchUp" then
			app.finger = nil
			if app.dragging then
				app.dragging = false
				target = math.clamp(math.floor(place + math.clamp(speed * (if math.abs(speed) > 5 then 0.4 else 0.2), -5, 5) + 0.5), 0, math.max(0, #games - 1))
			elseif app.onHome then
				if screen.onHomeButton(event.x, event.y) then system.home() end
			else
				local k = math.floor(place + (event.x - 400) / SWIPE + 0.5) -- the island under the finger
				if games[k + 1] and event.y > 80 then
					target = k
					play(games[k + 1])
				end
			end
			app.onHome = false
		end
	end
end

local function toolAt(x, y)
	for i, b in placeTools(engine.state().tools) do
		if x >= b.x - 3 and x < b.x + b.w + 3 and y >= b.y - 3 and y < b.y + b.h + 3 then return i end
	end
	return nil
end
local toolFinger = nil

function app.input(event)
	if curtain then return end
	if mode == "menu" then menuInput(event) return end
	if mode == "play" then
		if event.kind == "touchDown" then
			local i = toolAt(event.x, event.y)
			if i then
				toolFinger = event.finger
				engine.equip(i)
				return
			end
		elseif toolFinger and event.finger == toolFinger and event.kind ~= "keyDown" and event.kind ~= "keyUp" then
			if event.kind == "touchUp" then toolFinger = nil end
			return
		end
	end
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
	time += dt
	if curtain then
		local c = curtain
		c.at += dt / c.seconds
		if c.at >= 1.05 then
			curtain = nil
			if c.done then c.done() end
		end
	end
	if mode == "menu" then
		local before = place
		if app.dragging then
			place = math.clamp(app.from - (app.x - app.downX) / SWIPE, -0.35, math.max(0, #games - 1) + 0.35)
			speed = speed * 0.7 + (place - before) / math.max(dt, 0.005) * 0.3
		else
			for _ = 1, 4 do
				speed += (70 * (target - place) - 16.7 * speed) * dt / 4
				place += speed * dt / 4
			end
			if math.abs(target - place) < 0.002 and math.abs(speed) < 0.02 then place, speed = target, 0 end
		end
		return
	end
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

---------------------------------------------------------------- Drawing around a game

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

-- The last lines that the game printed, while they are new. They are for whoever makes games, so they belong to the numbers
local function eachMessage(state, f)
	if messageTime <= 0 or mode ~= "play" or not showNumbers then return end
	for i = math.max(1, lastMessages - 2), lastMessages do
		local text, isError = engine.message(i)
		if text then
			text = string.split(text, "\n")[1]
			if #text > 46 then text = string.sub(text, 1, 45) .. "…" end
			f(text, isError, (if state.hint then 72 else 44) + (i - lastMessages + 2) * 30)
		end
	end
end

local function drawBehind(state)
	if mode == "play" then drawControls(state) end
	screen.alpha(0.5)
	if state.hint then screen.rect(400 - #state.hint * 6 - 14, 8, #state.hint * 12 + 28, 32, INK, 8) end
	if mode == "play" then
		for i, b in placeTools(state.tools) do
			screen.alpha(if state.tools[i].held then 0.85 else 0.5)
			screen.rect(b.x, b.y, b.w, b.h, if state.tools[i].held then BLUE else INK, 10)
		end
		screen.alpha(0.5)
	end
	screen.rect(12, 12, 56, 56, INK, 14) -- pause button
	for i in state.stats do screen.rect(600, 12 + (i - 1) * 36, 188, 32, INK, 8) end
	eachMessage(state, function(text, isError, y) screen.rect(400 - #text * 6 - 10, y, #text * 12 + 20, 28, if isError then RED else INK, 8) end)
	if showNumbers then screen.rect(0, 452, 800, 28, INK) end
	if mode == "pause" then
		screen.alpha(0.6)
		screen.rect(0, 0, 800, 480, INK)
	end
end

local function text(s, x, y, size, color)
	screen.alpha(0.5)
	screen.text(s, x, y + 3, INK, size, "center")
	screen.alpha(1)
	screen.text(s, x, y, color or PAPER, size, "center")
end

local function drawAround(state)
	if mode == "play" then
		screen.text("Jump", state.jumpX, state.jumpY - 14, INK, "small", "center")
		if not state.stickX then screen.text("Move", 130, 346, INK, "small", "center") end
	end
	screen.rect(29, 28, 7, 24, PAPER, 2)
	screen.rect(44, 28, 7, 24, PAPER, 2)
	if state.hint then screen.text(state.hint, 400, 11, PAPER, "small", "center") end
	if mode == "play" then
		for _, b in placeTools(state.tools) do
			screen.text(b.first, b.x + b.w / 2, b.y + (if b.second then 1 else 11), PAPER, "small", "center")
			if b.second then screen.text(b.second, b.x + b.w / 2, b.y + 21, PAPER, "small", "center") end
		end
		if state.text then text(state.text, 400, 150, "large") end
	end
	-- the player's numbers, top right
	for i, stat in state.stats do
		local y = 12 + (i - 1) * 36
		screen.text(stat.name, 612, y + 3, SOFT, "small")
		screen.text(stat.value, 778, y + 3, PAPER, "small", "right")
	end
	if state.health and state.health < state.maxHealth then
		local y = if state.hint then 50 else 20
		screen.rect(300, y, 200, 14, INK, 7)
		if state.health > 0 then screen.rect(300, y, math.max(14, 200 * state.health / state.maxHealth), 14, if state.health > state.maxHealth * 0.3 then GREEN else RED, 7) end
	end
	eachMessage(state, function(text, _, y) screen.text(text, 400, y + 1, PAPER, "small", "center") end)
	if showNumbers then
		local n, i = engine.numbers(), system.info()
		local x, one = 10, "%.1f"   -- names and numbers in two colours and close together, so that all of it fits
		for k, s in { "fps", string.format("%.0f", i.fps), "parts", n.drawn .. "/" .. n.parts, "script", one:format(n.scriptMs), "physics", one:format(n.physicsMs), "3D", one:format(n.renderMs), "copy", one:format(n.copyMs), "ms" } do
			screen.text(s, x, 453, if k % 2 == 1 then SOFT else PAPER, "small")
			x += screen.textSize(s, "small") + (if k % 2 == 1 then 6 else 14)
		end
	end
end

local function drawButtons()
	for _, b in buttons do
		if b.text then screen.button(b.text, b.x, b.y, b.w, b.h, b.color, b == pressed) end
	end
end

function app.draw()
	if mode == "menu" then
		drawIslands()
		screen.homeButton(app.onHome)
		screen.text("Worlds", 92, 24, PAPER, "large")
		for _, island in islands do
			local near = 1 - math.abs(island.away) * 2
			if near > 0 and not curtain then
				screen.alpha(near)
				screen.text(island.game.name, 400 + island.away * SWIPE, 392, PAPER, "large", "center")
				screen.text(if island.game.by then "by " .. island.game.by else "Tap to play", 400 + island.away * SWIPE, 444, SOFT, "small", "center")
				screen.alpha(1)
			end
		end
		if #games > 1 then
			for i = 1, #games do screen.circle(dotX(i), 40, if i - 1 == target then 6 else 4, if i - 1 == target then PAPER else SOFT) end
		end
		if #games == 0 then text("No worlds yet", 400, 220, "large") end
	elseif mode == "problem" then
		screen.clear(BACK)
		screen.icon(current.id, 352, 26, 96)
		screen.text(current.name .. " stopped", 400, 134, PAPER, "large", "center")
		local line, y = "", 204
		for word in string.gmatch(problem, "%S+") do
			if #line + #word > 54 then
				screen.text(line, 400, y, SOFT, "small", "center")
				line, y = "", y + 28
			end
			line ..= word .. " "
		end
		screen.text(line, 400, y, SOFT, "small", "center")
		drawButtons()
	else
		local state = engine.state()
		engine.draw(function() drawBehind(state) end)
		drawAround(state)
		if mode == "pause" then
			screen.icon(current.id, 346, 48, 108)
			screen.text(current.name, 400, 172, PAPER, "large", "center")
			drawButtons()
		end
	end

	if curtain then -- a circle in the colour of the game, growing until it covers all, and then opening again
		local t = math.clamp(curtain.at, 0, 1)
		if curtain.info then
			screen.circle(400, 240, 20 + t * t * 470, curtain.color)
			screen.alpha(math.min(1, t * 1.6))
			screen.icon(curtain.info.id, 340, 180, 120)
			screen.alpha(1)
		else
			screen.around(400, 240, t * t * 480, curtain.color)
		end
	end
end

return app
