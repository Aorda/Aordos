-- Written for Aordos. The original is only a link to Roblox's website.
local tool = script.Parent
local debris = game:GetService("Debris")
local function explode(missile, player, mine)
	if missile.Parent == nil then return end
	local boom = Instance.new("Explosion")
	boom.Position = missile.Position
	boom.BlastRadius = 8
	boom.Hit:connect(function(part)
		local humanoid = part.Parent and part.Parent:findFirstChild("Humanoid")
		if humanoid and humanoid:findFirstChild("creator") == nil then
			local tag = Instance.new("ObjectValue")
			tag.Name = "creator"
			tag.Value = player
			tag.Parent = humanoid
			debris:AddItem(tag, 2)
		end
	end)
	boom.Parent = workspace
	missile:remove()
end
tool.Activated:connect(function()
	local character = tool.Parent
	local humanoid = character:findFirstChild("Humanoid")
	if not tool.Enabled or humanoid == nil then return end
	tool.Enabled = false
	local from = character.Head.Position
	local way = (humanoid.TargetPoint - from).unit
	local missile = Instance.new("Part")
	missile.Name = "Rocket"
	missile.Size = Vector3.new(1, 1, 4)
	missile.BrickColor = BrickColor.new(23)
	missile.CFrame = CFrame.new(from + way * 6, from + way * 10)
	local push = Instance.new("BodyVelocity")
	push.maxForce = Vector3.new(1e7, 1e7, 1e7)
	push.velocity = way * 60
	push.Parent = missile
	local player = game.Players:playerFromCharacter(character)
	missile.Touched:connect(function(hit)
		if not hit:IsDescendantOf(character) then explode(missile, player, character) end
	end)
	missile.Parent = workspace
	debris:AddItem(missile, 10)
	wait(3)
	tool.Enabled = true
end)
