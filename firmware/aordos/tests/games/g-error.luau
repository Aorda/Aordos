--@game
--@name Test: one broken event, the rest goes on
--@hidden
--@expect still going 20
--@keeps-running
local n = 0
local run = game:GetService("RunService")
run.Heartbeat:Connect(function() if n == 5 then error("broken once") end end)
run.Heartbeat:Connect(function() n += 1 if n == 20 then print("still going", n) end end)
