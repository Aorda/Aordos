-- Written for Aordos. The original is only a link to Roblox's website.
local tool = script.Parent
tool.Activated:connect(function()
	local character = tool.Parent
	local humanoid = character:findFirstChild("Humanoid")
	if not tool.Enabled or humanoid == nil then return end
	tool.Enabled = false
	local player = game.Players:playerFromCharacter(character)
	local from = character.Head.Position
	local way = humanoid.TargetPoint - from
	local pellet = Instance.new("Part")
	pellet.Name = "Pellet"
	pellet.Shape = Enum.PartType.Ball
	pellet.Size = Vector3.new(2, 2, 2)
	pellet.BrickColor = BrickColor.new(2)
	pellet.CFrame = CFrame.new(from + way.unit * 4)
	-- as fast as the distance needs, and upwards as much as it falls on the way
	local seconds = math.max(way.magnitude / 90, 0.15)
	pellet.Velocity = way / seconds + Vector3.new(0, workspace.Gravity * seconds / 2, 0)
	local damage = 15
	pellet.Touched:connect(function(hit)
		local other = hit.Parent and hit.Parent:findFirstChild("Humanoid")
		if other and hit.Parent ~= character and damage > 1 then
			local tag = Instance.new("ObjectValue")
			tag.Name = "creator"
			tag.Value = player
			tag.Parent = other
			game:GetService("Debris"):AddItem(tag, 2)
			other:TakeDamage(damage)
			pellet:remove()
		else
			damage = damage / 2   -- it gets weaker with every bounce
		end
	end)
	pellet.Parent = workspace
	game:GetService("Debris"):AddItem(pellet, 5)
	wait(0.2)
	tool.Enabled = true
end)
