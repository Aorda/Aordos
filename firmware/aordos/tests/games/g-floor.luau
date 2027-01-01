--@game
--@name Test: the floor goes away
--@hidden
--@expect Wood, then Air
--@keeps-running
local source = Instance.new("Model")
local p = Instance.new("Part", source)
p.Anchored, p.Size, p.Position, p.Material = true, Vector3.new(60, 1, 60), Vector3.new(0, 3, 0), Enum.Material.Wood
local floor = source:Clone()
floor.Parent = workspace
p = nil
source:Destroy()
task.wait(2)
local h = game.Players.LocalPlayer.Character.Humanoid
local before = h.FloorMaterial.Name
floor:ClearAllChildren()
print(before .. ", then " .. h.FloorMaterial.Name)
