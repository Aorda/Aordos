--@game
--@name Test: loose parts
--@hidden
--@expect loose: ok
--@keeps-running
-- Parts that nothing holds come, go, stop and fall without all others being looked at again. And what is joined moves together
local wrong = {}
local function check(name, ok) if not ok then table.insert(wrong, name) end end
local function part(x, y, z, anchored, size)
	local p = Instance.new("Part")
	p.Size, p.Position, p.Anchored, p.Parent = size or Vector3.new(2, 2, 2), Vector3.new(x, y, z), anchored or false, workspace
	return p
end
local function weld(a, b, c0)
	local w = Instance.new("Weld")
	w.Part0, w.Part1, w.C0, w.Parent = a, b, c0 or a.CFrame:Inverse() * b.CFrame, a
	return w
end
local function near(a, b) return math.abs(a - b) < 0.3 end
local wait = task.wait
part(0, 99.5, 0, true, Vector3.new(400, 1, 400)) -- a floor: its top is at 100

-- anchoring, letting go, growing
local p = part(0, 130, 0)
wait(0.5)
check("falls", p.Position.Y < 125)
p.Anchored = true
local y = p.Position.Y
wait(0.5)
check("stands still", p.Position.Y == y and p.AssemblyMass > 0)
p.Anchored = false
wait(3)
check("falls again", near(p.Position.Y, 101))
p.Size = Vector3.new(4, 2, 4)
check("weighs more", near(p.AssemblyMass, 4 * 2 * 4 * 0.7))

-- what was just welded moves together at once, and stays so
local a, b = part(20, 101, 0), part(22, 101, 0)
weld(a, b)
b.CFrame += Vector3.new(0, 0, 10)
wait(0.5)
check("moves together", near(a.Position.Z, 10) and near(b.Position.Z, 10) and near(b.Position.X - a.Position.X, 2))

-- a piece at rest follows a joint that a script turns
local low, arm = part(40, 101, 0, false, Vector3.new(8, 2, 8)), part(40, 105, 0, false, Vector3.new(1, 1, 1))
local w = weld(low, arm)
wait(2)
for i = 1, 10 do w.C0 = CFrame.new(0, 4 + i / 5, 0) wait(0.1) end
check("a turned joint", near(arm.Position.Y - low.Position.Y, 6))

-- a pusher that is switched off, and then on
local tank = part(60, 101, 0)
local push = Instance.new("BodyVelocity")
push.Velocity, push.MaxForce, push.Parent = Vector3.new(0, 10, 0), Vector3.zero, tank
wait(2)
check("switched off", near(tank.Position.Y, 101))
push.MaxForce = Vector3.new(0, 1e6, 0)
wait(1)
check("switched on", tank.Position.Y > 105)
push.Velocity = Vector3.zero
wait(2)
y = tank.Position.Y
wait(1)
check("hovers", y > 105 and near(tank.Position.Y, y))
push:Destroy()
wait(3)
check("without it", near(tank.Position.Y, 101))

-- something comes and goes beside a heap of bricks, and breaks out of a wall
local wall = {}
for i = 0, 5 do wall[i] = part(80 + i * 2, 101, 0) if i > 0 then weld(wall[i - 1], wall[i]) end end
wait(1)
for _ = 1, 30 do local q = part(80, 120, 20) task.wait() q:Destroy() end
wall[3]:BreakJoints()
wall[3].Position += Vector3.new(0, 20, 0)
wait(0.2)
check("one comes loose", wall[3].Position.Y > 105 and near(wall[2].Position.Y, 101) and near(wall[4].Position.Y, 101))
wall[0].Position += Vector3.new(0, 0, 30)
wait(0.2)
check("two halves", near(wall[2].Position.Z, 30) and near(wall[4].Position.Z, 0))
local block = Instance.new("Model", workspace)
local c, d = part(110, 101, 0), part(110, 103, 0)
c.Parent = block
weld(d, c)
wait(0.1)
block:BreakJoints()
d.Position += Vector3.new(10, 0, 0)
check("a model lets go of others", near(c.Position.X, 110) and near(d.Position.X, 120))

-- joined and then placed, one after the other, all in the same moment: nobody is moved twice
local e, f = part(0, 101, 60), part(0, 103, 60)
weld(e, f, CFrame.new(0, 2, 0))
e.CFrame, f.CFrame = CFrame.new(30, 101, 60), CFrame.new(30, 103, 60)
check("placed once", near(e.Position.X, 30) and near(f.Position.X, 30))
local car, wheels = Instance.new("Model", workspace), {}
for i = 1, 4 do wheels[i] = part(i * 2, 101, 80) wheels[i].Parent = car if i > 1 then weld(wheels[1], wheels[i]) end end
for round = 1, 2 do
	car:PivotTo(CFrame.new(50 * round, 101, 80))
	check("a car " .. round, near(wheels[1].Position.X, 50 * round - 3) and near(wheels[4].Position.X, 50 * round + 3))
	wait(0.2)
end
local you = game.Players.LocalPlayer
repeat wait() until you.Character and you.Character.Parent and you.Character.Humanoid.Health > 0 -- he falls for ever, and may just be on his way back
local who = game.Players.LocalPlayer.Character
who:MoveTo(Vector3.new(-50, 104, 0))
check("teleport", near(who.Torso.Position.X, -50) and math.abs(who.Torso.Position.Y - 103) < 2 and near(who["Left Leg"].Position.X, -50.5))

-- joints break even if the part is not in the Workspace at that moment
local g, h = part(-20, 101, 60), part(-20, 103, 60)
weld(g, h)
wait(0.1)
h.Parent = nil
h:BreakJoints()
h.Parent = workspace
check("broken outside", not g:FindFirstChild("Weld"))

-- an arm that a script pushes out over the edge pulls everything over
local foot, long = part(-80, 101, 0, false, Vector3.new(6, 2, 6)), part(-80, 104, 0, false, Vector3.new(4, 4, 4))
long.CanCollide = false
w = weld(foot, long)
wait(1)
for i = 1, 10 do w.C0 = CFrame.new(i * 2, 3, 0) wait(0.05) end
wait(0.5)
check("tips over", foot.CFrame.UpVector.Y < 0.8)

-- what lies on something wakes up when that goes, even if it lies at the far end, or on others
local post, post2, plank = part(-100, 105, 50, true), part(-60, 105, 50, true), part(-80, 106.5, 50, false, Vector3.new(44, 1, 4))
local plate, on = part(-100, 105, 80, true, Vector3.new(8, 1, 8)), part(-100, 106.5, 80)
local tower = {}
for i = 1, 5 do tower[i] = part(-60, 99 + i * 2, 80, false, Vector3.new(4, 2, 4)) end
wait(1)
check("lies there", near(plank.Position.Y, 106.5) and near(on.Position.Y, 106.5) and near(tower[5].Position.Y, 109))
post2:Destroy()
plate.Position += Vector3.new(0, 0, 50)
tower[1]:Destroy()
wait(2)
check("plank", plank.Position.Y < 105)
check("plate", near(on.Position.Y, 101))
check("tower", tower[5].Position.Y < 107.5)

-- a character without its root, and then many new parts: each must get a place of its own
local me = game.Players.LocalPlayer.Character
me.Head:Destroy()
me.HumanoidRootPart:Destroy()
c.Velocity = Vector3.zero
d:Destroy()
local many = {}
for i = 1, 300 do many[i] = part(i, 300, 50, true) end
wait(0.2)
local right = 0
for i, q in many do if q.Position.X == i then right += 1 end end
check("places", right == 300)
print(if #wrong == 0 then "loose: ok" else "loose: wrong: " .. table.concat(wrong, ", "))
