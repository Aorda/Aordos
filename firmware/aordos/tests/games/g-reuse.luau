--@game
--@name Test: a part that goes while it is being told of
--@hidden
--@expect told of the wrong part: 0
--@keeps-running
-- A plank lands on seven others at once. The first event removes it and makes a new part far away. The other events were
-- meant for the plank, and must not reach the new part
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
local function part(name, size, pos, anchored)
	local p = Instance.new("Part")
	p.Name, p.Size, p.Position, p.Anchored, p.Parent = name, size, pos, anchored, workspace
	return p
end
for i = -3, 3 do part("floor" .. i, Vector3.new(1, 1, 8), Vector3.new(30 + i, 0, 0), true) end
local plank, wrong, done = part("plank", Vector3.new(6, 1, 2), Vector3.new(30, 4, 0), false), 0, false
plank.Touched:Connect(function()
	if done then return end
	done = true
	plank:Destroy()
	part("far away", Vector3.one, Vector3.new(-500, 300, 0), true).Touched:Connect(function() wrong += 1 end)
end)
task.wait(1)
print(if done then "told of the wrong part: " .. wrong else "the plank touched nothing")
