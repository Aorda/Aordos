--@game
--@name Classics
--@hidden
--@expect 0 failed
--@keeps-running
-- Checks what the levels from the first years of Roblox need: old names, tools, explosions, bricks held by their studs.
local good, bad = 0, 0
local function check(name, value)
	if value then good += 1 else
		bad += 1
		print("FAILED: " .. name)
	end
end

-- Something to stand on, or the player falls out of the world while the checks run
local start = Instance.new("Part")
start.Anchored, start.Size, start.Position, start.Parent = true, Vector3.new(40, 2, 40), Vector3.new(0, 4, 0), workspace

-- What leaderboards from the first years do
local arrived = nil
game.Players.ChildAdded:connect(function(p) arrived = p.Character ~= nil end)

-- Old names
local model = Instance.new("Model", workspace)
model.Name = "Old"
local p = Instance.new("Part")
p.Parent = model
p.Anchored = true
p.brickColor = BrickColor.new("Bright red")
check("lower-case names", model:findFirstChild("Part") == p and #model:children() == 1 and p.className == "Part" and p:isA("BasePart") and game:service("Workspace") == workspace)
check("BrickColor", p.BrickColor.Name == "Bright red" and p.BrickColor.Number == 21 and p.BrickColor == BrickColor.new(21) and p.Color == Color3.fromRGB(196, 40, 28))
p.Color = Color3.fromRGB(14, 106, 170)
check("BrickColor follows Color", p.BrickColor.Name == "Bright blue")
p:remove()
check("remove", p.Parent == nil and #model:GetChildren() == 0)
p.Parent = model
check("and back, unlike Destroy", p.Parent == model)
workspace.Old:remove()
local second = Instance.new("Model", workspace)
second.Name = "Old"
check("workspace.Name is looked up every time", workspace.Old == second)
second:Destroy()
local sound = Instance.new("Sound", workspace)
sound.Volume = 0.3
check("classes without effect remember", sound.Volume == 0.3 and sound:Play() == nil and sound.SoundId == nil)
sound:Destroy()
local ray = Ray.new(Vector3.new(500, 10, 0), Vector3.new(0, -50, 0))
local floor = Instance.new("Part")
floor.Anchored, floor.Size, floor.Position, floor.TopSurface, floor.Parent = true, Vector3.new(80, 2, 80), Vector3.new(500, -1, 0), "Studs", workspace
local hit, at = workspace:FindPartOnRay(ray)
check("FindPartOnRay", hit == floor and math.abs(at.Y) < 0.001)

-- Bricks that hold on to each other
local wall = Instance.new("Model", workspace)
local bricks = {}
for i = 1, 6 do
	local b = Instance.new("Part")
	b.Size, b.Position = Vector3.new(4, 1.2, 2), Vector3.new(500 + (i % 2) * 2, i * 1.2 - 0.6, 0)
	b.TopSurface, b.BottomSurface, b.Parent = Enum.SurfaceType.Studs, Enum.SurfaceType.Inlet, wall
	bricks[i] = b
end
wall:MakeJoints()
check("studs hold", bricks[6].AssemblyRootPart == floor)
bricks[3]:BreakJoints()
check("BreakJoints lets go of one", bricks[3].AssemblyRootPart == bricks[3] and bricks[6].AssemblyRootPart ~= floor and bricks[6].AssemblyRootPart == bricks[4].AssemblyRootPart)
local smooth = Instance.new("Part")
smooth.Size, smooth.Position, smooth.Parent = Vector3.new(4, 1.2, 2), Vector3.new(520, 0.6, 0), workspace
smooth:MakeJoints()
check("smooth sides do not", smooth.AssemblyRootPart == smooth)

-- Who sleeps stays asleep when something only changes its colour, even if it is as large as the sky
local sleeper = Instance.new("Part", workspace)
sleeper.Size, sleeper.Position = Vector3.new(2, 2, 2), Vector3.new(530, 1, 0)
local sky = Instance.new("Part")
sky.Anchored, sky.CanCollide, sky.Transparency, sky.Size, sky.Position, sky.Parent = true, false, 0.5, Vector3.new(300, 300, 300), Vector3.new(530, 0, 0), workspace
task.wait(1.2)
local still = sleeper.Position
sky.Color = Color3.new(1, 1, 0)
task.wait(0.1)
check("a colour moves nothing", sleeper.AssemblyLinearVelocity == Vector3.zero and sleeper.Position == still)
sleeper:Destroy()
sky:Destroy()

-- Explosions
local seen, far = {}, 0
local boom = Instance.new("Explosion")
boom.Position, boom.BlastRadius = Vector3.new(501, 1, 4), 6
boom.Hit:Connect(function(part, distance) seen[part] = true far = math.max(far, distance) end)
boom.Parent = workspace
task.wait(0.15)
check("Explosion.Hit", seen[bricks[1]] and seen[floor] and not seen[smooth])
check("everything flies", bricks[1].AssemblyLinearVelocity.Magnitude > 5 and bricks[1].AssemblyRootPart == bricks[1])
check("it goes away by itself", boom.Parent == nil)
check("anchored parts stay", floor.Position == Vector3.new(500, -1, 0))

-- What pushes parts
local rocket = Instance.new("Part")
rocket.Size, rocket.Position = Vector3.new(1, 1, 3), Vector3.new(520, 20, 10)
local push = Instance.new("BodyVelocity", rocket)
push.maxForce, push.velocity = Vector3.new(1e6, 1e6, 1e6), Vector3.new(0, 0, 40)
rocket.Parent = workspace
task.wait(0.5)
check("BodyVelocity", math.abs(rocket.Position.Y - 20) < 0.5 and math.abs(rocket.Velocity.Z - 40) < 1)
push:Destroy()
task.wait(0.3)
check("without it, it falls", rocket.Position.Y < 19.5)

-- Tools
check("Players.ChildAdded comes, and the character is there", arrived == true)
local player = game.Players.LocalPlayer
local character = player.Character or player.CharacterAdded:Wait()
local human = character:WaitForChild("Humanoid")
local log = {}
local tool = Instance.new("Tool")
tool.Name = "Stick"
local handle = Instance.new("Part")
handle.Name, handle.Size, handle.Parent = "Handle", Vector3.new(1, 1, 4), tool
for _, name in { "Equipped", "Unequipped", "Activated" } do tool[name]:Connect(function() table.insert(log, name) end) end
tool.Parent = player.Backpack
human:EquipTool(tool)
task.wait(0.1)
check("EquipTool", tool.Parent == character and (handle.Position - character["Right Arm"].Position).Magnitude < 2.5 and handle.AssemblyRootPart == character.Torso.AssemblyRootPart)
tool:Activate()
local anim = Instance.new("StringValue")
anim.Name, anim.Value, anim.Parent = "toolanim", "Slash", tool
task.wait(0.1)
check("toolanim is used up", anim.Parent == nil)
human:UnequipTools()
task.wait(0.1)
check("UnequipTools", tool.Parent == player.Backpack and table.concat(log, " ") == "Equipped Activated Unequipped")
check("GetMouse", player:GetMouse() ~= nil and typeof(player:GetMouse().Hit) == "CFrame")

-- Jet boots: BodyVelocity lifts the player's own body
local root = character.HumanoidRootPart
root.CFrame = CFrame.new(475, 4, 30)
task.wait(0.5)
local ground = root.Position.Y
local thrust = Instance.new("BodyVelocity")
thrust.maxForce, thrust.velocity, thrust.Parent = Vector3.new(0, 4000, 0), Vector3.new(0, 12, 0), character.Torso
task.wait(0.6)
check("BodyVelocity lifts a character", root.Position.Y > ground + 3)
thrust:Destroy()
-- A fast ball turns around within one step, and has touched all the same
local target = Instance.new("Part")
target.Anchored, target.Size, target.Position, target.Parent = true, Vector3.new(1, 12, 12), Vector3.new(640, 30, 0), workspace
local ball = Instance.new("Part")
ball.Shape, ball.Size, ball.Position, ball.Velocity, ball.Elasticity = Enum.PartType.Ball, Vector3.new(2, 2, 2), Vector3.new(610, 31, 0), Vector3.new(200, 0, 0), 1
local bounced = false
ball.Touched:Connect(function(p) if p == target then bounced = true end end)
ball.Parent = workspace
task.wait(0.4)
check("Touched for something fast", bounced and ball.Velocity.X < 0)
ball:Destroy()
target:Destroy()

-- Somebody else's body, copied
local other = Instance.new("Model")
other.Name = "Other"
for name, at in { Torso = Vector3.new(0, 3, 0), Head = Vector3.new(0, 4.5, 0) } do
	local q = Instance.new("Part")
	q.Name, q.Size, q.Position, q.Parent = name, if name == "Torso" then Vector3.new(2, 2, 1) else Vector3.one, at, other
end
local neck = Instance.new("Motor6D")
neck.Name, neck.Part0, neck.Part1, neck.C0, neck.Parent = "Neck", other.Torso, other.Head, CFrame.new(0, 1.5, 0), other.Torso
Instance.new("Humanoid", other)
local copy = other:clone()
copy.Parent = workspace
copy:MoveTo(Vector3.new(490, 3, 20))
local shielded = other:clone()
shielded.Parent = workspace
shielded:MoveTo(Vector3.new(490, 3, 24))
Instance.new("ForceField", shielded)
task.wait(0.3)
check("a copied body stands", copy.Humanoid.Health == 100 and copy.Torso.Position.Y > 0.5)
local marked = false
copy.Humanoid.Died:Connect(function() marked = copy.Humanoid:FindFirstChild("creator") ~= nil end)
local bomb = Instance.new("Explosion")
bomb.Position = Vector3.new(490, 2, 22)
bomb.Hit:Connect(function(part)
	local h = part.Parent:FindFirstChild("Humanoid")
	if h and not h:FindFirstChild("creator") then
		local tag = Instance.new("ObjectValue")
		tag.Name, tag.Parent = "creator", h
	end
end)
bomb.Parent = workspace
task.wait(0.3)
check("explosions kill, and scripts know it first", copy.Humanoid.Health == 0 and marked)
check("a ForceField protects", shielded.Humanoid.Health == 100)

-- Copies of one script share its compiled code, but nothing else
local text = [[
local mine = script.Parent
count = (count or 0) + 1
mine.Name = "ran " .. tostring(script.Name) .. " " .. count
mine.Touched:Connect(function() _G.touches = (_G.touches or 0) + 1 end)
while true do task.wait(0.1) _G.beats = (_G.beats or 0) + 1 end
]]
local holders = {}
for i = 1, 4 do
	local h = Instance.new("Part")
	h.Anchored, h.Position = true, Vector3.new(600 + i * 10, 5, 0)
	local s = Instance.new("Script", h)
	s.Name, s.Source = "S" .. i, text
	h.Parent = workspace
	holders[i] = h
end
task.wait(0.5)
check("scripts that arrive later run, each with its own script and globals", holders[1].Name == "ran S1 1" and holders[2].Name == "ran S2 1" and holders[4].Name == "ran S4 1")
check("and go on", _G.beats >= 8)
for i = 1, 4 do holders[i]:Destroy() end
task.wait(0.15)
local beats = _G.beats
task.wait(0.4)
check("Destroy stops the scripts inside", _G.beats == beats)
local machine = Instance.new("Model", workspace)
local quiet = Instance.new("Script", machine)
quiet.Source = "script.Parent = nil while true do task.wait(0.1) _G.hidden = (_G.hidden or 0) + 1 end"
machine:Destroy()
local hider = Instance.new("Script")
hider.Source = quiet.Source
hider.Parent = workspace
task.wait(0.6)
check("a script that takes only itself out goes on", (_G.hidden or 0) >= 3)

-- References to the wrong kind of object, which would confuse the engine
local right = workspace.CurrentCamera
check("CurrentCamera must be a Camera", not pcall(function() workspace.CurrentCamera = floor end) and workspace.CurrentCamera == right)
check("Part0 must be a part", not pcall(function() Instance.new("Weld").Part0 = workspace end))
check("PrimaryPart must be a part", not pcall(function() Instance.new("Model").PrimaryPart = workspace.CurrentCamera end))
check("EquipTool needs a tool", not pcall(function() human:EquipTool(floor) end))

-- The time of day, as old levels set it
game.Lighting.TimeOfDay = "18:30:00"
check("TimeOfDay", math.abs(game.Lighting.ClockTime - 18.5) < 0.001 and game.Lighting.TimeOfDay == "18:30:00")
game.Lighting:SetMinutesAfterMidnight(600)
check("SetMinutesAfterMidnight", game.Lighting.ClockTime == 10 and game.Lighting:GetMinutesAfterMidnight() == 600)

-- Scripts that come into the world later, and messages
local hint = Instance.new("Hint", workspace)
hint.Text = "Testing"
check("Hint", hint.Text == "Testing")
hint:Destroy()

print(good .. " checks passed, " .. bad .. " failed")
