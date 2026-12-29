--@name System
--@color #2F7D5B
--@|............
--@|.##########.
--@|.#........#.
--@|.#.##.....#.
--@|.#........#.
--@|.#.#####..#.
--@|.#........#.
--@|.##########.
--@|.....##.....
--@|...######...
--@|............
--@|............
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
