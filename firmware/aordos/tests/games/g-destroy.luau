--@game
--@name Test: destroys everything in an event
--@hidden
--@expect all gone
--@keeps-running
local f = Instance.new("Folder", workspace)
f.ChildAdded:Connect(function(c) f:Destroy() c:Destroy() f = nil task.wait(0.2) local character = game.Players.LocalPlayer.Character workspace:ClearAllChildren() character:Destroy() print("all gone") end)
Instance.new("Part", f)
