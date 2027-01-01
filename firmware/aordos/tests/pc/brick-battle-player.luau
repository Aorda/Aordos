local p = game.Players.LocalPlayer
local function nearest(from)
	local best, far = nil, 1e9
	for _, m in workspace:GetChildren() do if m.Name == "Zombie" and m:FindFirstChild("Torso") and m.Humanoid.Health > 0 then local d = (m.Torso.Position - from).Magnitude if d < far then best, far = m, d end end end
	return best, far
end
task.spawn(function() while true do task.wait(5) local w = workspace:FindFirstChild("Town") local l = {} for _, s in p.leaderstats:GetChildren() do table.insert(l, s.Name .. " " .. tostring(s.Value)) end local c = p.Character local near, far = nearest(c and c:FindFirstChild("Torso") and c.Torso.Position or Vector3.zero) print(math.floor(time()), table.concat(l, ", "), "me", c and c:FindFirstChild("Torso") and c.Torso.Position, c and c:FindFirstChild("Humanoid") and c.Humanoid.Health, "zombie", near and near.Torso.Position, "town", w and #w:GetDescendants()) end end)
while true do
	task.wait(0.15)
	local c = p.Character
	local h, t = c and c:FindFirstChild("Humanoid"), c and c:FindFirstChild("Torso")
	if h and t and h.Health > 0 then
		local z, far = nearest(t.Position)
		if z then
			local want = if far < 10 then "Sword" else "Rocket"
			local tool = c:FindFirstChildOfClass("Tool")
			if not tool or tool.Name ~= want then local n = p.Backpack:FindFirstChild(want) if n then h:EquipTool(n) end end
			tool = c:FindFirstChildOfClass("Tool")
			h.TargetPoint = z.Torso.Position
			if tool and (far < 6 or far > 10) and far < 75 then tool:Activate() end
			if t.Position.Z > 30 then h:MoveTo(Vector3.new(0, 3, 24)) elseif far < 6 then h:MoveTo(z.Torso.Position) end
		end
	end
end
