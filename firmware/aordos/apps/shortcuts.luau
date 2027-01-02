--@name Shortcuts
--@color #C2417C
--@part Block 0,0.9,0 6,1.4,4.6 #3A4060
--@part Block 0,1.65,0 5.5,0.2,4.1 #1E2540
--@part Block -1.8,2,-1 1.3,0.8,1.3 #D8432F
--@part Block 0,2,-1 1.3,0.8,1.3 #FFC93C
--@part Block 1.8,2,-1 1.3,0.8,1.3 #4CB86A
--@part Block -1.8,2,0.75 1.3,0.8,1.3 #3F9BDC
--@part Block 0,2,0.75 1.3,0.8,1.3 #C2417C
--@part Block 1.8,2,0.75 1.3,0.8,1.3 #F5EFE1
--@part Cylinder 0,2.2,-3 0.5,0.5,0.5 #C9CEDC 0,0,90
--@part Block 0,3.9,-2.6 0.35,3.6,0.35 #C9CEDC
--@part Block 0,5.9,-2.6 1.4,1.2,0.6 #C9CEDC
--@part Block -0.3,6.7,-2.6 0.2,0.6,0.3 #FFD45C
--@part Block 0.3,6.7,-2.6 0.2,0.6,0.3 #FFD45C
-- Aordos as a small keyboard for your PC: every button presses a combination of keys there.

local ui = system.library("ui")
local C = ui.colors
local app = {}

local COLORS = { red = "#D8432F", orange = "#E8622C", yellow = "#C98A0C", green = "#2F9E5B", blue = "#2A55E0", purple = "#5B4BD6", pink = "#C2417C", gray = "#3A4262" }
local ORDER = { "blue", "green", "red", "orange", "yellow", "purple", "pink", "gray" }
-- Made for Windows. Every button can be changed
local START = {
	{ name = "Studio", keys = {
		{ "Play", "f5", "green" }, { "Play here", "f6", "green" }, { "Run", "f8", "green" }, { "Stop", "shift+f5", "red" },
		{ "Save", "ctrl+s", "blue" }, { "Undo", "ctrl+z", "gray" }, { "Redo", "ctrl+y", "gray" }, { "Find in all", "ctrl+shift+f", "purple" },
		{ "Duplicate", "ctrl+d", "gray" }, { "Group", "ctrl+g", "gray" }, { "Ungroup", "ctrl+u", "gray" }, { "Publish", "alt+p", "orange" } } },
	{ name = "Windows", keys = {
		{ "Copy", "ctrl+c", "gray" }, { "Paste", "ctrl+v", "gray" }, { "Clipboard", "win+v", "blue" }, { "Screenshot", "win+shift+s", "purple" },
		{ "Desktop", "win+d", "blue" }, { "All windows", "win+tab", "blue" }, { "Files", "win+e", "yellow" }, { "Emoji", "win+.", "pink" },
		{ "Left half", "win+left", "gray" }, { "Right half", "win+right", "gray" }, { "Tasks", "ctrl+shift+esc", "gray" }, { "Lock", "win+l", "red" } } },
	{ name = "Sound", keys = {
		{ "Play", "play", "green" }, { "Back", "previous", "gray" }, { "Next", "next", "gray" }, { "Mute", "mute", "red" },
		{ "Quieter", "quieter", "blue" }, { "Louder", "louder", "blue" } } },
	{ name = "Mine", keys = {} },
}
local pages, page, editing = nil, 1, false
local pressedAt, wrong = {}, nil

local function save()
	local ok, why = files.save("shortcuts.json", json.encode(pages))
	if not ok then ui.ask("It could not be saved", why, { "OK" }) end
end
local function edit(i)
	local list = pages[page].keys
	local k = list[i] or { "", "", "blue" }
	ui.prompt("What should the button say?", "such as Save", k[1], "Next", function(name)
		if name == "" then return end
		local function askKeys(text)
			ui.prompt("Which keys should it press?", "such as ctrl+shift+s", text, "Save", function(s)
				local ok, why = keys.check(s)
				if not ok then ui.ask("These keys do not work", why, { "OK" }, function() askKeys(s) end) return end
				list[i] = { string.sub(name, 1, 24), s, k[3] }
				save()
			end)
		end
		askKeys(k[2])
	end)
end
local function change(i)
	local list = pages[page].keys
	local k = list[i]
	ui.ask(k[1], k[2], { "Remove", "Colour", "Change" }, function(n)
		if n == 1 then table.remove(list, i) save() elseif n == 2 then k[3] = ORDER[(table.find(ORDER, k[3]) or 1) % #ORDER + 1] save() else edit(i) end
	end)
end

local function drawStart()
	local w = screen.width
	screen.text("A keyboard for your PC", w / 2, 40, C.ink, "large", "center")
	for i, s in { "Every button here presses keys on the PC that", "the USB cable goes to. For that Aordos starts", "again as a keyboard, which takes some seconds.", "After the next restart it is as before." } do
		screen.text(s, w / 2, 106 + (i - 1) * 34, C.soft, "normal", "center")
	end
	if ui.button("Connect as a keyboard", w / 2 - 190, 276, 380, 76, { color = Color3.fromHex(COLORS.pink), size = "normal" }) then keys.connect() end
end
local function drawKeys(state)
	local w, top = screen.width, 64
	screen.rect(0, 0, w, top, C.card)
	local tw = (w - 130) / #pages
	for i, p in pages do
		local x = 6 + (i - 1) * tw
		if ui.touch(x, 0, tw, top) then page = i wrong = nil end
		if page == i then screen.rect(x + 2, 7, tw - 4, top - 14, C.line, 14) end
		screen.text(p.name, x + tw / 2, 16, if page == i then C.ink else C.soft, "normal", "center")
	end
	if ui.button(if editing then "Done" else "Change", w - 116, 7, 108, 52, { flat = not editing, color = if editing then C.green else nil }) then editing = not editing end
	local list = pages[page].keys
	local bw, bh = (w - 24 - 3 * 12) / 4, (screen.height - top - 24 - 2 * 12) / 3
	for i = 1, 12 do
		local k = list[i]
		local x, y = 12 + (i - 1) % 4 * (bw + 12), top + 12 + (i - 1) // 4 * (bh + 12)
		if k then
			local tapped, pressed = ui.touch(x, y, bw, bh)
			local color = Color3.fromHex(COLORS[k[3]] or COLORS.gray)
			local glow = math.clamp(1 - (os.clock() - (pressedAt[k] or -9)) * 3, 0, 1)
			screen.rect(x, y + 5, bw, bh - 5, color:Lerp(C.ink, 0.45), 18)
			screen.rect(x, y + (if pressed then 4 else 0), bw, bh - 5, color:Lerp(C.white, glow * 0.5), 18)
			local oy = y + (if pressed then 4 else 0)
			local big = #k[1] * ui.char.normal <= bw - 16
			screen.text(k[1], x + bw / 2, oy + bh / 2 - 34, C.white, if big then "normal" else "small", "center")
			screen.text(ui.cut(k[2], (bw - 10) // ui.char.small), x + bw / 2, oy + bh / 2 + 4, color:Lerp(C.white, 0.65), "small", "center")
			if editing then screen.circle(x + bw - 16, y + 16, 15, C.paper) ui.glyph("pen", x + bw - 16, y + 16, C.ink, 14, 2) end
			if tapped then
				if editing then change(i) else
					pressedAt[k] = os.clock()
					local ok, why = keys.press(k[2])
					wrong = if ok then nil else why
				end
			end
		elseif i == #list + 1 and (editing or #list == 0) then
			if ui.touch(x, y, bw, bh) then edit(i) end
			screen.rect(x, y, bw, bh - 5, C.line, 18)
			ui.glyph("plus", x + bw / 2, y + bh / 2, C.soft, 30, 4)
		end
	end
	if state ~= "ready" or wrong then
		screen.rect(100, screen.height - 56, w - 200, 44, C.ink, 14)
		screen.text(if state ~= "ready" then "Waiting for the PC ..." else wrong, w / 2, screen.height - 47, C.paper, "small", "center")
	end
end

function app.start()
	local s = files.load("shortcuts.json")
	pages = s and json.decode(s) or START
end
function app.input(e) ui.input(e) end
function app.draw()
	ui.begin()
	screen.clear(C.paper)
	local state = keys.state()
	if state == "off" then drawStart() else drawKeys(state) end
	ui.finish()
end

return app
