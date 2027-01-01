--@game
--@name Test: whoever acts goes away meanwhile
--@hidden
--@expect still here
--@keeps-running
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
-- Things with the names of joints that are no joints
local function dummy(x)
	local m = Instance.new("Model")
	for i, n in { "Torso", "Head" } do
		local p = Instance.new("Part", m)
		p.Name, p.Position, p.Anchored = n, Vector3.new(x, 50 + i * 2, 30), true
	end
	for _, n in { "Neck", "Right Shoulder", "Left Shoulder", "Right Hip", "Left Hip" } do Instance.new("Folder", m.Torso).Name = n end
	Instance.new("Humanoid", m).RequiresNeck = false
	return m
end
for i = 1, 3 do dummy(i * 10).Parent = workspace end
task.wait(0.3)
-- Somebody who is removed by his own events
for i, event in { "HealthChanged", "Died", "StateChanged" } do
	local m = dummy(i * 10)
	m.Parent = workspace
	local h = m.Humanoid
	h[event]:Connect(function() m:Destroy() end)
	h.MaxHealth, h.Health = 50, 50
	local neck = Instance.new("ObjectValue", workspace)
	neck.Value = h
	h, m = nil, nil
	for _ = 1, 20 do table.create(5000, 0) task.wait() end
	if neck.Value then neck.Value.RequiresNeck = true end
	task.wait(0.1)
	neck:Destroy()
end
-- A tool that goes away while it is taken, and a player who leaves
local p = game.Players.LocalPlayer
local function tool(event, what)
	local t = Instance.new("Tool")
	Instance.new("Part", t).Name = "Handle"
	t[event]:Connect(function() what(t) end)
	t.Parent = p.Backpack
	return t
end
local one, two = tool("Unequipped", function(t) p.Character:FindFirstChildOfClass("Tool"):Destroy() end), tool("Equipped", function(t) t:Destroy() end)
p.Character.Humanoid:EquipTool(one)
task.wait(0.1)
pcall(function() p.Character.Humanoid:EquipTool(two) end)
task.wait(0.2)
pcall(function() p:LoadCharacter() end)
p.CharacterRemoving:Connect(function() p:Destroy() end)
pcall(function() p:LoadCharacter() end)
p = nil
for _ = 1, 30 do table.create(5000, 0) task.wait() end
print("still here")
