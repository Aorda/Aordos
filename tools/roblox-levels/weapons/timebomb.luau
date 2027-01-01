-- Written for Aordos. The original is only a link to Roblox's website.
local tool = script.Parent
tool.Activated:connect(function()
	local character = tool.Parent
	local torso = character:findFirstChild("Torso")
	if not tool.Enabled or torso == nil then return end
	tool.Enabled = false
	local player = game.Players:playerFromCharacter(character)
	local bomb = Instance.new("Part")
	bomb.Name = "Timebomb"
	bomb.Shape = Enum.PartType.Ball
	bomb.Size = Vector3.new(2, 2, 2)
	bomb.BrickColor = BrickColor.new(21)
	bomb.CFrame = CFrame.new(torso.Position + torso.CFrame.lookVector * 3)
	bomb.Parent = workspace
	local pause = 0.45
	while pause > 0.08 do
		bomb.BrickColor = BrickColor.new(26)
		wait(pause)
		bomb.BrickColor = BrickColor.new(21)
		wait(pause)
		pause = pause * 0.72
	end
	local boom = Instance.new("Explosion")
	boom.Position = bomb.Position
	boom.BlastRadius = 12
	boom.Hit:connect(function(part)
		local humanoid = part.Parent and part.Parent:findFirstChild("Humanoid")
		if humanoid and humanoid:findFirstChild("creator") == nil then
			local tag = Instance.new("ObjectValue")
			tag.Name = "creator"
			tag.Value = player
			tag.Parent = humanoid
		end
	end)
	boom.Parent = workspace
	bomb:remove()
	wait(3)
	tool.Enabled = true
end)
