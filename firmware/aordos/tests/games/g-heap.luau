--@game
--@name Test: hundreds of loose parts at once
--@hidden
--@expect heap: ok
--@keeps-running
-- There is no time for all of them, so they take turns. Nobody far away may notice, scripts must not hear the same touch
-- again and again, and in the end everything sleeps
local wrong = {}
local function check(name, ok, what) if not ok then table.insert(wrong, name .. " " .. tostring(what)) end end
local function part(x, y, z, anchored, size)
	local p = Instance.new("Part")
	p.Size, p.Position, p.Anchored, p.Parent = size or Vector3.new(4, 2, 2), Vector3.new(x, y, z), anchored or false, workspace
	return p
end
local wait = task.wait
-- Until nothing moves any more. The GIGA lets only a few move at once, so there it takes longer
local function settle(list, most)
	local awake, left = 0, most
	repeat
		wait(1)
		awake, left = 0, left - 1
		for _, p in list do if p.Velocity.Magnitude > 0 then awake += 1 end end
	until awake == 0 or left <= 0
	return awake
end
local function push(kind, p, name, v) local b = Instance.new(kind) b[name] = v if kind ~= "BodyForce" then b.MaxForce = Vector3.one * 1e6 end b.Parent = p end
part(0, 99.5, 0, true, Vector3.new(500, 1, 500))
local hovers = part(150, 120, 150)
push("BodyForce", hovers, "Force", Vector3.new(0, hovers:GetMass() * workspace.Gravity, 0))
local touched, list = 0, {}
for i = 1, 300 do
	local p = part((i % 20) * 6 - 60, 104, (i // 20) * 6 - 50)
	p.CFrame *= CFrame.Angles(0.1, 0, 0.2)
	p.Touched:Connect(function() touched += 1 end)
	list[i] = p
end
wait(0.5)
local rocket = part(-150, 130, -150)
push("BodyVelocity", rocket, "Velocity", Vector3.new(100, 0, 0))
wait(1)
check("rocket", math.abs(rocket.Position.X + 50) < 20, rocket.Position.X)
check("hovers", math.abs(hovers.Position.Y - 120) < 0.5, hovers.Position.Y)
rocket:Destroy()
check("awake", settle(list, 30) == 0, "after 30 seconds")
check("touched", touched >= 300 and touched < 3000, touched)
local before, low = touched, 1000
wait(2)
for _, p in list do low = math.min(low, p.Position.Y) end
check("still", touched == before, touched - before)
check("sunk", low > 100.9, low)

-- what rolls over the floor is noticed, however many lie on it
for i = 1, 600 do part((i % 30) * 5 - 75, 101.1, (i // 30) * 5 + 80, false, Vector3.new(2, 2, 2)) if i % 60 == 0 then wait(1) end end
local on, off = 0, 0
local ball = part(-200, 102, -150, false, Vector3.new(4, 4, 4))
ball.Shape = Enum.PartType.Ball
ball.Touched:Connect(function() on += 1 end)
ball.TouchEnded:Connect(function() off += 1 end)
push("BodyVelocity", ball, "Velocity", Vector3.new(10, 0, 0))
wait(3)
check("ball", on >= 1 and on < 5 and off < 5, on .. "/" .. off)
print(if #wrong == 0 then "heap: ok" else "heap: wrong: " .. table.concat(wrong, ", "))
