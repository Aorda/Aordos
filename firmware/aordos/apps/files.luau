--@name Files
--@color #4A7C8C
--@part Block 0,0.3,0 5.2,0.6,4 #3A4060
--@part Block 0,3,-0.2 4.6,5,3 #7FA8B8
--@part Block 0,5.65,-0.2 5,0.4,3.4 #F5EFE1
--@part Block 0,4.5,1.35 3.9,1.3,0.25 #F5EFE1
--@part Block 0,3,1.35 3.9,1.3,0.25 #F5EFE1
--@part Block 0,1.5,1.75 3.9,1.3,1.1 #FFD45C
--@part Block 0,4.6,1.55 1.2,0.25,0.25 #3A4060
--@part Block 0,3.1,1.55 1.2,0.25,0.25 #3A4060
--@part Block 0,1.6,2.4 1.2,0.25,0.25 #3A4060
--@part Block -0.8,2.5,1.75 0.9,1.1,0.15 #FFFCF5 0,0,6
--@part Block 0.5,2.5,1.6 1.2,1,0.15 #E8622C 0,0,-5
--@part Block 0.2,6.4,-0.2 1.5,1.2,1.5 #E8622C 20,0,0
--@part Block 0.2,7.05,-0.2 1.6,0.2,0.5 #FFC93C 20,0,0
-- What is on the built-in chip. Your own files can be opened, run and deleted; those of Aordos are only to look at.

local ui = system.library("ui")
local C = ui.colors
local app = {}
local ACCENT = Color3.fromHex("#3F7686")

local folder, items, state = nil, {}, {}
local info = system.info()
local reading = nil -- a text that is shown: { name, editor }

local function size(n)
	if n < 1000 then return n .. " B" elseif n < 1024 * 1000 then return string.format("%.0f KB", n / 1024) end
	return string.format("%.1f MB", n / 1048576)
end
local function go(to)
	folder, state = to, {}
	info = system.info()
	items = if to then files.list(to) else {}
	table.sort(items, function(a, b)
		if a.folder ~= b.folder then return a.folder end
		return a.name < b.name
	end)
end
local KINDS = { luau = "a script", rbxl = "a Roblox level", jpg = "a picture", txt = "a text", md = "a text", pem = "certificates", json = "data" }
local function kindOf(name) return string.match(name, "%.(%w+)$") or "" end

local function read(path, name)
	local text, why = files.load(path)
	if not text then ui.ask("This file cannot be read", why, { "OK" }) return end
	reading = { name = name, editor = ui.editor({ text = text, size = "small", code = kindOf(name) == "luau", readonly = true }) }
end
local function remove(path, name)
	ui.ask("Delete " .. name .. "?", "It cannot be brought back.", { "Keep it", "Delete" }, function(n)
		if n ~= 2 then return end
		local ok, why = files.remove(path)
		if not ok then ui.ask("It could not be deleted", why, { "OK" }) end
		go(folder)
	end, true)
end
local function tap(f)
	local path, kind = folder .. "/" .. f.name, kindOf(f.name)
	if f.folder then go(path) return end
	local id = string.gsub(f.name, "%.%w+$", "")
	local own = string.sub(folder, 1, 4) == "mine"
	local buttons, does = {}, {}
	local function add(text, what) table.insert(buttons, text) table.insert(does, what) end
	if kind == "luau" and (folder == "mine" or folder == "system") then
		local text = files.load(path)
		local isGame = text and string.find("\n" .. string.sub(text, 1, 2000), "\n--@game") ~= nil
		add(if isGame then "Play" else "Run", function() if isGame then system.open("worlds", id) else system.open(id) end end)
		if own then add("Edit", function() system.open("code", id) end) else add("Read", function() read(path, f.name) end) end
	elseif kind == "rbxl" and (folder == "mine" or folder == "system") then add("Play", function() system.open("worlds", id) end)
	elseif kind == "txt" and folder == "mine/notes" then add("Open", function() system.open("notes", string.match(f.name, "%d+") or "") end)
	elseif kind ~= "jpg" and kind ~= "rbxl" and f.size < 200000 then add("Read", function() read(path, f.name) end) end
	if own then add("Delete", function() remove(path, f.name) end) end
	table.insert(buttons, 1, "Back")
	table.insert(does, 1, function() end)
	ui.ask(f.name, string.format("%s, %s.%s", KINDS[kind] or "a file", size(f.size), if own then "" else " It belongs to Aordos."), buttons, function(n) does[n]() end, own)
end

local function drawStart()
	local w = screen.width
	screen.text("Files", 26, 16, C.ink, "large")
	local function shelf(x, name, below, glyph, color, to)
		local tapped, pressed = ui.touch(x, 92, 364, 170)
		screen.rect(x, 96, 364, 170, color:Lerp(C.ink, 0.45), 20)
		screen.rect(x, if pressed then 95 else 92, 364, 170, color, 20)
		ui.glyph(glyph, x + 52, 142, C.paper, 40, 4)
		screen.text(name, x + 26, 184, C.paper, "normal")
		screen.text(below, x + 26, 218, C.paper, "small")
		if tapped then go(to) end
	end
	shelf(26, "My files", "apps, levels and notes", "folder", ACCENT, "mine")
	shelf(410, "Aordos", "what came with it", "lock", C.panel, "system")
	screen.text("Built-in chip", 26, 296, C.soft, "small")
	screen.text(string.format("%s of %s used", size(info.chipUsed), size(info.chipSpace)), w - 26, 296, C.soft, "small", "right")
	screen.rect(26, 328, w - 52, 22, C.line, 11)
	screen.rect(26, 328, math.max(22, (w - 52) * info.chipUsed / info.chipSpace), 22, ACCENT, 11)
	if info.chipProblem then screen.text(ui.cut(info.chipProblem, 62), 26, 366, C.red, "small") end
end
local function header(title)
	screen.rect(0, 0, screen.width, 62, C.card)
	screen.rect(0, 61, screen.width, 2, C.line)
	screen.text(ui.cut(title, 44), 84, 15, C.ink, "normal")
	return ui.button("", 10, 5, 64, 52, { flat = true, glyph = "back" })
end

function app.start() go(nil) end
function app.input(e) ui.input(e) end
function app.draw()
	ui.begin()
	screen.clear(C.paper)
	if reading then
		if reading.editor.code then screen.clear(C.night) end
		reading.editor:draw(0, 63, screen.width, screen.height - 63)
		if header(reading.name) then reading = nil end
	elseif not folder then drawStart() else
		local y0, s = ui.scroll(state, 0, 63, screen.width, screen.height - 63, #items * 70 + 24)
		for i, f in items do
			local y = y0 + 12 + (i - 1) * 70
			if y > -10 and y < screen.height then
				local kind = kindOf(f.name)
				if ui.row(f.name, nil, 24, y, screen.width - 48, 62, { glyph = if f.folder then "folder" elseif kind == "luau" then "play" else "file", color = if f.folder then C.yellow elseif kind == "luau" then C.green else ACCENT, right = if f.folder then "" else size(f.size) }) then tap(f) end
			end
		end
		if #items == 0 then screen.text("Nothing here yet.", screen.width / 2, 200, C.soft, "normal", "center") end
		ui.endScroll(s)
		local names = { mine = "My files", system = "Aordos" }
		if header(names[folder] or folder) then go(string.match(folder, "^(.*)/[^/]+$")) end
	end
	ui.finish()
end

return app
