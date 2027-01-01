--@game
--@name Test: bricks that stay together
--@hidden
--@expect still one piece
--@keeps-running
-- Every part that comes or goes makes the engine work out again what holds together. A rounding error grew each time, until
-- a loose tower of bricks was torn apart and the game hung
local function part(size, cf, anchored, parent)
	local p = Instance.new("Part")
	p.Size, p.CFrame, p.Anchored, p.TopSurface, p.BottomSurface, p.Parent = size, cf, anchored, "Studs", "Inlet", parent or workspace
	return p
end
part(Vector3.new(60, 2, 60), CFrame.new(40, -1, 40), true).TopSurface = "Smooth"
local tower, bricks = Instance.new("Model", workspace), {}
local start = CFrame.new(40, 4, 40) * CFrame.Angles(0.3, 0.5, 0.2)
for i = 1, 12 do bricks[i] = part(Vector3.new(4, 1.2, 2), start * CFrame.new(i % 2, i * 1.2, 0), false, tower) end
tower:MakeJoints()
for _ = 1, 600 do
	local p = part(Vector3.one, CFrame.new(0, 300, 0), true)
	task.wait()
	p:Destroy()
end
local worst = 0
for i, p in bricks do
	local should = CFrame.new(i % 2, i * 1.2, 0)
	worst = math.max(worst, (bricks[1].CFrame:ToObjectSpace(p.CFrame).Position - CFrame.new(1, 1.2, 0):ToObjectSpace(should).Position).Magnitude, math.abs(p.CFrame.UpVector.Magnitude - 1))
end
print(if worst < 0.02 and bricks[1].AssemblyRootPart == bricks[12].AssemblyRootPart then "still one piece" else "torn apart by " .. worst)
