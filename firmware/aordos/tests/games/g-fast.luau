--@game
--@name Test: things at absurd speed
--@hidden
--@expect fast: ok
--@keeps-running
-- A puck that gets faster with every touch, as in an old level, and speeds that no script should ask for. Nothing may get slow or
-- leave its box, and nothing may go through a wall at the speed of a bullet
local function part(size, position, anchored)
	local p = Instance.new("Part")
	p.Size, p.Position, p.Anchored, p.Friction, p.Elasticity, p.Parent = size, position, anchored, 0, 1, workspace
	return p
end
part(Vector3.new(200, 1, 200), Vector3.new(0, 0, 0), true)
for _, side in { -1, 1 } do
	part(Vector3.new(4, 20, 60), Vector3.new(side * 30, 10, 60), true)
	part(Vector3.new(60, 20, 4), Vector3.new(0, 10, 60 + side * 30), true)
end
part(Vector3.new(64, 4, 64), Vector3.new(0, 22, 60), true)
local puck, touches = part(Vector3.new(4, 1, 4), Vector3.new(0, 1.1, 60), false), 0
puck.Touched:Connect(function() touches += 1 puck.Velocity *= 1.5 end)
puck.Velocity = Vector3.new(30, 0, 20)
local wall, bullet = part(Vector3.new(2, 30, 30), Vector3.new(60, 15, -40), true), part(Vector3.new(1, 1, 1), Vector3.new(-40, 10, -40), false)
local hit = false
bullet.Touched:Connect(function(other) hit = hit or other == wall end)
bullet.Velocity = Vector3.new(2500, 0, 0)
local wild = {}
for i, v in { 1e10, 1e30, 0 / 0, math.huge } do
	wild[i] = part(Vector3.new(1, 1, 1), Vector3.new(i * 5, 40, -80), false)
	wild[i].Velocity = Vector3.new(v, v, 0)
end
local player = game.Players.LocalPlayer
task.wait(1)
player.Character.HumanoidRootPart.AssemblyLinearVelocity = Vector3.new(1e10, 0, 0)
local began = os.clock()
task.wait(3)
local speed = puck.Velocity.Magnitude
print(if hit and bullet.Position.X < 61 and touches > 10 and speed < 1e5 and os.clock() - began < 6 then "fast: ok" else "fast: wrong", hit, bullet.Position, speed, touches, os.clock() - began)
