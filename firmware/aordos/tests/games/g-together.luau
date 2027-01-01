--@game
--@name Test: a game and its objects share the memory
--@hidden
--@expect together: ok
--@keeps-running
-- What scripts hold, the engine cannot have. Full memory must be an error that the script can handle, and never the end of the game
local folder = Instance.new("Folder")
folder.Parent = workspace
local number, long = 0, string.rep("x", 20000)
local function fill()
	local filled = 300
	for i = 1, 300 do
		local value = Instance.new("StringValue")
		number += 1
		if not pcall(function() value.Value = long .. number end) then filled = i - 1 break end
		value.Parent = folder
	end
	folder:ClearAllChildren()
	return filled
end

local own = {}
for i = 1, 40 do own[i] = long .. i end
local first = fill()
own = nil
for i = 1, 60 do task.wait() end
local second = fill()
print(first > 100 and second > first + 10 and second < 300 and "together: ok" or "together: wrong", first, second)
