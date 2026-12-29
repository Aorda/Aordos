--@game
--@name Test: a game that eats all memory
--@hidden
--@expect needs more than its 2 MB
--@keeps-running
local all = {}
game:GetService("RunService").Heartbeat:Connect(function() for i = 1, 2000 do table.insert(all, string.rep("x", 100) .. #all) end end)
