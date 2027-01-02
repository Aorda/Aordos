-- The building blocks of Aordos' everyday apps: buttons, lists, text fields, an editor and questions.
--   local ui = system.library("ui")
--   function app.input(event) ui.input(event) end
--   function app.draw() ui.begin() ... ui.finish() end
-- Buttons are drawn and asked in one step: if ui.button("Save", 10, 10, 200, 60) then ... end
local ui = {}

local function hex(h) return Color3.fromHex(h) end
local C = {
	paper = hex("#F5EFE1"), card = hex("#FFFCF5"), line = hex("#E2D9C3"), ink = hex("#141828"), soft = hex("#857F70"),
	blue = hex("#2A55E0"), green = hex("#2F9E5B"), red = hex("#D8432F"), orange = hex("#E8622C"), yellow = hex("#FFC93C"), coral = hex("#D97757"),
	night = hex("#12172B"), panel = hex("#1E2540"), dim = hex("#7C86A8"), white = hex("#FFFFFF"),
}
ui.colors = C
local W = screen.width
local CHAR, LINE = {}, {}
for _, size in { "small", "normal", "large" } do CHAR[size], LINE[size] = screen.textSize("M", size) end
ui.char, ui.line = CHAR, LINE

---------------------------------------------------------------- Fingers

local finger = { x = 0, y = 0, x0 = 0, y0 = 0, down = false, moved = false, tapped = false, id = 0 }
ui.finger = finger
local question, focus = nil, nil -- an open question, and the text field that is being written in
local inQuestion, clipped = false, nil
local now = os.clock()
ui.dt = 0

function ui.focus(field)
	focus = field
	system.keyboard(field ~= nil)
	if field then field.blink = now end
end
function ui.focused() return focus end

function ui.input(e)
	local kind = e.kind
	if kind == "touchDown" then
		if finger.down then return end
		finger.id, finger.x0, finger.y0, finger.x, finger.y, finger.down, finger.moved, finger.tapped, finger.at, finger.held = e.finger, e.x, e.y, e.x, e.y, true, false, false, now, false
		finger.owner = nil
	elseif kind == "touchMove" then
		if not finger.down or e.finger ~= finger.id then return end
		finger.x, finger.y = e.x, e.y
		if math.abs(e.x - finger.x0) > 14 or math.abs(e.y - finger.y0) > 14 then finger.moved = true end
	elseif kind == "touchUp" then
		if not finger.down or e.finger ~= finger.id then return end
		finger.down, finger.tapped = false, not finger.moved and not finger.held
	elseif focus then
		if kind == "text" then focus:type(e.text) elseif kind == "keyDown" then
			if e.key == "hide" then ui.focus(nil) else focus:key(e.key) end
		end
	end
end

-- Is this place tapped (the finger went down and up on it), or pressed right now?
function ui.touch(x, y, w, h)
	if question and not inQuestion then return false, false end
	local fx, fy = finger.x0, finger.y0
	if fx < x or fx >= x + w or fy < y or fy >= y + h then return false, false end
	if clipped and (fx < clipped[1] or fx >= clipped[1] + clipped[3] or fy < clipped[2] or fy >= clipped[2] + clipped[4]) then return false, false end
	local tapped = finger.tapped
	if tapped then finger.tapped = false end
	return tapped, finger.down and not finger.moved
end
-- A finger that stays for half a second
function ui.hold(x, y, w, h)
	local _, pressed = ui.touch(x, y, w, h)
	if pressed and not finger.held and now - finger.at > 0.55 then finger.held = true return true end
	return false
end

function ui.begin()
	local t = os.clock()
	ui.dt, now = math.clamp(t - now, 0, 0.1), t
	inQuestion, clipped = false, nil
end

---------------------------------------------------------------- Small things

local GLYPHS = {
	back = { -5, 0, 5, -9, -5, 0, 5, 9 }, next = { 5, 0, -5, -9, 5, 0, -5, 9 }, plus = { -9, 0, 9, 0, 0, -9, 0, 9 }, close = { -7, -7, 7, 7, -7, 7, 7, -7 }, check = { -9, 1, -3, 7, -3, 7, 9, -7 },
	send = { 0, -9, 0, 9, 0, -9, -8, -1, 0, -9, 8, -1 }, more = { -9, -7, 9, -7, -9, 0, 9, 0, -9, 7, 9, 7 }, undo = { -9, -3, 5, -3, -9, -3, -3, -9, -9, -3, -3, 3, 5, -3, 9, 1, 9, 1, 9, 5, 9, 5, 5, 9, 5, 9, -2, 9 },
	trash = { -9, -6, 9, -6, -3, -10, 3, -10, -7, -6, -5, 10, -5, 10, 5, 10, 5, 10, 7, -6, 0, -2, 0, 6 }, play = { -5, -9, 9, 0, 9, 0, -5, 9, -5, 9, -5, -9 }, stop = { -7, -7, 7, -7, 7, -7, 7, 7, 7, 7, -7, 7, -7, 7, -7, -7 },
	pen = { -9, 9, -7, 2, -7, 2, 5, -10, 5, -10, 10, -5, 10, -5, -2, 7, -2, 7, -9, 9 }, search = { 3, 3, 10, 10 }, file = { -7, -10, 3, -10, 3, -10, 8, -5, 8, -5, 8, 10, 8, 10, -7, 10, -7, 10, -7, -10 }, folder = { -10, -7, -3, -7, -3, -7, 0, -4, 0, -4, 10, -4, 10, -4, 10, 8, 10, 8, -10, 8, -10, 8, -10, -7 },
	lock = { -7, 0, 7, 0, 7, 0, 7, 9, 7, 9, -7, 9, -7, 9, -7, 0, -4, 0, -4, -6, -4, -6, 0, -9, 0, -9, 4, -6, 4, -6, 4, 0 },
}
function ui.glyph(name, x, y, color, size, thick)
	local k, g = (size or 20) / 20, GLYPHS[name]
	for i = 1, #g, 4 do screen.line(x + g[i] * k, y + g[i + 1] * k, x + g[i + 2] * k, y + g[i + 3] * k, color, thick or 3) end
	if name == "search" then screen.circle(x - 2 * k, y - 2 * k, 7.5 * k, color) screen.circle(x - 2 * k, y - 2 * k, 4.5 * k, ui.under or C.paper) end
end

-- The number of letters, also with umlauts; and the first n of them
function ui.length(s) return utf8.len(s) or #s end
function ui.cut(s, n)
	if #s <= n or ui.length(s) <= n then return s end
	return string.sub(s, 1, (utf8.offset(s, n) or n) - 1) .. "…"
end

-- Splits a text into lines of at most n letters, between words where possible. Returns for every line its first and last byte
local function breaks(s, n)
	local out, from, size = {}, 1, #s
	if size <= n then return { 1, size } end
	while from <= size do
		-- the longest piece that fits
		local last, count, space = from, 0, nil
		local i = from
		while i <= size and count < n do
			local b = string.byte(s, i)
			local step = if b < 0x80 then 1 elseif b < 0xE0 then 2 elseif b < 0xF0 then 3 else 4
			if b == 32 then space = i end
			last, count, i = i + step - 1, count + 1, i + step
		end
		if i <= size and string.byte(s, i) == 32 then last = i elseif i <= size and space and space > from then last = space end
		table.insert(out, from)
		table.insert(out, last)
		from = last + 1
	end
	return out
end
function ui.wrap(text, n)
	local out = {}
	for _, s in string.split(text, "\n") do
		local b = breaks(s, n)
		for i = 1, #b, 2 do table.insert(out, (string.gsub(string.sub(s, b[i], b[i + 1]), "%s+$", ""))) end
	end
	return out
end

-- options: color, text (colour), size, off (gray and dead), glyph (a small drawing instead of the text, or before it), flat
function ui.button(text, x, y, w, h, options)
	local o = options or {}
	local tapped, pressed = false, false
	if not o.off then tapped, pressed = ui.touch(x, y, w, h) end
	local color = o.color or C.blue
	local ink = o.text or (if o.flat then C.ink else C.paper)
	local r = math.min(16, h / 3)
	if o.off then screen.alpha(0.4) end
	local down = 0
	if not o.flat then
		screen.rect(x, y + 4, w, h - 4, color:Lerp(C.ink, 0.45), r)
		down = if pressed then 3 else 0
		screen.rect(x, y + down, w, h - 4, color, r)
	elseif pressed or o.color then screen.rect(x, y, w, h, if o.color then (if pressed then o.color:Lerp(C.ink, 0.12) else o.color) else C.line, r) end
	local size = o.size or "small"
	local cy = y + down + (if o.flat then h / 2 else (h - 4) / 2)
	local width = CHAR[size] * ui.length(text)
	local cx = x + w / 2
	if o.glyph then
		ui.glyph(o.glyph, if text == "" then cx else cx - width / 2 - 6, cy, ink, o.glyphSize or 20)
		cx += 14
	end
	if text ~= "" then screen.text(text, cx - width / 2, cy - LINE[size] / 2, ink, size) end
	if o.off then screen.alpha(1) end
	return tapped
end

-- A card with a title and a line below it. options: glyph, color, right (a text), card (colour), ink, soft
function ui.row(title, below, x, y, w, h, options)
	local o = options or {}
	local tapped, pressed = ui.touch(x, y, w, h)
	local card = o.card or C.card
	screen.rect(x, y, w, h, if pressed then card:Lerp(o.ink or C.ink, 0.1) else card, 14)
	local left = x + 20
	if o.glyph then
		ui.glyph(o.glyph, x + 32, y + h / 2, o.color or C.blue, 22)
		left = x + 64
	elseif o.icon then
		screen.icon(o.icon, x + 12, y + h / 2 - 22, 44)
		left = x + 70
	end
	local room = x + w - 16 - left
	if o.right then
		local rw = CHAR.small * ui.length(o.right)
		screen.text(o.right, x + w - 18 - rw, y + h / 2 - LINE.small / 2, o.soft or C.soft, "small")
		room -= rw + 14
	end
	local has = below and below ~= ""
	screen.text(ui.cut(title, room // CHAR.normal), left, y + h / 2 - (if has then LINE.normal - 1 else LINE.normal / 2), o.ink or C.ink, "normal")
	if has then screen.text(ui.cut(below, room // CHAR.small), left, y + h / 2 + 3, o.soft or C.soft, "small") end
	return tapped
end

function ui.switch(on, x, y, color)
	local tapped = ui.touch(x - 14, y - 10, 92, 56)
	screen.rect(x, y, 64, 36, if on then color or C.green else C.line, 18)
	screen.circle(if on then x + 46 else x + 18, y + 18, 14, C.white)
	return tapped
end
-- Returns the new value from 0 to 1, and true when the finger lets go
function ui.slider(key, value, x, y, w, color)
	local ours = finger.owner == key
	if finger.down and not finger.owner and not question and finger.x0 >= x - 20 and finger.x0 < x + w + 20 and finger.y0 >= y - 28 and finger.y0 < y + 28 then finger.owner, ours = key, true end
	if ours then value = math.clamp((finger.x - x) / w, 0, 1) end
	screen.rect(x, y - 6, w, 12, C.line, 6)
	screen.rect(x, y - 6, math.max(12, w * value), 12, color or C.blue, 6)
	screen.circle(x + w * value, y, 17, color or C.blue)
	screen.circle(x + w * value, y, 9, C.white)
	local done = ours and not finger.down
	if done then finger.owner = nil end
	return value, done
end

---------------------------------------------------------------- Scrolling

-- local y = ui.scroll(state, x, y, w, h, heightOfEverything) ... draw at y ... ui.endScroll(). state is a table that the app keeps
function ui.scroll(s, x, y, w, h, all)
	s.at, s.speed = s.at or 0, s.speed or 0
	local most = math.max(0, all - h)
	local blocked = question and not inQuestion
	if finger.down and not blocked and (finger.owner == nil or finger.owner == s) and finger.moved and finger.x0 >= x and finger.x0 < x + w and finger.y0 >= y and finger.y0 < y + h then
		if finger.owner == nil then finger.owner, s.last = s, finger.y0 end
		local d = s.last - finger.y
		s.last = finger.y
		s.at += d
		s.speed = s.speed * 0.6 + d / math.max(ui.dt, 0.01) * 0.4
		s.stick = false
	else
		if finger.owner == s and not finger.down then finger.owner = nil end
		if math.abs(s.speed) > 20 then s.at += s.speed * ui.dt s.speed *= math.exp(-3.5 * ui.dt) else s.speed = 0 end
	end
	if s.at >= most - 2 then s.stick = true end -- at the end: apps that add lines can stay there
	if s.at > most then s.at = most s.speed = 0 end
	if s.at < 0 then s.at = 0 s.speed = 0 end
	s.most, s.x, s.y, s.w, s.h, s.all = most, x, y, w, h, all
	clipped = { x, y, w, h }
	screen.clip(x, y, w, h)
	return y - math.floor(s.at + 0.5), s
end
function ui.endScroll(s, color)
	if s and s.most > 0 then
		local size = math.max(30, s.h * s.h / s.all)
		screen.alpha(0.35)
		screen.rect(s.x + s.w - 6, s.y + (s.h - size) * s.at / s.most, 4, size, color or C.soft, 2)
		screen.alpha(1)
	end
	clipped = nil
	screen.clip()
end

---------------------------------------------------------------- One line of text

local Field = {}
Field.__index = Field
-- options: text, hint, secret (shows dots), most (letters), done (a function for Enter), changed
function ui.field(options)
	local f = setmetatable(options or {}, Field)
	f.text = f.text or ""
	f.at, f.blink, f.from = #f.text + 1, 0, 0
	return f
end
local function before(s, at) -- where the letter before this place begins
	at -= 1
	while at > 1 and bit32.band(string.byte(s, at), 0xC0) == 0x80 do at -= 1 end
	return at
end
local function after(s, at)
	at += 1
	while at <= #s and bit32.band(string.byte(s, at), 0xC0) == 0x80 do at += 1 end
	return at
end
function Field:set(text) self.text, self.at, self.from = text, #text + 1, 0 end
function Field:type(t)
	if ui.length(self.text) >= (self.most or 200) then return end
	self.text, self.at, self.blink = string.sub(self.text, 1, self.at - 1) .. t .. string.sub(self.text, self.at), self.at + #t, now
	if self.changed then self.changed(self.text) end
end
function Field:key(k)
	self.blink = now
	if k == "backspace" and self.at > 1 then
		local b = before(self.text, self.at)
		self.text, self.at = string.sub(self.text, 1, b - 1) .. string.sub(self.text, self.at), b
		if self.changed then self.changed(self.text) end
	elseif k == "left" and self.at > 1 then self.at = before(self.text, self.at)
	elseif k == "right" and self.at <= #self.text then self.at = after(self.text, self.at)
	elseif k == "enter" then if self.done then self.done(self.text) else ui.focus(nil) end end
end
function Field:draw(x, y, w, h, o)
	o = o or {}
	local active = focus == self
	local card, ink, soft = o.card or C.card, o.ink or C.ink, o.soft or C.soft
	local tapped = ui.touch(x, y, w, h)
	screen.rect(x, y, w, h, if active then (o.color or C.blue) else (o.line or C.line), 14)
	screen.rect(x + 2, y + 2, w - 4, h - 4, card, 12)
	local cw, room = CHAR.normal, (w - 32) // CHAR.normal
	local shown, column = self.text, ui.length(string.sub(self.text, 1, self.at - 1))
	if self.secret then shown = string.rep("•", ui.length(self.text)) end
	self.from = math.clamp(self.from, math.max(0, column - room), column)
	if tapped then
		if not active then ui.focus(self) end
		local c = math.clamp(self.from + math.floor((finger.x0 - x - 16) / cw + 0.5), 0, ui.length(self.text))
		self.at = utf8.offset(self.text, c + 1) or #self.text + 1
	end
	local ty = y + (h - LINE.normal) / 2
	if shown == "" and self.hint then screen.text(ui.cut(self.hint, room), x + 16, ty, soft, "normal") else
		local a, b = utf8.offset(shown, self.from + 1) or 1, utf8.offset(shown, self.from + room + 2)
		screen.text(string.sub(shown, a, (b or #shown + 1) - 1), x + 16, ty, ink, "normal")
	end
	if active and (now - self.blink) % 1 < 0.6 then screen.rect(x + 16 + (column - self.from) * cw - 1, ty + 2, 3, LINE.normal - 4, o.color or C.blue) end
	return tapped
end

---------------------------------------------------------------- Many lines of text

local Editor = {}
Editor.__index = Editor
-- options: text, size, code (colours and line numbers, long lines go on to the right), dark, changed
function ui.editor(options)
	local e = setmetatable(options or {}, Editor)
	e.size = e.size or (if e.code then "small" else "normal")
	e.scroll, e.side, e.blink, e.undos = {}, 0, 0, {}
	e:set(e.text or "")
	return e
end
function Editor:set(text)
	self.text = nil
	self.lines = string.split((string.gsub(string.gsub(text, "\r", ""), "\t", if self.code then "\t" else "  ")), "\n")
	self.line, self.at, self.rows, self.undos = 1, 1, {}, {}
	self.scroll.at, self.scroll.speed, self.side = 0, 0, 0
end
function Editor:get() return table.concat(self.lines, "\n") end
-- All changes go through here: the lines from first to last become these. So every one can be taken back
function Editor:change(first, last, new, line, at, kind)
	local lines, old = self.lines, {}
	for i = first, last do table.insert(old, lines[i]) end
	local top = self.undos[#self.undos]
	if not (kind and top and top.kind == kind and top.first == first and top.count == 1 and #new == 1 and #old == 1 and now - top.time < 1.5) then
		if #self.undos >= 80 then table.remove(self.undos, 1) end
		top = { first = first, count = #new, old = old, line = self.line, at = self.at, kind = kind }
		table.insert(self.undos, top)
	end
	top.time = now
	self:put(first, #old, new)
	self.line, self.at, self.blink, self.follow = line, at, now, true
	if self.changed then self.changed() end
end
function Editor:put(first, count, new)
	local lines = self.lines
	if count == #new then for i, s in new do lines[first + i - 1] = s self.rows[first + i - 1] = nil end return end
	local rest = table.move(lines, first + count, #lines, 1, {})
	for i = #lines, first, -1 do lines[i] = nil end
	for _, s in new do table.insert(lines, s) end
	table.move(rest, 1, #rest, #lines + 1, lines)
	self.rows = {}
end
function Editor:undo()
	local u = table.remove(self.undos)
	if not u then return false end
	self:put(u.first, u.count, u.old)
	self.line, self.at, self.follow, self.blink = u.line, u.at, true, now
	if self.changed then self.changed() end
	return true
end
function Editor:type(t)
	local s = self.lines[self.line]
	local a, b = string.sub(s, 1, self.at - 1), string.sub(s, self.at)
	if string.find(t, "\n", 1, true) then
		local new = string.split(t, "\n")
		new[1] = a .. new[1]
		local n = #new
		local at = #new[n] + 1
		new[n] ..= b
		self:change(self.line, self.line, new, self.line + n - 1, at)
	else self:change(self.line, self.line, { a .. t .. b }, self.line, self.at + #t, "type") end
end
function Editor:key(k)
	local s = self.lines[self.line]
	self.blink, self.follow = now, true
	if k == "backspace" then
		if self.at > 1 then
			local b = before(s, self.at)
			self:change(self.line, self.line, { string.sub(s, 1, b - 1) .. string.sub(s, self.at) }, self.line, b, "delete")
		elseif self.line > 1 then
			local p = self.lines[self.line - 1]
			self:change(self.line - 1, self.line, { p .. s }, self.line - 1, #p + 1)
		end
	elseif k == "enter" then
		local a, b = string.sub(s, 1, self.at - 1), string.sub(s, self.at)
		local indent = ""
		if self.todos and string.match(a, "^%s*%[[ xX]%]") then -- the next thing to do; an empty one ends the list
			if string.match(s, "^%s*%[[ xX]%]%s*$") then self:change(self.line, self.line, { "" }, self.line, 1) return end
			indent = (string.match(a, "^%s*") or "") .. "[ ] "
		end
		if self.code then -- the next line begins where this one did, and further in after a beginning
			indent = string.match(a, "^%s*") or ""
			local bare = string.gsub(a, "%-%-.*$", "")
			if string.match(bare, "%f[%w]then%s*$") or string.match(bare, "%f[%w]do%s*$") or string.match(bare, "%f[%w]else%s*$") or string.match(bare, "%f[%w]repeat%s*$") or string.match(bare, "[{(]%s*$") or string.match(bare, "function[^()]*%([^()]*%)%s*$") then indent ..= "\t" end
		end
		self:change(self.line, self.line, { a, indent .. b }, self.line + 1, #indent + 1)
	elseif k == "left" then
		if self.at > 1 then self.at = before(s, self.at) elseif self.line > 1 then self.line -= 1 self.at = #self.lines[self.line] + 1 end
	elseif k == "right" then
		if self.at <= #s then self.at = after(s, self.at) elseif self.line < #self.lines then self.line += 1 self.at = 1 end
	elseif k == "up" or k == "down" then
		local to = self.line + (if k == "up" then -1 else 1)
		if self.lines[to] then
			local c = ui.length(string.sub(s, 1, self.at - 1))
			self.line, self.at = to, utf8.offset(self.lines[to], math.min(c, ui.length(self.lines[to])) + 1) or 1
		end
	elseif k == "tab" then self:type("\t") end
end
function Editor:go(line, at)
	self.line = math.clamp(line, 1, #self.lines)
	self.at, self.follow, self.middle = math.clamp(at or 1, 1, #self.lines[self.line] + 1), true, true
end

local KEYWORDS = {}
for w in string.gmatch("and break continue do else elseif end false for function if in local nil not or repeat return then true until while", "%a+") do KEYWORDS[w] = true end
local CODE = { word = hex("#FF8A6B"), text = hex("#8FD98B"), number = hex("#FFC96B"), note = hex("#6F7BA3"), call = hex("#7FB6FF"), plain = hex("#E8E9F2") }
local painted, paintedCount = {}, 0
local function paint(s) -- splits a line of Luau into pieces with colours
	local p = painted[s]
	if p then return p end
	p = {}
	local i, n = 1, #s
	local function add(to, color) table.insert(p, string.sub(s, i, to)) table.insert(p, color) i = to + 1 end
	while i <= n do
		local c = string.sub(s, i, i)
		if string.sub(s, i, i + 1) == "--" then add(n, CODE.note)
		elseif c == '"' or c == "'" or c == "`" then
			local e = i + 1
			while e <= n and string.sub(s, e, e) ~= c do if string.sub(s, e, e) == "\\" then e += 1 end e += 1 end
			add(math.min(e, n), CODE.text)
		elseif string.match(c, "[%a_]") then
			local _, e = string.find(s, "^[%w_]+", i)
			local w = string.sub(s, i, e)
			add(e, if KEYWORDS[w] then CODE.word elseif string.match(s, "^%s*[({\"]", e + 1) then CODE.call else CODE.plain)
		elseif string.match(c, "%d") then
			local _, e = string.find(s, "^[%w_.]+", i)
			add(e, CODE.number)
		else
			local _, e = string.find(s, "^[^%w_\"'`%-]+", i)
			add(e or i, CODE.plain)
		end
	end
	if paintedCount > 400 then painted, paintedCount = {}, 0 end
	painted[s] = p
	paintedCount += 1
	return p
end

function Editor:rowsOf(i, columns)
	local r = self.rows[i]
	if not r then r = breaks(self.lines[i], columns) self.rows[i] = r end
	return r
end
function Editor:draw(x, y, w, h)
	local cw, lh, code = CHAR[self.size], LINE[self.size] + (if self.code then 0 else 3), self.code
	local active = focus == self
	local margin = if code then (#tostring(#self.lines) + 1) * CHAR.small + 10 else 20
	local columns = math.max(8, (w - margin - 16) // cw)
	if columns ~= self.columns then self.columns, self.rows = columns, {} end
	local lines = self.lines
	-- how high everything is, and where the cursor is
	local top, total, cursorRow, cursorColumn = {}, 0, 0, 0
	if code then
		total = #lines
		cursorRow = self.line - 1
		cursorColumn = ui.length((string.gsub(string.sub(lines[self.line], 1, self.at - 1), "\t", "    ")))
	else
		for i = 1, #lines do
			top[i] = total
			local r = self:rowsOf(i, columns)
			if i == self.line then
				for k = 1, #r, 2 do if self.at >= r[k] then cursorRow, cursorColumn = total + k // 2, ui.length(string.sub(lines[i], r[k], self.at - 1)) end end
				if cursorColumn > columns then cursorColumn = columns end
			end
			total += #r // 2
		end
	end
	local all = total * lh + 24 + (if code then lh * 2 else 0)
	if self.follow or self.lastHeight ~= h then
		local s, cy = self.scroll, cursorRow * lh
		if active or self.follow then
			s.at = s.at or 0
			if self.middle then s.at = cy - h / 2 self.middle = false end
			if cy + lh + 24 > s.at + h then s.at = cy + lh + 24 - h end
			if cy < s.at then s.at = cy end
			if code then if cursorColumn - self.side > columns - 2 then self.side = cursorColumn - columns + 8 elseif cursorColumn < self.side then self.side = math.max(0, cursorColumn - 8) end end
		end
		self.follow, self.lastHeight = false, h
	end
	if code and finger.owner == nil and finger.down and finger.moved and math.abs(finger.x - finger.x0) > math.abs(finger.y - finger.y0) * 1.5 and finger.y0 >= y and finger.y0 < y + h and not question then finger.owner, self.side0 = self, self.side end
	if finger.owner == self then
		self.side = math.max(0, self.side0 - math.floor((finger.x - finger.x0) / cw + 0.5))
		if not finger.down then finger.owner = nil end
	end
	local y0, s = ui.scroll(self.scroll, x, y, w, h, all)
	y0 += 10
	local tapped = ui.touch(x, y, w, h)
	local hitRow, hitColumn
	if tapped then hitRow, hitColumn = math.clamp((finger.y0 - y0) // lh, 0, math.max(0, total - 1)), math.max(0, math.floor((finger.x0 - x - margin) / cw + 0.5)) end
	local firstRow, lastRow = math.max(0, (y - y0) // lh), (y + h - y0) // lh
	local ink = if self.dark or code then CODE.plain else C.ink
	if code then
		for i = firstRow + 1, math.min(lastRow + 1, total) do
			local ly, text = y0 + (i - 1) * lh, lines[i]
			if i == self.line then screen.rect(x, ly - 1, w, lh, C.panel) end
			if i == self.mark then screen.rect(x, ly - 1, w, lh, hex("#5A2430")) end
			local number = tostring(i)
			screen.text(number, x + margin - 14 - #number * CHAR.small, ly, if i == self.line then C.paper else CODE.note, "small")
			screen.clip(math.max(x + margin - 3, 0), y, w - margin + 3, h)
			local column = -self.side
			local p = paint(text)
			for k = 1, #p, 2 do
				local piece = p[k]
				if string.find(piece, "\t", 1, true) then piece = string.gsub(piece, "\t", "    ") end
				local n = ui.length(piece)
				if column + n > 0 and column < columns + 2 then screen.text(piece, x + margin + column * cw, ly, p[k + 1], self.size) end
				column += n
			end
			screen.clip(x, y, w, h)
		end
		if tapped then
			self.line = hitRow + 1
			local text, want, at = lines[self.line], hitColumn + self.side, 1
			local column = 0
			while at <= #text and column < want do column += if string.byte(text, at) == 9 then 4 else 1 at = after(text, at) end
			self.at = at
		end
	else
		local i = 1
		while i < #lines and top[i + 1] <= firstRow do i += 1 end
		while i <= #lines and top[i] <= lastRow do
			local r, text = self:rowsOf(i, columns), lines[i]
			for k = 1, #r, 2 do
				local row = top[i] + k // 2
				if row >= firstRow and row <= lastRow then
					local from, rx, ry = r[k], x + margin, y0 + row * lh
					local space, mark = nil, nil
					if self.todos then space, mark = string.match(text, "^(%s*)%[([ xX])%]") end
					if mark and k == 1 then -- a box to tick
						local bx = rx + #space * cw
						screen.rect(bx + 2, ry, 28, 28, if mark == " " then C.soft else C.green, 8)
						if mark == " " then screen.rect(bx + 5, ry + 3, 22, 22, C.card, 6) else ui.glyph("check", bx + 16, ry + 14, C.white, 15) end
						from += #space + 3
						rx += (#space + 3) * cw
					end
					screen.text(string.sub(text, from, r[k + 1]), rx, ry, if mark and mark ~= " " then C.soft else ink, self.size)
				end
				if row == hitRow then
					self.line = i
					local piece = string.sub(text, r[k], r[k + 1])
					self.at = r[k] + (utf8.offset(piece, math.min(hitColumn, ui.length(piece)) + 1) or #piece + 1) - 1
				end
			end
			i += 1
		end
	end
	if tapped then
		self.blink, self.mark = now, nil
		if not active and not self.readonly then ui.focus(self) end
	end
	if active and (now - self.blink) % 1 < 0.6 then screen.rect(x + margin + (cursorColumn - (if code then self.side else 0)) * cw - 1, y0 + cursorRow * lh + 1, 3, LINE[self.size] - 2, if code then C.yellow else C.blue) end
	ui.endScroll(s, if code then C.dim else nil)
end

---------------------------------------------------------------- Questions

-- ui.ask("Delete?", "It cannot be brought back.", { "Keep it", "Delete" }, function(number) end). The last one is red if danger is true
function ui.ask(title, text, buttons, done, danger)
	ui.focus(nil)
	question = { title = title, lines = ui.wrap(text or "", 44), buttons = buttons, done = done, danger = danger, since = now }
end
-- ui.prompt("New name", "hint", "text", "Save", function(text) end)
function ui.prompt(title, hint, text, button, done)
	local q = { title = title, lines = {}, buttons = { "Cancel", button }, since = now }
	q.field = ui.field({ hint = hint, text = text, most = 60, done = function() q.enter = true end })
	q.done = function(n) if n == 2 then done(q.field.text) end end
	question = q
	ui.focus(q.field)
end
function ui.asking() return question ~= nil end

function ui.finish()
	local q = question
	if q then
		inQuestion = true
		local bottom = screen.height - system.keyboardHeight()
		local w, h = 620, 104 + #q.lines * LINE.small + (if q.field then 74 else 0) + 30
		local x, y = (W - w) / 2, math.max(6, (bottom - h) / 2)
		screen.alpha(math.min(0.55, (now - q.since) * 4))
		screen.rect(0, 0, W, screen.height, C.ink)
		screen.alpha(1)
		screen.rect(x, y, w, h, C.paper, 22)
		screen.text(ui.cut(q.title, (w - 50) // CHAR.normal), x + 26, y + 16, C.ink, "normal")
		local ty = y + 54
		for _, s in q.lines do screen.text(s, x + 26, ty, C.soft, "small") ty += LINE.small end
		if q.field then q.field:draw(x + 24, ty + 2, w - 48, 58) end
		local n = #q.buttons
		local bw = (w - 48 - (n - 1) * 14) / n
		for i, b in q.buttons do
			local last = i == n
			local hit = ui.button(b, x + 24 + (i - 1) * (bw + 14), y + h - 74, bw, 56, { color = if last then (if q.danger then C.red else C.blue) else C.line, text = if last then C.paper else C.ink })
			if (hit or (last and q.enter)) and now - q.since > 0.15 then
				question = nil
				ui.focus(nil)
				if q.done then q.done(i) end
				break
			end
		end
		inQuestion = false
	end
	finger.tapped = false
end

return ui
