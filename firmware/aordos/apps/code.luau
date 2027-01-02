--@name Code
--@color #5B4BD6
--@fullscreen
--@part Block 0,0.3,0 5.4,0.6,4 #3A4060
--@part Block 0,1,1.2 4.4,0.3,1.8 #C9CEDC 0,8,0
--@part Block 0,1.25,1.15 3.9,0.2,1.3 #5A6178 0,8,0
--@part Block 0,1.6,-0.5 1,1.6,0.6 #C9CEDC
--@part Block 0,4,-0.4 5.6,3.9,0.5 #2A2F4E
--@part Block 0,4,-0.1 5.1,3.4,0.15 #12172B
--@part Block -1.2,5.1,0.05 1.8,0.28,0.1 #FF8A6B 0,0,0 glow
--@part Block 0.5,5.1,0.05 1,0.28,0.1 #7FB6FF 0,0,0 glow
--@part Block -0.6,4.5,0.05 1.8,0.28,0.1 #8FD98B 0,0,0 glow
--@part Block 1,4.5,0.05 0.9,0.28,0.1 #E8E9F2 0,0,0 glow
--@part Block -0.3,3.9,0.05 2.4,0.28,0.1 #FFC96B 0,0,0 glow
--@part Block -1,3.3,0.05 2.2,0.28,0.1 #FF8A6B 0,0,0 glow
--@part Block -0.1,2.7,0.05 0.3,0.34,0.1 #FFC93C 0,0,0 glow
-- Write apps on Aordos itself, and run them at once.

local ui = system.library("ui")
local C = ui.colors
local app = {}
local ACCENT = Color3.fromHex("#5B4BD6")

local TEMPLATE = [==[
--@name %s
--@color #E8622C
--@part Block 0,2,0 4,4,4 #E8622C
--@part Ball 0,5,0 2,2,2 #FFD45C
local app = {}
local x, y = 400, 200

function app.input(event)
	if event.kind == "touchDown" or event.kind == "touchMove" then
		x, y = event.x, event.y
	end
end

function app.draw()
	screen.clear(Color3.fromHex("#12172B"))
	screen.circle(x, y, 40, Color3.fromHex("#FFC93C"))
	screen.text("Touch me", 400, 30, Color3.new(1, 1, 1), "large", "center")
end

return app
]==]

local mine, theirs, state = {}, {}, {}
local open = nil -- { id, path, editor, dirty, own }
local trouble = nil -- what is wrong, shown below the top row
local KEYS = { "tab", "(", ")", '"', "=", ".", ",", "[", "]", "{", "}", ":", "-", "_" }

local function nameOf(path, id)
	local text = files.load(path)
	return (text and string.match("\n" .. string.sub(text, 1, 400), "\n%-%-@name ([^\n]+)")) or id
end
local function read()
	mine, theirs = {}, {}
	local ours = {}
	for _, a in system.apps() do ours[a.id] = true end
	for _, where in { "mine", "system" } do
		local to = if where == "mine" then mine else theirs
		for _, f in files.list(where) do
			local id = string.match(f.name, "^(.+)%.luau$")
			if id and (where == "mine" or ours[id]) then table.insert(to, { id = id, name = if where == "mine" then nameOf(where .. "/" .. f.name, id) else id, size = f.size, path = where .. "/" .. f.name }) end
		end
		table.sort(to, function(a, b) return a.id < b.id end)
	end
end
local function save()
	if not open or not open.dirty or not open.own then return true end
	local ok, why = files.save(open.path, open.editor:get())
	if ok then open.dirty = false else trouble = "Not saved: " .. (why or "") end
	return ok
end
local function load(path, id, line)
	local text, why = files.load(path)
	if not text then ui.ask("This script cannot be read", why, { "OK" }) return end
	local own = string.sub(path, 1, 5) == "mine/"
	open = { id = id, path = path, own = own }
	open.editor = ui.editor({ text = text, code = true, readonly = not own, changed = function() open.dirty = true trouble = nil open.editor.mark = nil end })
	trouble = nil
	if line then open.editor:go(line) end
end
local function close()
	if not save() then return end
	ui.focus(nil)
	open, trouble = nil, nil
	read()
end
-- Only small letters, digits, - and _ are allowed, up to 15
local function askName(title, text, button, done)
	ui.prompt(title, "letters, digits and -", text, button, function(name)
		local id = string.sub((string.gsub(string.gsub(string.lower(name), "%s+", "-"), "[^%w_%-]", "")), 1, 15)
		if id == "" then return end
		for _, a in system.apps() do
			if a.id == id then ui.ask("This name is taken", "There is an app called " .. a.name .. " already.", { "OK" }) return end
		end
		if files.size("mine/" .. id .. ".luau") or files.size("system/" .. id .. ".luau") then ui.ask("This name is taken", "There is a file with this name already.", { "OK" }) return end
		done(id, name)
	end)
end
local function create()
	askName("Name of the new app", "", "Create", function(id, name)
		local ok, why = files.save("mine/" .. id .. ".luau", string.format(TEMPLATE, (string.gsub(name, "[\n%%]", ""))))
		if ok then load("mine/" .. id .. ".luau", id) else ui.ask("It could not be saved", why, { "OK" }) end
	end)
end
local function run()
	local good, problem = system.check(open.editor:get())
	if not good then
		local line, text = string.match(problem, "^(%d+): (.*)$")
		trouble = if line then "Line " .. line .. ": " .. text else problem
		if line then open.editor:go(tonumber(line)) open.editor.mark = tonumber(line) end
		return
	end
	if save() then
		local isGame = string.find("\n" .. string.sub(open.editor:get(), 1, 2000), "\n--@game") ~= nil
		if isGame then system.open("worlds", open.id) else system.open(open.id) end
	end
end
local function more()
	if not open.own then
		askName("Name of your copy", "my-" .. open.id, "Copy", function(id)
			local ok, why = files.save("mine/" .. id .. ".luau", open.editor:get())
			if ok then load("mine/" .. id .. ".luau", id) else ui.ask("It could not be saved", why, { "OK" }) end
		end)
		return
	end
	ui.ask(open.id, #open.editor.lines .. " lines in " .. open.path, { "Back", "Rename", "Delete" }, function(n)
		if n == 2 then
			askName("New name", open.id, "Rename", function(id)
				local old = open.path
				local ok, why = files.save("mine/" .. id .. ".luau", open.editor:get())
				if ok then files.remove(old) load("mine/" .. id .. ".luau", id) else ui.ask("It could not be saved", why, { "OK" }) end
			end)
		elseif n == 3 then
			ui.ask("Delete " .. open.id .. "?", "It cannot be brought back.", { "Keep it", "Delete" }, function(k)
				if k ~= 2 then return end
				files.remove(open.path)
				open.dirty = false
				close()
			end, true)
		end
	end, true)
end

local function drawList()
	local w = screen.width
	local all = #mine * 74 + 60 + 50 + math.ceil(#theirs / 3) * 62 + (if #mine == 0 then 40 else 0)
	local y, s = ui.scroll(state, 0, 92, w, screen.height - 92, all)
	local dark = { card = C.panel, ink = C.paper, soft = C.dim, glyph = "play", color = C.green }
	for _, a in mine do
		if y > 10 and y < screen.height then
			dark.right = string.format("%.1f KB", a.size / 1024)
			if ui.row(a.name, a.path, 24, y, w - 48, 66, dark) then load(a.path, a.id) break end
		end
		y += 74
	end
	if #mine == 0 then screen.text("You have no apps of your own yet. New app begins one.", 28, y + 6, C.dim, "small") y += 40 end
	screen.text("Look inside Aordos", 28, y + 14, C.dim, "small")
	y += 50
	for i, a in theirs do
		local x = 24 + (i - 1) % 3 * 254
		local ry = y + (i - 1) // 3 * 62
		if ry > 30 and ry < screen.height and ui.button(a.id, x, ry, 244, 54, { color = C.panel, text = C.paper }) then load(a.path, a.id) break end
	end
	ui.endScroll(s, C.dim)
	screen.rect(0, 0, w, 92, C.night)
	screen.homeButton(select(2, ui.touch(0, 0, 92, 92)))
	screen.text("Code", 96, 26, C.paper, "large")
	if ui.button("New app", w - 194, 20, 170, 56, { color = ACCENT, glyph = "plus", glyphSize = 16 }) then create() end
end

local function drawCode()
	local w = screen.width
	local keyboard = system.keyboardHeight()
	local bottom = screen.height - keyboard
	local e, top = open.editor, 50
	if trouble then top += 32 end
	if keyboard > 0 and open.own then bottom -= 46 end
	e:draw(0, top, w, bottom - top)
	screen.rect(0, 0, w, 50, C.panel)
	local flat = { flat = true, text = C.paper, glyph = "back" }
	if ui.button("", 6, 1, 64, 48, flat) then close() return end
	screen.text(ui.cut(open.id, 15) .. (if open.dirty then " •" else ""), 76, 9, C.paper, "normal")
	if open.own then
		flat.glyph, flat.off = "undo", #e.undos == 0
		if ui.button("", w - 292, 1, 64, 48, flat) then e:undo() end
		flat.glyph, flat.off = "more", false
		if ui.button("", w - 218, 1, 64, 48, flat) then more() return end
		if ui.button("Run", w - 140, 3, 132, 46, { color = C.green, glyph = "play", glyphSize = 14 }) then run() end
	elseif ui.button("Make a copy", w - 200, 3, 192, 46, { color = ACCENT }) then more() end
	if trouble then
		screen.rect(0, 50, w, 32, C.red)
		screen.text(ui.cut(trouble, 64), 14, 53, C.paper, "small")
	end
	if keyboard > 0 and open.own then
		screen.rect(0, bottom, w, 46, C.panel)
		for i, k in KEYS do
			local x = (i - 1) * 57 + 1
			local tapped, pressed = ui.touch(x, bottom, 57, 46)
			screen.rect(x + 2, bottom + 3, 53, 40, if pressed then C.blue else Color3.fromHex("#3A4262"), 8)
			screen.text(k, x + 28, bottom + 10, C.paper, "small", "center")
			if tapped and ui.focused() then ui.focused():type(if k == "tab" then "\t" else k) end
		end
	end
end

function app.start(argument)
	read()
	local id, line = string.match(argument or "", "^([%w_%-]+):?(%d*)$")
	if id then
		local path = "mine/" .. id .. ".luau"
		if files.size(path) then
			load(path, id, tonumber(line))
			if open and line ~= "" then
				open.editor.mark = tonumber(line)
				local failed, text = system.lastError()
				if failed == id then trouble = string.match(string.gsub(text, "^.-:(%d+): ", "Line %1: "), "^[^\n]*") end
			end
		end
	end
end
local onHome = false
function app.input(e)
	if not open and e.kind == "touchDown" then onHome = screen.onHomeButton(e.x, e.y) end
	if not open and not ui.asking() and e.kind == "touchUp" and onHome and screen.onHomeButton(e.x, e.y) then system.home() return end
	ui.input(e)
end
function app.draw()
	ui.begin()
	screen.clear(C.night)
	if open then drawCode() else drawList() end
	ui.finish()
end
function app.stop() save() end

return app
