--@game
--@name Self test
--@hidden
--@expect 0 failed
--@keeps-running
-- Checks that the engine behaves like Roblox. Every line here should also hold in Roblox Studio,
-- except those about what Aordos does not support.
local good, bad = 0, 0
local function check(name, value)
	if value then good += 1 else
		bad += 1
		print("FAILED: " .. name)
	end
end
local function near(a, b) return math.abs(a - b) < 0.001 end
local function nearV(a, b) return (a - b).Magnitude < 0.001 end
local function fails(text, f, ...)
	local ok, message = pcall(f, ...)
	check("error: " .. text, not ok and string.find(tostring(message), text, 1, true) ~= nil)
	if ok or not string.find(tostring(message), text, 1, true) then print("   got: " .. tostring(message)) end
end

-- Types
check("typeof", typeof(Vector3.new()) == "Vector3" and typeof(CFrame.new()) == "CFrame" and typeof(Color3.new()) == "Color3" and typeof(workspace) == "Instance" and typeof(Enum.KeyCode.W) == "EnumItem" and typeof(workspace.Changed) == "RBXScriptSignal" and typeof(Vector2.new()) == "Vector2")
check("vector math", Vector3.new(1, 2, 3) + Vector3.new(1, 1, 1) * 2 == Vector3.new(3, 4, 5) and Vector3.new(3, 4, 0).Magnitude == 5 and nearV(Vector3.new(0, 5, 0).Unit, Vector3.yAxis))
check("cross and dot", Vector3.xAxis:Cross(Vector3.yAxis) == Vector3.zAxis and Vector3.new(1, 2, 3):Dot(Vector3.new(4, 5, 6)) == 32)
check("vector text", tostring(Vector3.new(1, 2.5, -3)) == "1, 2.5, -3")
local turned = CFrame.Angles(0, math.rad(90), 0)
check("CFrame turn", nearV(turned.LookVector, Vector3.new(-1, 0, 0)) and nearV(turned * Vector3.new(0, 0, -2), Vector3.new(-2, 0, 0)))
local cf = CFrame.new(1, 2, 3) * CFrame.Angles(0.3, -0.7, 1.1)
check("CFrame inverse", nearV((cf * cf:Inverse()).Position, Vector3.zero) and nearV(cf:PointToObjectSpace(cf:PointToWorldSpace(Vector3.new(4, 5, 6))), Vector3.new(4, 5, 6)))
local rx, ry, rz = cf:ToEulerAnglesXYZ()
check("CFrame angles", near(rx, 0.3) and near(ry, -0.7) and near(rz, 1.1))
check("lookAt", nearV(CFrame.lookAt(Vector3.new(0, 5, 0), Vector3.new(10, 5, 0)).LookVector, Vector3.xAxis))
check("lerp", nearV(CFrame.new():Lerp(CFrame.new(10, 0, 0), 0.5).Position, Vector3.new(5, 0, 0)))
check("Color3", Color3.fromRGB(255, 0, 0) == Color3.new(1, 0, 0) and Color3.fromHex("#00ff00"):ToHex() == "00ff00" and near(select(1, Color3.fromRGB(0, 0, 255):ToHSV()), 2 / 3))
check("Enum", Enum.KeyCode.Space.Value == 32 and Enum.Material.Wood.Name == "Wood" and tostring(Enum.PartType.Ball) == "Enum.PartType.Ball" and Enum.KeyCode.W == Enum.KeyCode.W)
local random, same = Random.new(5), Random.new(5)
check("Random", random:NextInteger(1, 1000) == same:NextInteger(1, 1000) and random:NextNumber() < 1)

-- Objects
local folder = Instance.new("Folder")
folder.Name = "Test"
folder.Parent = workspace
local a, b = Instance.new("Part"), Instance.new("Part", folder)
check("defaults", a.Name == "Part" and a.ClassName == "Part" and a.Size == Vector3.new(4, 1, 2) and a.Parent == nil and a.CanCollide and not a.Anchored)
a.Name = "A"
a.Anchored = true
a.Parent = folder
check("identity", folder.A == a and folder:FindFirstChild("A") == a and a.Parent == folder and ({ [a] = 1 })[folder.A] == 1)
check("IsA", a:IsA("BasePart") and a:IsA("Instance") and not a:IsA("Model") and Instance.new("SpawnLocation"):IsA("Part"))
check("tree", #folder:GetChildren() == 2 and a:IsDescendantOf(workspace) and folder:IsAncestorOf(b) and a:GetFullName() == "Workspace.Test.A" and a:FindFirstAncestor("Test") == folder)
a.CFrame = CFrame.new(5, 6, 7) * CFrame.Angles(0, math.rad(45), 0)
check("position", nearV(a.Position, Vector3.new(5, 6, 7)) and near(a.Orientation.Y, 45))
a.Position = Vector3.new(1, 1, 1)
check("moving keeps rotation", near(a.Orientation.Y, 45) and a.CFrame.Position == Vector3.one)
a.Shape = "Ball"
check("enum from text", a.Shape == Enum.PartType.Ball)
a:SetAttribute("Speed", 12)
a:SetAttribute("Label", "hi")
local copy = a:Clone()
check("clone", copy ~= a and copy.Parent == nil and copy.Name == "A" and copy.Position == a.Position and copy.Shape == Enum.PartType.Ball and copy:GetAttribute("Speed") == 12 and copy:GetAttribute("Label") == "hi")
local model = Instance.new("Model")
local m1, m2 = Instance.new("Part", model), Instance.new("Part", model)
model.PrimaryPart = m1
m1.Position, m2.Position = Vector3.new(0, 0, 0), Vector3.new(0, 3, 0)
local twin = model:Clone()
check("clone keeps links inside", twin.PrimaryPart ~= m1 and twin.PrimaryPart == twin:GetChildren()[1])
model:PivotTo(CFrame.new(10, 0, 0))
check("PivotTo", nearV(m2.Position, Vector3.new(10, 3, 0)) and nearV(m1.Position, Vector3.new(10, 0, 0)))
b:Destroy()
check("Destroy", b.Parent == nil and #folder:GetChildren() == 1 and b.Name == "Part")

-- Mistakes give clear messages
fails("Colour is not a valid member of Part", function() a.Colour = 1 end)
fails("Nope is not a valid member of Folder \"Workspace.Test\"", function() return (folder :: any).Nope end)
fails("Vector3 expected, got number", function() (a :: any).Size = 5 end)
fails("does not support the class \"ViewportFrame\"", Instance.new, "ViewportFrame")
fails("Unable to create an Instance of type \"Workspace\"", Instance.new, "Workspace")
fails("locked", function() b.Parent = workspace end)
fails("ancestor", function() workspace.Test.Parent = a end)
fails("can only be read", function() (a :: any).ClassName = "x" end)
fails("is not a valid member of \"Enum.KeyCode\"", function() return (Enum.KeyCode :: any).Banana end)

-- Events
local log = {}
folder.ChildAdded:Connect(function(child) table.insert(log, "added " .. child.Name) end)
a:GetPropertyChangedSignal("Size"):Connect(function() table.insert(log, "size " .. a.Size.X) end)
a.Changed:Connect(function(property) if property == "Transparency" then table.insert(log, "changed " .. property) end end)
local count = Instance.new("IntValue")
count.Changed:Connect(function(value) table.insert(log, "value " .. value) end)
local off = folder.ChildAdded:Connect(function() table.insert(log, "WRONG") end)
off:Disconnect()
check("Disconnect", off.Connected == false)
folder.ChildAdded:Once(function() table.insert(log, "once") end)
Instance.new("Folder", folder)
a.Size = Vector3.new(8, 1, 1)
a.Transparency = 0.5
count.Value = 7
check("events are deferred", #log == 0)
Instance.new("Folder", folder).Name = "Second"
task.wait()
check("events", table.concat(log, ",") == "added Folder,once,size 8,changed Transparency,value 7,added Second")
if table.concat(log, ",") ~= "added Folder,once,size 8,changed Transparency,value 7,added Second" then print(table.concat(log, ",")) end

-- task
local order = {}
task.spawn(function() table.insert(order, 1) task.wait(0.1) table.insert(order, 4) end)
task.defer(function() table.insert(order, 3) end)
table.insert(order, 2)
local cancelled = task.delay(0.05, function() table.insert(order, 99) end)
task.cancel(cancelled)
local waited = task.wait(0.2)
check("task order", table.concat(order, "") == "1234")
check("task.wait time", waited >= 0.2 and waited < 0.3)
task.delay(0.1, function() Instance.new("Folder", folder).Name = "Late" end)
check("WaitForChild", folder:WaitForChild("Late", 2) ~= nil)
check("WaitForChild timeout", folder:WaitForChild("Never", 0.1) == nil)
local event = Instance.new("BindableEvent")
task.delay(0.05, function() event:Fire(1, "two", folder) end)
local e1, e2, e3 = event.Event:Wait()
check("Event:Wait", e1 == 1 and e2 == "two" and e3 == folder)
local survived = false
task.spawn(function() error("this error is part of the test") end)
survived = true
check("an error stops only its own thread", survived)

-- Tween
local tweened = Instance.new("Part")
local tween = game:GetService("TweenService"):Create(tweened, TweenInfo.new(0.2, Enum.EasingStyle.Linear), { Position = Vector3.new(10, 0, 0), Transparency = 1 })
tween:Play()
check("tween ends", tween.Completed:Wait() == Enum.PlaybackState.Completed and nearV(tweened.Position, Vector3.new(10, 0, 0)) and tweened.Transparency == 1)

-- Rays and shapes, with the exact places worked out by hand
local far = Vector3.new(1000, 0, 0)
local function shape(kind, size, angle)
	local p = Instance.new(if kind == "Wedge" then "WedgePart" else "Part")
	if kind ~= "Wedge" then p.Shape = kind end
	p.Anchored = true
	p.Size = size
	p.CFrame = CFrame.new(far) * CFrame.Angles(0, 0, angle or 0)
	p.Parent = workspace
	return p
end
local function hit(from, dir)
	local r = workspace:Raycast(far + from, dir)
	return r and r.Position - far, r and r.Normal, r and r.Instance
end
local p = shape("Block", Vector3.new(4, 2, 6))
local at, normal, what = hit(Vector3.new(0, 10, 0), Vector3.new(0, -20, 0))
check("ray hits box", at and nearV(at, Vector3.new(0, 1, 0)) and nearV(normal, Vector3.yAxis) and what == p)
check("ray misses box", hit(Vector3.new(3, 10, 0), Vector3.new(0, -20, 0)) == nil)
check("ray too short", hit(Vector3.new(0, 10, 0), Vector3.new(0, -8, 0)) == nil)
local params = RaycastParams.new()
params.FilterDescendantsInstances = { p }
check("ray filter", workspace:Raycast(far + Vector3.new(0, 10, 0), Vector3.new(0, -20, 0), params) == nil)
p:Destroy()
p = shape("Ball", Vector3.new(4, 4, 4))
at, normal = hit(Vector3.new(0, 10, 0), Vector3.new(0, -20, 0))
check("ray hits ball", at and nearV(at, Vector3.new(0, 2, 0)) and nearV(normal, Vector3.yAxis))
p:Destroy()
p = shape("Cylinder", Vector3.new(6, 4, 4), math.rad(90))
at, normal = hit(Vector3.new(10, 0, 0), Vector3.new(-20, 0, 0))
check("ray hits standing cylinder", at and nearV(at, Vector3.new(2, 0, 0)) and nearV(normal, Vector3.xAxis))
p:Destroy()
p = shape("Wedge", Vector3.new(4, 4, 4))
at, normal = hit(Vector3.new(0, 10, 1), Vector3.new(0, -20, 0))
check("ray hits slope", at and nearV(at, Vector3.new(0, 1, 1)) and nearV(normal, Vector3.new(0, 1, -1).Unit))
p.CFrame = CFrame.new(far) * CFrame.Angles(0, math.rad(180), 0)
at = hit(Vector3.new(0, 10, 1), Vector3.new(0, -20, 0))
check("ray hits turned slope", at and nearV(at, Vector3.new(0, -1, 1)))
p:Destroy()

-- Walking: a character of its own on a platform far away
local player = game.Players.LocalPlayer
local character = player.Character or player.CharacterAdded:Wait()
local human, root = character:WaitForChild("Humanoid"), character.HumanoidRootPart
local floor = Instance.new("Part")
floor.Anchored = true
floor.Size = Vector3.new(60, 1, 60)
floor.Position = far + Vector3.new(0, -0.5, 0)
floor.Parent = workspace
local function put(x, y, z)
	human:Move(Vector3.zero)
	root.CFrame = CFrame.new(far + Vector3.new(x, y, z))
	task.wait(0.6)
end
put(0, 5, 0)
check("lands on the floor", near(root.Position.Y, 3) and human.FloorMaterial == Enum.Material.Plastic)
if not near(root.Position.Y, 3) then print("   stands at", root.Position.Y) end
human:Move(Vector3.new(1, 0, 0))
task.wait(1)
local way = root.Position.X - far.X
check("walks 16 studs a second", way > 14 and way < 17)
local function bodyTogether()
	local head, leg = character.Head.Position - root.Position, character["Left Leg"].Position - root.Position
	return math.abs(head.Y - 1.6) < 0.3 and math.abs(head.X) < 0.5 and leg.Y < -1 and leg.Magnitude < 3
end
check("the whole body walks along", bodyTogether())
if not bodyTogether() then print("   head at", character.Head.Position - root.Position, "leg at", character["Left Leg"].Position - root.Position) end
local camera = workspace.CurrentCamera
local away = (camera.CFrame.Position - root.Position).Magnitude
check("the camera follows from behind", away > 8 and away < 20)
local seen, inView = camera:WorldToViewportPoint(root.Position)
check("the character is in the picture", inView and seen.Z > 0)
if way <= 14 or way >= 17 then print("   walked", way) end
put(0, 4, 0)
local highest = 0
human.Jump = true
for _ = 1, 30 do task.wait() highest = math.max(highest, root.Position.Y) end
check("jumps about 6 studs", highest > 8.5 and highest < 10)
if highest <= 8.5 or highest >= 10 then print("   jumped to", highest) end
local wall = Instance.new("Part")
wall.Anchored = true
wall.Size = Vector3.new(2, 10, 20)
wall.Position = far + Vector3.new(8, 5, 0)
wall.Parent = workspace
put(0, 4, 0)
human:Move(Vector3.new(1, 0, 0))
task.wait(1.2)
check("stops at a wall", root.Position.X - far.X < 6.2 and root.Position.X - far.X > 5.5)
if root.Position.X - far.X >= 6.2 or root.Position.X - far.X <= 5.5 then print("   at", root.Position.X - far.X) end
wall.CFrame = CFrame.new(far + Vector3.new(9, 5, 0)) * CFrame.Angles(0, math.rad(30), 0)
put(0, 4, 0)
human:Move(Vector3.new(1, 0, 0))
task.wait(1.2)
check("slides along a turned wall", math.abs(root.Position.Z - far.Z) > 3)
wall:Destroy()
local step = Instance.new("Part")
step.Anchored = true
step.Size = Vector3.new(10, 1, 20)
step.Position = far + Vector3.new(10, 0.5, 0)
step.Parent = workspace
put(0, 4, 0)
human:Move(Vector3.new(1, 0, 0))
task.wait(0.7)
check("climbs a step", root.Position.Y > 3.8)
step:Destroy()
local ramp = Instance.new("WedgePart")
ramp.Anchored = true
ramp.Size = Vector3.new(20, 8, 16)
ramp.CFrame = CFrame.new(far + Vector3.new(14, 4, 0)) * CFrame.Angles(0, math.rad(90), 0)
ramp.Parent = workspace
put(0, 4, 0)
human:Move(Vector3.new(1, 0, 0))
task.wait(1.1)
check("walks up a slope", root.Position.Y > 6)
if root.Position.Y <= 6 then print("   at", root.Position - far) end
ramp:Destroy()

-- Touching, dying and coming back
local touched = 0
local trap = Instance.new("Part")
trap.Anchored = true
trap.CanCollide = false
trap.Size = Vector3.new(4, 4, 4)
trap.Position = far + Vector3.new(0, 2, 10)
trap.Touched:Connect(function(part) if part.Parent == character then touched += 1 end end)
trap.Parent = workspace
put(0, 4, 0)
check("not touched yet", touched == 0)
put(0, 4, 10)
check("Touched", touched > 0)
local feet = {}
local pad = Instance.new("SpawnLocation")
pad.Enabled = false
pad.Anchored = true
pad.Size = Vector3.new(8, 1, 8)
pad.Position = far + Vector3.new(-15, 0.5, 0)
pad.Touched:Connect(function(part) feet[part.Name] = true end)
local left = 0
pad.TouchEnded:Connect(function() left += 1 end)
pad.Parent = workspace
put(-15, 6, 0)
check("feet touch what they stand on", feet["Left Leg"] and feet["Right Leg"] and not feet.Head)
check("stands on the pad", near(root.Position.Y, 4))
put(0, 5, 0)
check("TouchEnded", left >= 2)
local box, lid = Instance.new("Part"), Instance.new("Part")
box.Anchored = true
box.Position, lid.Position = far + Vector3.new(0, 20, 0), far + Vector3.new(0, 21, 0)
local weld = Instance.new("WeldConstraint")
weld.Part0, weld.Part1 = box, lid
weld.Parent = box -- before the parts are in the world
lid.Parent, box.Parent = workspace, workspace
task.wait(0.1)
box.CFrame = CFrame.new(far + Vector3.new(5, 20, 0)) * CFrame.Angles(0, 0, math.rad(90))
task.wait(0.1)
check("WeldConstraint", nearV(lid.Position, far + Vector3.new(4, 20, 0)))
if not nearV(lid.Position, far + Vector3.new(4, 20, 0)) then print("   lid at", lid.Position - far) end

-- Loose parts, on the same floor
local function loose(size, x, y, z, className)
	local p = Instance.new(className or "Part")
	p.Size = size
	p.Position = far + Vector3.new(x, y, z)
	p.Parent = workspace
	return p
end
put(-20, 4, -20)
local crate = loose(Vector3.new(2, 2, 2), 0, 6, 0)
local hitFloor = 0
crate.Touched:Connect(function(o) if o == floor then hitFloor += 1 end end)
local still = Instance.new("Part")
still.Anchored = true
still.Position = far + Vector3.new(0, 12, 0)
still.Parent = workspace
task.wait(0.15)
check("loose parts fall", crate.Position.Y < 5.9 and crate.AssemblyLinearVelocity.Y < -10)
task.wait(2)
check("and land on the floor", near(crate.Position.Y, 1) and crate.AssemblyLinearVelocity.Magnitude < 0.01)
if not near(crate.Position.Y, 1) then print("   crate at", crate.Position - far) end
check("anchored parts stay", still.Position == far + Vector3.new(0, 12, 0))
check("a loose part touches the floor", hitFloor >= 1)
crate.AssemblyLinearVelocity = Vector3.new(0, 40, 0)
task.wait(0.2)
check("throwing a part up", crate.Position.Y > 3)
crate:Destroy()
local tower = {}
for i = 1, 4 do tower[i] = loose(Vector3.new(2, 2, 2), 0, i * 2 - 1, 0) end
task.wait(2)
local stands = true
for i, p in tower do if (p.Position - far - Vector3.new(0, i * 2 - 1, 0)).Magnitude > 0.1 then stands = false end end
check("a tower of boxes stands", stands)
if not stands then for i, p in tower do print("   box", i, p.Position - far) end end
tower[1]:Destroy()
task.wait(1)
check("it comes down when the lowest is taken away", math.abs(tower[2].Position.Y - 1) < 0.1 and tower[4].Position.Y < 5.2)
for _, p in tower do p:Destroy() end
local a1, a2 = loose(Vector3.new(4, 1, 1), 0, 6, 0), loose(Vector3.new(1, 1, 1), 2, 7, 0)
local joint = Instance.new("WeldConstraint")
joint.Part0, joint.Part1 = a1, a2
joint.Parent = a1
task.wait(2)
check("joined parts fall as one", nearV(a1.CFrame:PointToObjectSpace(a2.Position), Vector3.new(2, 1, 0)) and a1.Position.Y < 2 and a1.AssemblyRootPart == a2.AssemblyRootPart)
joint:Destroy()
a2.AssemblyLinearVelocity = Vector3.new(30, 20, 0)
task.wait(0.3)
check("and come apart without the joint", (a1.Position - a2.Position).Magnitude > 4)
a1:Destroy() a2:Destroy()
local thin = Instance.new("Part")
thin.Anchored = true
thin.Size = Vector3.new(0.4, 12, 12)
thin.Position = far + Vector3.new(12, 6, 0)
thin.Parent = workspace
local bullet = loose(Vector3.new(0.6, 0.6, 0.6), 0, 5, 0)
bullet.AssemblyLinearVelocity = Vector3.new(300, 0, 0)
task.wait(0.3)
check("fast parts do not fly through thin walls", bullet.Position.X < far.X + 12)
if bullet.Position.X >= far.X + 12 then print("   bullet at", bullet.Position - far) end
thin:Destroy() bullet:Destroy()
crate = loose(Vector3.new(2, 2, 2), 4, 1, 0)
put(0, 4, 0)
human:Move(Vector3.new(1, 0, 0))
task.wait(0.8)
human:Move(Vector3.zero)
check("a character can push a crate", crate.Position.X > far.X + 6)
if crate.Position.X <= far.X + 6 then print("   crate at", crate.Position - far, "character at", root.Position - far) end
crate:Destroy()

-- The bottom of the world
workspace.FallenPartsDestroyHeight = -60
local box2 = Instance.new("Model", workspace)
local low, high = loose(Vector3.new(1, 1, 1), 100, 5, 0), loose(Vector3.new(1, 1, 1), 104, 75, 0)
low.Parent, high.Parent = box2, box2
still.Position = far + Vector3.new(100, -80, 0)
local gone = false
low.AncestryChanged:Connect(function() gone = true end)
task.wait(0.95)
check("parts below FallenPartsDestroyHeight are removed", low.Parent == nil and gone and high.Parent == box2 and box2.Parent == workspace)
task.wait(0.6)
check("and models that are empty now", high.Parent == nil and box2.Parent == nil)
check("but not anchored parts", still.Parent == workspace)
workspace.FallHeightEnabled = false
low = loose(Vector3.new(1, 1, 1), 100, -50, 0)
task.wait(0.6)
check("FallHeightEnabled", low.Parent == workspace and low.Position.Y < -60)
workspace.FallHeightEnabled = true
task.wait(0.1)
check("FallHeightEnabled back on", low.Parent == nil)

-- Falling apart
local died = false
human.Died:Connect(function() died = true end)
game.Players.RespawnTime = 2
put(0, 4, 0)
local neck = character:FindFirstChild("Neck", true)
check("alive: joined", neck and neck.Parent ~= nil and character.Head.AssemblyRootPart == root)
human:TakeDamage(1000)
task.wait(1.6)
local lying, spread = 0, 0
for _, p in character:GetChildren() do
	if p:IsA("BasePart") and p ~= root then
		if p.Position.Y < 1.1 then lying += 1 end
		spread = math.max(spread, (p.Position - character.Torso.Position).Magnitude)
	end
end
check("falls apart: every part lies on the floor", neck.Parent == nil and lying >= 5 and spread > 2)
if lying < 5 or spread <= 2 then for _, p in character:GetChildren() do if p:IsA("BasePart") then print("   " .. p.Name, p.Position - far) end end end
local new = player.CharacterAdded:Wait()
check("dies and comes back", died and human.Health == 0 and new ~= character and new.Humanoid.Health == 100 and character.Parent == nil)
human, root = new.Humanoid, new.HumanoidRootPart
root.CFrame = CFrame.new(far + Vector3.new(0, 4, 0))
task.wait(0.4)
human.BreakJointsOnDeath = false
human.Health = 0
task.wait(0.5)
check("BreakJointsOnDeath = false keeps it together", new.Head.AssemblyRootPart == new.Torso.AssemblyRootPart and new:FindFirstChild("Neck", true) ~= nil)
new = player.CharacterAdded:Wait()
task.wait(0.3)
new:BreakJoints()
task.wait(0.1)
check("BreakJoints kills", new.Humanoid.Health == 0)
new = player.CharacterAdded:Wait()
task.wait(0.3)
new.Head:Destroy()
task.wait(0.1)
check("RequiresNeck: no head, no life", new.Humanoid.Health == 0)

print(good .. " checks passed, " .. bad .. " failed")
