--@name Settings
--@color #3B6FD8
--@part Block 0,0.3,0 4.6,0.6,4 #3A4060
--@part Block 0,1.6,0 2.9,2.2,2.5 #F5EFE1
--@part Block 0,2.85,0 3.3,0.35,2.9 #3B6FD8
--@part Block -0.55,1.25,1.3 0.8,1.4,0.1 #10142A
--@part Block 0.75,1.75,1.3 0.8,0.7,0.1 #FFD45C 0,0,0 glow
--@part Block -0.7,4.6,0 0.22,3.6,0.22 #D8432F 0,0,-9
--@part Block 0.7,4.6,0 0.22,3.6,0.22 #D8432F 0,0,9
--@part Block 0,3.7,0 1.7,0.18,0.2 #F5EFE1
--@part Block 0,4.7,0 1.3,0.18,0.2 #F5EFE1
--@part Block 0,5.7,0 0.9,0.18,0.2 #F5EFE1
--@part Cylinder 0,6.9,0.25 0.3,2.1,2.1 #F5EFE1 0,90,0
--@part Cylinder 0,6.9,0.45 0.2,1.5,1.5 #3B6FD8 0,90,0
--@part Ball 0,6.9,0.85 0.5,0.5,0.5 #FFD45C 0,0,0 glow
--@part Ball 0,8.2,0 0.45,0.45,0.45 #E8483F 0,0,0 glow
-- Wi-Fi, the light of the screen, and the clock.

local ui = system.library("ui")
local C = ui.colors
local app = {}

local PAGES = { { "Wi-Fi", "wifi" }, { "Screen", "light" }, { "Clock", "clock" }, { "About", "about" } }
local page = "wifi"
local SIDE = 200 -- the width of the list on the left
local X = SIDE + 26
local WIDTH = screen.width - X - 24

local net, networks, nextLook, lastScan = web.state(), {}, 0, -100
local list = {}
local light = system.brightness()
local zone, summer = system.zone()

local function bars(strength, x, y, color)
	local n = if strength > -62 then 3 elseif strength > -74 then 2 else 1
	for i = 1, 3 do screen.rect(x + (i - 1) * 10, y + 10 - i * 8, 7, 4 + i * 8, if i <= n then color else C.line, 2) end
end

local function join(n)
	if not n.locked then web.join(n.name, "") return end
	ui.prompt("Password for " .. n.name, "password", "", "Join", function(password) web.join(n.name, password) end)
end

local function heading(text, below)
	screen.text(text, X, 18, C.ink, "large")
	if below then screen.text(ui.cut(below, WIDTH // ui.char.small), X, 68, C.soft, "small") end
end

local pages = {}
function pages.wifi()
	local below
	if net.wifi == "online" then below = "Connected to " .. net.network
	elseif net.wifi == "joining" then below = "Joining " .. net.network .. " ..."
	elseif net.wifi == "failed" then below = net.problem
	else below = "Choose a network. Only 2.4 GHz works." end
	heading("Wi-Fi", below)
	local y = 104
	if net.wifi ~= "off" then
		screen.rect(X, y, WIDTH, 64, C.card, 14)
		local color = if net.wifi == "online" then C.green elseif net.wifi == "failed" then C.red else C.yellow
		screen.circle(X + 30, y + 32, 9, color)
		screen.text(ui.cut(net.network, 20), X + 54, y + 17, C.ink, "normal")
		if net.address ~= "" and net.wifi == "online" then screen.text(net.address, X + 54 + math.min(21, ui.length(net.network) + 1) * ui.char.normal, y + 20, C.soft, "small") end
		if ui.button("Forget", X + WIDTH - 112, y + 8, 100, 50, { color = C.line, text = C.ink }) then
			ui.ask("Forget this network?", "Aordos will no longer join " .. net.network .. " by itself.", { "Keep it", "Forget" }, function(n) if n == 2 then web.leave() end end, true)
		end
		y += 78
	end
	local h = screen.height - y
	local others = {}
	for _, n in networks do if n.name ~= net.network or net.wifi == "failed" then table.insert(others, n) end end
	local y0, s = ui.scroll(list, X, y, WIDTH, h, #others * 66 + 16)
	for i, n in others do
		local ry = y0 + (i - 1) * 66
		if ry > y - 66 and ry < y + h then
			if ui.row(n.name, nil, X, ry, WIDTH - 12, 58, { glyph = if n.locked then "lock" else "next", color = C.soft }) then join(n) end
			bars(n.strength, X + WIDTH - 62, ry + 30, C.ink)
		end
	end
	if #others == 0 then screen.text(if net.scanning then "Looking for networks ..." else "No other network found.", X, y0 + 8, C.soft, "small") end
	ui.endScroll(s)
end

function pages.light()
	heading("Screen", "How bright the light behind the screen is.")
	local v, done = ui.slider("light", (light - 0.05) / 0.95, X + 20, 150, WIDTH - 40, C.orange)
	local new = math.round((v * 0.95 + 0.05) * 100) / 100
	if new ~= light then light = new system.brightness(light) end
	if done then system.brightness(light, true) end
	screen.text(string.format("%d %%", math.round(light * 100)), X + WIDTH / 2, 180, C.ink, "large", "center")
	screen.text("After 3 minutes without a touch the screen", X, 262, C.soft, "small")
	screen.text("turns dark by itself. A touch wakes it up.", X, 288, C.soft, "small")
	if ui.button("Dark now", X, 334, 170, 60, { color = C.ink }) then system.rest() end
end

function pages.clock()
	local t = system.clock()
	heading("Clock", if t then os.date("!%A, %d %B %Y", t) else "The clock is not set yet. It sets itself with Wi-Fi.")
	screen.text(if t then os.date("!%H:%M:%S", t) else "--:--", X, 104, C.ink, "huge")
	local y = 222
	screen.rect(X, y, WIDTH, 78, C.card, 14)
	screen.text("Time zone", X + 20, y + 24, C.ink, "normal")
	local right = X + WIDTH
	local change = 0
	if ui.button("-", right - 250, y + 12, 60, 54, { color = C.line, text = C.ink, size = "normal" }) then change = -30 end
	if ui.button("+", right - 72, y + 12, 60, 54, { color = C.line, text = C.ink, size = "normal" }) then change = 30 end
	local a = math.abs(zone)
	screen.text(string.format("%s%d%s", if zone < 0 then "-" else "+", a // 60, if a % 60 > 0 then string.format(":%02d", a % 60) else ""), right - 131, y + 24, C.ink, "normal", "center")
	y += 90
	screen.rect(X, y, WIDTH, 78, C.card, 14)
	screen.text("European summer time", X + 20, y + 24, C.ink, "normal")
	local flip = ui.switch(summer, right - 84, y + 21)
	if change ~= 0 or flip then
		system.zone(math.clamp(zone + change, -720, 840), if flip then not summer else summer)
		zone, summer = system.zone()
	end
end

local info = nil
function pages.about()
	info = info or system.info()
	heading("Aordos 2.0", "Made by Arda. Runs on an Arduino GIGA.")
	local function line(i, name, value)
		local y = 112 + (i - 1) * 56
		screen.rect(X, y, WIDTH, 48, C.card, 12)
		screen.text(name, X + 18, y + 11, C.soft, "small")
		screen.text(value, X + WIDTH - 18, y + 11, C.ink, "small", "right")
	end
	local function mb(b) return string.format("%.1f MB", b / 1048576) end
	line(1, "Program", string.format("%s of %s", mb(info.programSize), mb(info.programSpace)))
	line(2, "Built-in chip", string.format("%s of %s", mb(info.chipUsed), mb(info.chipSpace)))
	line(3, "Internet", if net.cable then "through the USB cable" elseif net.online then "Wi-Fi" else "none")
	line(4, "Claude", if net.key then "the key is stored" else "no key yet")
	if ui.button("Memory in detail", X, 344, 260, 60) then system.open("system") end
end

function app.update(dt)
	local t = os.clock()
	if t < nextLook then return end
	nextLook = t + 0.4
	net = web.state()
	if page == "wifi" then
		networks = web.networks()
		if not net.scanning and net.wifi ~= "joining" and t - lastScan > 12 then lastScan = t web.scan() end
	end
end
function app.input(e) ui.input(e) end
function app.draw()
	ui.begin()
	screen.clear(C.paper)
	screen.rect(0, 0, SIDE, screen.height, C.panel)
	for i, p in PAGES do
		local y = 16 + (i - 1) * 66
		local tapped, pressed = ui.touch(0, y, SIDE, 66)
		if tapped then page = p[2] info = nil nextLook = 0 end
		local on = page == p[2]
		if on or pressed then screen.rect(12, y, SIDE - 24, 56, if on then C.blue else C.ink, 14) end
		screen.text(p[1], 32, y + 13, if on then C.paper else C.dim, "normal")
	end
	pages[page]()
	ui.finish()
end
function app.start(argument) if pages[argument or ""] then page = argument end end

return app
