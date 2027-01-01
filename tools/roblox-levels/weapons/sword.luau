-- Written for Aordos. The original is only a link to Roblox's website.
local tool, handle = script.Parent, script.Parent.Handle
local sharp, ready = 0, {}
handle.Touched:connect(function(hit)
	local humanoid = hit.Parent and hit.Parent:findFirstChild("Humanoid")
	if humanoid == nil or hit.Parent == tool.Parent or humanoid.Health <= 0 then return end
	if time() < (ready[humanoid] or 0) then return end
	ready[humanoid] = time() + 0.4
	local tag = Instance.new("ObjectValue")
	tag.Name = "creator"
	tag.Value = game.Players:playerFromCharacter(tool.Parent)
	tag.Parent = humanoid
	game:GetService("Debris"):AddItem(tag, 2)
	humanoid:TakeDamage(if time() < sharp then 30 else 5)
end)
tool.Activated:connect(function()
	if not tool.Enabled then return end
	tool.Enabled = false
	sharp = time() + 0.5
	local anim = Instance.new("StringValue")
	anim.Name = "toolanim"
	anim.Value = "Slash"
	anim.Parent = tool
	wait(0.5)
	tool.Enabled = true
end)
