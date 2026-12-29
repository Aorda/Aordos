--@game
--@name Test: events that cause each other
--@hidden
--@expect Too many events that cause each other
--@keeps-running
local v = Instance.new("IntValue")
v.Changed:Connect(function() v.Value += 1 end)
v.Value = 1
