-- Plays Sky Steps by itself, with the same walking and jumping a player has. Shows that the course can be finished.
-- To use it: put this below the text of games/sky-steps.luau, change "local checkpoints = {}" there to
-- "checkpoints = {}", and push the result as a game of its own.
task.wait(0.3)
local player = Players.LocalPlayer
local began = time()
local function named(name)
	local list = {}
	for _, p in course:GetChildren() do if p.Name == name then table.insert(list, p) end end
	return list
end
local steps, stairs, pillars, movers = named("Step"), named("Stair"), named("Pillar"), named("Mover")
local function top(p) return p.Position + Vector3.new(0, p.Size.Y / 2 + 3, 0) end
local function run()
	local character = player.Character or player.CharacterAdded:Wait()
	local human, root = character:WaitForChild("Humanoid"), character.HumanoidRootPart
	local function flat(v) return Vector3.new(v.X, 0, v.Z) end
	local function alive() return human.Health > 0 and root.Parent ~= nil end
	local function go(where, reach)
		local start = time()
		while alive() and time() - start < 12 do
			local target = if type(where) == "function" then where() else where
			local d = flat(target - root.Position)
			if d.Magnitude < (reach or 1.2) and human.FloorMaterial ~= Enum.Material.Air then human:Move(Vector3.zero) return true end
			human:Move(d.Unit)
			local ahead = root.Position + d.Unit * 1.6
			local params = RaycastParams.new()
			params.FilterDescendantsInstances = { character }
			local floor = workspace:Raycast(ahead, Vector3.new(0, -5.2, 0), params)
			if (not floor or floor.Instance == lava) and human.FloorMaterial ~= Enum.Material.Air then human.Jump = true end
			task.wait()
		end
		return false
	end
	local stage = stats.Stage.Value
	if stage <= 1 then
		for _, s in steps do if not go(top(s)) then return "step" end end
		if not go(top(checkpoints[2])) then return "ramp" end
	end
	if stage <= 2 then
		if not go(top(stairs[6])) then return "stairs" end
		for i, p in pillars do if not go(top(p), 1) then return "pillar " .. i end end
		if not go(top(checkpoints[3])) then return "checkpoint 3" end
	end
	if stage <= 3 then
		go(top(checkpoints[3]) + Vector3.new(0, 0, -3.5), 0.6)
		for i, m in movers do
			while alive() and math.abs(m.Position.X - root.Position.X) > 2.5 do
				if i > 1 then local on = movers[i - 1] human:Move(flat(top(on) + Vector3.new(0, 0, -2) - root.Position) / 2) end
				task.wait()
			end
			if not go(function() return top(m) end, 1.5) then return "mover " .. i end
		end
		while alive() and math.abs(movers[3].Position.X) > 3 do human:Move(flat(top(movers[3]) - root.Position) / 2) task.wait() end
		if not go(top(checkpoints[4])) then return "checkpoint 4" end
	end
	for i, bar in bars do
		if not go(Vector3.new(3, 0, bar.middle.Z + 7.5), 0.6) then return "bar " .. i end
		local function side() return bar.part.CFrame.RightVector.X end
		while alive() and side() < 0 do task.wait() end -- wait until the arm leaves this side of the bridge
		while alive() and side() >= 0 do task.wait() end
		human:Move(Vector3.new(0, 0, -1))
		while alive() and root.Position.Z > bar.middle.Z - 7.4 do task.wait() end
	end
	if not go(top(checkpoints[5])) then return "end" end
	return nil
end
for try = 1, 25 do
	local problem = run()
	if not problem then
		print(string.format("FINISHED after %.0f seconds, %d falls, %d coins", time() - began, stats.Falls.Value, stats.Coins.Value))
		break
	end
	print("fell at " .. problem)
	player.CharacterAdded:Wait()
	task.wait(0.5)
end
