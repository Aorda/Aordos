-- Together with WEAPONS=1: does every weapon do something? A dummy stands in front of the player, on a floor high above the level.
local p = game.Players.LocalPlayer
local floor = Instance.new("Part")
floor.Name, floor.Anchored, floor.Size, floor.Position, floor.Parent = "TestFloor", true, Vector3.new(120, 2, 120), Vector3.new(0, 2000, 0), workspace
-- Where the camera looks, along the floor
local function ahead()
	local look = workspace.CurrentCamera.CFrame.LookVector
	return Vector3.new(look.X, 0, look.Z).Unit
end
local function stand() return CFrame.lookAt(Vector3.new(0, 2004.1, 0), Vector3.new(0, 2004.1, 0) + ahead()) end
local function dummy(far) -- this many studs in front of the player
	local at = CFrame.lookAt(ahead() * far + Vector3.new(0, 2004, 0), Vector3.new(0, 2004, 0))
	local m = Instance.new("Model")
	m.Name = "Dummy"
	for name, high in { Torso = 0, Head = 1.6 } do
		local q = Instance.new("Part")
		q.Name, q.Size, q.CFrame, q.Parent = name, if name == "Torso" then Vector3.new(3, 2, 1) else Vector3.new(1.2, 1.2, 1.2), at * CFrame.new(0, high, 0), m
	end
	local neck = Instance.new("Motor6D")
	neck.Name, neck.Part0, neck.Part1, neck.C0, neck.Parent = "Neck", m.Torso, m.Head, CFrame.new(0, 1.6, 0), m.Torso
	local h = Instance.new("Humanoid", m)
	h.MaxHealth, h.Health = 1000, 1000
	m.Parent = workspace
	return m
end
local new, kinds = {}, 0
workspace.DescendantAdded:Connect(function(d)
	if d:IsA("BasePart") or d:IsA("Explosion") then
		local c = p.Character
		if (c and d:IsDescendantOf(c)) or d:FindFirstAncestor("Dummy") then return end
		new[d.Name .. "/" .. d.ClassName] = (new[d.Name .. "/" .. d.ClassName] or 0) + 1
	end
end)
local target, before, last = nil, 1000, nil
local high, far, seen, aimed = 0, 0, 1, false -- of the player
local function report()
	if not last then return end
	local list = {} for k, n in new do table.insert(list, k .. " x" .. n) end table.sort(list)
	local hurt = before - (target and target.Parent and target.Humanoid.Health or 0)
	local more = (if high > 3 then " flew " .. math.floor(high) .. " studs up" else "") .. (if far > 40 then " moved " .. math.floor(far) .. " studs" else "") .. (if seen < 1 then " became see-through" else "")
	print("RESULT", last, if #list > 0 or hurt > 0 or more ~= "" then "WORKS" else "DOES NOTHING", "| dummy lost", math.floor(hurt), "|", table.concat(list, ", "), more)
end
local slotBegan = 0
while true do
	local c = p.Character
	local held = c and (c:FindFirstChildOfClass("Tool") or nil)
	local name = nil
	for _, t in p.Backpack:GetChildren() do if _G.now == t.Name then name = t.Name end end
	if c and c:FindFirstChild("HumanoidRootPart") and c.Humanoid.Health > 0 and time() > 1.1 then
		local at = c.HumanoidRootPart.Position
		if at.Y > 1900 then high = math.max(high, at.Y - 2004.2) end
		far = math.max(far, (at - Vector3.new(0, 2004, 0)).Magnitude)
		if c:FindFirstChild("Torso") and c.Torso.Transparency > 0 then seen = 0.5 end
		c.Humanoid.MaxHealth, c.Humanoid.Health = 1e6, 1e6
		-- once the first tap has shown where it aims, the dummy steps into the line of fire
		local hit = p:GetMouse().Hit.Position
		if not aimed and target and target.Parent and not (held and string.find(held.Name, "Sword")) and time() - (1 + slotBegan) > 1 and hit.Y > 1990 then
			aimed = true
			local eye = workspace.CurrentCamera.CFrame.Position
			local s = (3.2 - (hit.Y - 2001)) / math.max(eye.Y - hit.Y, 0.1)
			local spot = hit + (eye - hit) * math.clamp(s, 0, 0.6)
			local away = Vector3.new(spot.X, 0, spot.Z).Magnitude
			if away > 6 then target:Destroy() target = dummy(away) end
		end
	end
	local slot = math.floor((time() - 1) / 5.3)
	slotBegan = slot * 5.3
	if slot ~= _G.slot and time() > 0.9 then
		report()
		_G.slot, new, high, far, seen, aimed = slot, {}, 0, 0, 1, false
		if c and c:FindFirstChild("HumanoidRootPart") then c.HumanoidRootPart.CFrame = stand() c.HumanoidRootPart.Velocity = Vector3.zero end
		if target then target:Destroy() end
		target = dummy(14)
		before, last = 1000, "weapon " .. slot + 1
	end
	if target and held and string.find(held.Name, "Sword") and target.Parent and (target.Torso.Position - Vector3.new(0, 2004, 0)).Magnitude > 6 then target:Destroy() target = dummy(3.4) end   -- a sword has to reach it
	task.wait(0.05)
end
