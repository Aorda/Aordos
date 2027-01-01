--@game
--@name Test: parts that look alike
--@hidden
--@expect alike: 0 wrong
--@keeps-running
-- Parts share what they have in common. Nobody may notice that from a script
local floor = Instance.new("Part")   -- for the player
floor.Anchored, floor.Size, floor.Parent = true, Vector3.new(100, 1, 100), workspace
local wrong = 0
local function check(what, ok)
	if not ok then
		wrong += 1
		print("WRONG: " .. what)
	end
end
local function near(a, b) return (a - b).Magnitude < 0.01 end

local parts = {}
for i = 1, 100 do
	local p = Instance.new("Part")
	p.Anchored, p.Size, p.BrickColor, p.Name = true, Vector3.new(2, 2, 2), BrickColor.new("Bright red"), "Brick"
	p.Position = Vector3.new(i * 3, 50, 0)
	if i % 2 == 0 then p.Parent = workspace end
	parts[i] = p
end
local function others(f)
	for i, p in parts do if i ~= 50 and i ~= 51 and not f(p) then return false end end
	return true
end
for _, i in { 50, 51 } do   -- one in the world, one outside
	parts[i].Size, parts[i].Color, parts[i].Transparency, parts[i].CanCollide, parts[i].Name = Vector3.new(1, 5, 1), Color3.new(0, 1, 0), 0.5, false, "Other"
	parts[i].TopSurface, parts[i].Shape, parts[i].Material = Enum.SurfaceType.Studs, Enum.PartType.Cylinder, Enum.Material.Neon
	check("one changes " .. i, parts[i].Size == Vector3.new(1, 5, 1) and parts[i].Color == Color3.new(0, 1, 0) and not parts[i].CanCollide and parts[i].Shape == Enum.PartType.Cylinder and parts[i].Name == "Other")
end
check("and the others do not", others(function(p)
	return p.Size == Vector3.new(2, 2, 2) and p.BrickColor.Name == "Bright red" and p.Transparency == 0 and p.CanCollide and p.Name == "Brick"
		and p.TopSurface ~= Enum.SurfaceType.Studs and p.Shape == Enum.PartType.Block and p.Material == Enum.Material.Plastic
end))
parts[50].Size = Vector3.zero
check("no part is thinner than 0.05", near(parts[50].Size, Vector3.one * 0.05))

-- Copies
local copy = parts[1]:Clone()
check("a copy looks the same", copy.Size == parts[1].Size and copy.Color == parts[1].Color and copy.Anchored)
copy.Size, copy.Anchored = Vector3.new(7, 7, 7), false
check("changing it changes only it", parts[1].Size == Vector3.new(2, 2, 2) and parts[1].Anchored and others(function(p) return p.Anchored end))
parts[1].Reflectance, parts[1].CastShadow = 0.4, false
check("copies have everything", math.abs(parts[1]:Clone().Reflectance - 0.4) < 1e-6 and not parts[1]:Clone().CastShadow)
parts[1].Parent = workspace
parts[1].Parent = nil
check("leaving the world changes nothing", math.abs(parts[1].Reflectance - 0.4) < 1e-6 and not parts[1].CastShadow and parts[1].Size == Vector3.new(2, 2, 2))
check("a SpawnLocation is large", Instance.new("SpawnLocation").Size == Vector3.new(12, 1, 12) and Instance.new("Part").Size == Vector3.new(4, 1, 2))

-- Turned parts
local turned = CFrame.new(5, 60, 5) * CFrame.Angles(0.3, 0.7, 0.2)
parts[2].CFrame, parts[3].CFrame = turned, turned
check("turned, exactly", parts[2].CFrame == turned and parts[3].CFrame == turned)
parts[3].Parent, parts[2].Parent = workspace, nil
check("also after moving in and out", parts[2].CFrame == turned and parts[3].CFrame == turned)
parts[2].CFrame *= CFrame.Angles(1, 0, 0)
check("only one turns", parts[3].CFrame == turned and parts[2].CFrame ~= turned)

-- A speed from before it came into the world
copy.CanCollide, copy.Position = false, Vector3.new(0, 400, 0)
copy.Velocity = Vector3.new(30, 0, 0)
check("a speed is remembered", copy.Velocity == Vector3.new(30, 0, 0) and parts[1].Velocity == Vector3.zero)
copy.Parent = workspace
task.wait(0.3)
check("and it flies", copy.Position.X > 5 and copy.Position.Y < 400)
copy:Destroy()

-- Joints
local function weld(class, c0, c1)
	local a, b = Instance.new("Part"), Instance.new("Part")
	a.Anchored, a.Position, a.Parent, b.Parent = true, Vector3.new(0, 70, 30), workspace, workspace
	local w = Instance.new(class)
	w.C0, w.C1, w.Part0, w.Part1 = c0, c1, a, b
	w.Parent = a
	task.wait()
	return a, b, w
end
local a, b, w = weld("Weld", CFrame.new(0, 5, 0), CFrame.new(0, 0, 2))
check("a weld", near(b.Position, Vector3.new(0, 75, 28)) and w.C0 == CFrame.new(0, 5, 0) and w.C1 == CFrame.new(0, 0, 2))
w.C0 = CFrame.new(3, 0, 0)
task.wait()
check("C0 changes while the game runs", near(b.Position, Vector3.new(3, 70, 28)))
a.Position += Vector3.new(0, 10, 0)
task.wait()
check("what hangs on an anchored part goes along", near(b.Position, Vector3.new(3, 80, 28)))
local w2 = w:Clone()
check("a copied weld", w2.C0 == w.C0 and w2.C1 == w.C1 and w2.Part0 == a and w2.Part1 == b)
w.Enabled = false
task.wait(0.2)
check("Enabled = false lets go", b.Position.Y < 79.9)
a, b, w = weld("Motor6D", CFrame.identity, CFrame.identity)
w.Transform = CFrame.new(0, 4, 0)
task.wait()
check("a motor", near(b.Position, a.Position + Vector3.new(0, 4, 0)))
w.Transform, w.MaxVelocity, w.DesiredAngle = CFrame.identity, 0.1, 1
task.wait(1)
check("a motor turns by itself", math.abs(w.CurrentAngle - 1) < 1e-3 and math.abs((a.CFrame:ToObjectSpace(b.CFrame)).RightVector.Y - math.sin(1)) < 0.01)
local free, held = Instance.new("Part"), Instance.new("Part")   -- two loose ones that fall together
free.Position, held.CFrame = Vector3.new(60, 300, 60), CFrame.new(62, 303, 60) * CFrame.Angles(0, 1, 0)
free.Parent, held.Parent = workspace, workspace
local c = Instance.new("WeldConstraint")
c.Part0, c.Part1, c.Parent = free, held, free
local before = free.CFrame:ToObjectSpace(held.CFrame)
task.wait(0.4)
local now = free.CFrame:ToObjectSpace(held.CFrame)
check("a WeldConstraint keeps them as they were", free.Position.Y < 299 and near(before.Position, now.Position) and near(before.RightVector, now.RightVector))

-- A sword turns in the hand
local player = game.Players.LocalPlayer
local character = player.Character or player.CharacterAdded:Wait()
local tool, handle = Instance.new("Tool"), Instance.new("Part")
handle.Name, handle.Parent, tool.Parent = "Handle", tool, character
task.wait(0.1)
local arm = character["Right Arm"]
local function grip() return arm.CFrame:ToObjectSpace(handle.CFrame) end
local first = grip()
tool.GripForward, tool.GripRight, tool.GripUp = Vector3.new(0, 0, -1), Vector3.new(0, 1, 0), Vector3.new(-1, 0, 0)
task.wait(0.1)
check("a sword turns in the hand", not near(first.RightVector, grip().RightVector) and near(first.Position, grip().Position))
tool.Grip = CFrame.new(0, 0, 3)
task.wait(0.1)
check("and moves", not near(first.Position, grip().Position))

print("alike: " .. wrong .. " wrong")
