--@game
--@name Test: too many parts
--@hidden
--@expect There is not enough memory for more objects
--@keeps-running
for i = 1, 100000 do if i % 500 == 0 then task.wait() end local p = Instance.new("Part") p.Anchored = true p.Position = Vector3.new(i % 100, 0, i // 100) p.Parent = workspace end
