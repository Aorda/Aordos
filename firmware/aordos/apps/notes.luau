--@name Notes
--@color #E0A21E
--@part Block 0,0.3,0 5,0.6,3.6 #8C5A34
--@part Block 0,3.4,-0.3 4.6,5.8,0.5 #FFC93C -8,0,0
--@part Block 0,3.4,0.05 4.1,5.2,0.3 #FFFCF5 -8,0,0
--@part Block 0,5.9,-0.25 4.7,0.9,0.6 #D8432F -8,0,0
--@part Block -0.3,4.7,0.1 2.8,0.25,0.2 #3A4060 -8,0,0
--@part Block 0,4,0.2 3.3,0.25,0.2 #9AA3C0 -8,0,0
--@part Block -0.4,3.3,0.3 2.6,0.25,0.2 #9AA3C0 -8,0,0
--@part Block 0,2.6,0.4 3.3,0.25,0.2 #9AA3C0 -8,0,0
--@part Cylinder 2.3,3.4,1.1 4.4,0.55,0.55 #2A55E0 0,0,70
--@part Cylinder 1.45,1.1,1.1 0.5,0.45,0.45 #F5D7A8 0,0,70
--@part Ball 3.1,5.6,1.1 0.6,0.6,0.6 #FF8AA0
-- Notes and to-dos. Every note is a file in mine/notes, and the first line is its title.
-- A line that begins with [ ] is something to do, and [x] means done.

local ui = system.library("ui")
local C = ui.colors
local app = {}
local ACCENT = Color3.fromHex("#C98A0C")

local notes, list = {}, {}
local open = nil -- the note that is open: { file, editor, dirty }
local saveAt, lastTick = nil, 0

local function read()
	notes = {}
	for _, f in files.list() do
		local stamp = string.match(f.name, "^note%-(%d+)%.txt$")
		if stamp then
			local text = files.load(f.name) or ""
			local title, rest = string.match(text, "^%s*([^\n]*)\n?(.*)$")
			local todo, done = 0, 0
			for mark in string.gmatch("\n" .. text, "\n%s*%[([ xX])%]") do
				todo += 1
				if mark ~= " " then done += 1 end
			end
			local preview = string.gsub(string.gsub(rest or "", "%[[ xX]%] ?", ""), "%s+", " ")
			table.insert(notes, { file = f.name, stamp = tonumber(stamp), title = if title == "" then "Empty note" else (string.gsub(title, "^%[[ xX]%] ?", "")), preview = preview, todo = todo, done = done })
		end
	end
	table.sort(notes, function(a, b) return a.stamp > b.stamp end)
end

local function save()
	if not open or not open.dirty then return end
	local text = open.editor:get()
	local ok, why
	if string.match(text, "^%s*$") then ok = files.size(open.file) == nil or files.remove(open.file) else ok, why = files.save(open.file, text) end
	if ok then open.dirty = false else ui.ask("This note could not be saved", why or "", { "OK" }) end
	saveAt = nil
end

local function edit(file, text)
	open = { file = file, dirty = false }
	open.editor = ui.editor({ text = text, todos = true, changed = function() open.dirty = true saveAt = os.clock() + 2 end })
end
local function new(text)
	local stamp = math.floor(system.clock() or 0)
	while files.size("note-" .. stamp .. ".txt") do stamp += 1 end
	edit("note-" .. stamp .. ".txt", text or "")
	ui.focus(open.editor)
end
local function close()
	save()
	ui.focus(nil)
	open = nil
	read()
end

-- Ticks the to-do in this line, or makes the line one
local function tick(editor)
	local i = editor.line
	local s = editor.lines[i]
	local a, mark, b = string.match(s, "^(%s*)%[([ xX])%](.*)$")
	if mark then
		local now = a .. "[" .. (if mark == " " then "x" else " ") .. "]" .. b
		editor:change(i, i, { now }, i, math.min(editor.at, #now + 1))
	else editor:change(i, i, { "[ ] " .. s }, i, editor.at + 4) end
end

local function drawList()
	local w = screen.width
	screen.text("Notes", 26, 16, C.ink, "large")
	if ui.button("New", w - 300, 14, 130, 56, { color = ACCENT, glyph = "plus", glyphSize = 16 }) then new() return end
	if ui.button("To-do", w - 156, 14, 132, 56, { color = C.green, glyph = "check", glyphSize = 16 }) then new("To do\n[ ] ") open.editor:go(2, 5) return end
	local y, rowH = 84, 84
	local y0, s = ui.scroll(list, 0, y, w, screen.height - y, #notes * rowH + 16)
	for i, n in notes do
		local ry = y0 + (i - 1) * rowH
		if ry > y - rowH and ry < screen.height then
			local right = if n.todo > 0 then string.format("%d of %d", n.done, n.todo) elseif n.stamp > 1e9 then os.date("!%d %b", n.stamp) else nil
			if ui.row(n.title, if n.preview ~= "" then n.preview else "no more text", 24, ry, w - 48, rowH - 10, { glyph = if n.todo > 0 then "check" else "file", color = if n.todo > 0 then C.green else ACCENT, right = right }) then
				local text, why = files.load(n.file)
				if text then edit(n.file, text) else ui.ask("This note cannot be read", why, { "OK" }) end
			end
		end
	end
	if #notes == 0 then
		screen.text("No notes yet.", w / 2, 190, C.soft, "normal", "center")
		screen.text("New begins one. Claude can write some too.", w / 2, 228, C.soft, "small", "center")
	end
	ui.endScroll(s)
end

local function drawNote()
	local w, bottom = screen.width, screen.height - system.keyboardHeight()
	local e = open.editor
	screen.rect(0, 0, w, 62, C.card)
	screen.rect(0, 61, w, 2, C.line)
	if ui.button("", 10, 5, 64, 52, { flat = true, glyph = "back" }) then close() return end
	screen.text(ui.cut(if e.lines[1] == "" then "New note" else e.lines[1], 24), 84, 15, C.ink, "normal")
	if ui.button("", w - 74, 5, 64, 52, { flat = true, glyph = "trash" }) then
		ui.ask("Delete this note?", "It cannot be brought back.", { "Keep it", "Delete" }, function(n)
			if n ~= 2 then return end
			if files.size(open.file) then files.remove(open.file) end
			open.dirty = false
			close()
		end, true)
	end
	if ui.button("", w - 144, 5, 64, 52, { flat = true, glyph = "undo", off = #e.undos == 0 }) then e:undo() end
	if ui.button("To-do", w - 270, 5, 116, 52, { flat = true, glyph = "check", glyphSize = 16 }) then tick(e) end
	screen.rect(0, 63, w, bottom - 63, C.paper)
	-- A tap on the box at the beginning of a to-do ticks it
	local line = e.line
	local x = ui.finger.x0
	local boxed = ui.finger.tapped and x < 20 + ui.char.normal * 4 and ui.finger.y0 > 63
	e:draw(0, 63, w, bottom - 63)
	if boxed and not ui.asking() and string.match(e.lines[e.line], "^%s*%[[ xX]%]") and os.clock() - lastTick > 0.2 then lastTick = os.clock() tick(e) end
end

function app.start(argument)
	read()
	if argument == "new" then new() elseif argument then
		for _, n in notes do if tostring(n.stamp) == argument then edit(n.file, files.load(n.file) or "") end end
	end
end
function app.input(e) ui.input(e) end
function app.update()
	if saveAt and os.clock() > saveAt then save() end
end
function app.draw()
	ui.begin()
	screen.clear(C.paper)
	if open then drawNote() else drawList() end
	ui.finish()
end
function app.stop() save() end

return app
