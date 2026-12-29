--@game
--@name Test: endless loop in Heartbeat
--@hidden
--@expect will not be called again
--@keeps-running
local n = 0
game:GetService("RunService").Heartbeat:Connect(function() while true do pcall(function() n += 1 end) end end)
