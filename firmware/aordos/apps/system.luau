--@name System
--@color #2F7D5B
--@part Block 0,0.25,0 4.4,0.5,3.4 #3A4060
--@part Block 0,3.9,0 6.4,7,1 #2F62E8 -7,0,0
--@part Block 0,5.3,0.42 5.8,3.5,0.5 #10142A -7,0,0
--@part Block 0,5.75,0.66 5.3,2,0.1 #6FB7F2 -7,0,0 glow
--@part Block 0,4.6,0.74 5.3,0.9,0.1 #4CB86A -7,0,0 glow
--@part Ball 1.5,6,0.68 0.8,0.8,0.12 #FFD45C -7,0,0 glow
--@part Block -1.2,5.2,0.78 0.8,0.9,0.1 #F5EFE1 -7,0,0 glow
--@part Block -2.25,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block -0.75,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0.75,2.95,0.85 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 2.25,2.95,0.85 1.1,0.62,0.3 #FF8A3C -7,0,0
--@part Block -2.25,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block -0.75,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0.75,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 2.25,2.05,0.96 1.1,0.62,0.3 #F5EFE1 -7,0,0
--@part Block 0,1.15,1.07 3.6,0.6,0.3 #F5EFE1 -7,0,0
-- Shows how much memory, storage and time Aordos uses.

local app = {}

local PAPER = Color3.fromHex("#F5EFE1")
local INK = Color3.fromHex("#141828")
local SOFT = Color3.fromHex("#6E6A5E")
local TRACK = Color3.fromHex("#DDD5C1")
local GREEN = Color3.fromHex("#2F7D5B")

local info = system.info()

function app.start()
	task.spawn(function()
		while true do
			info = system.info()
			task.wait(0.5)
		end
	end)
end

local function kb(bytes)
	if bytes < 1024 * 1024 then return string.format("%d KB", bytes // 1024) end
	return string.format("%.1f MB", bytes / 1024 / 1024)
end

local function bar(y, label, used, total)
	screen.text(label, 40, y, INK)
	screen.text(`{kb(used)} of {kb(total)}`, 760, y, SOFT, "normal", "right")
	screen.rect(40, y + 38, 720, 14, TRACK, 7)
	screen.rect(40, y + 38, math.max(14, 720 * used / total), 14, GREEN, 7)
end

function app.draw()
	screen.clear(PAPER)
	bar(24, "Program storage", info.programSize, info.programSpace)
	bar(104, "Slow memory", info.slowMemory, info.slowMemoryTotal)
	bar(184, "This app", info.appMemory, info.appMemoryLimit)

	screen.text("Fast memory free", 40, 272, INK)
	screen.text(kb(info.fastMemoryFree), 760, 272, SOFT, "normal", "right")
	screen.text("Pictures per second", 40, 312, INK)
	screen.text(string.format("%.0f", info.fps), 760, 312, SOFT, "normal", "right")
	screen.text("Running for", 40, 352, INK)
	local s = info.uptime // 1
	screen.text(string.format("%d:%02d:%02d", s // 3600, s // 60 % 60, s % 60), 760, 352, SOFT, "normal", "right")
end

return app
