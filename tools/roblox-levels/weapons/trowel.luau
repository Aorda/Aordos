-- Written for Aordos. The original is only a link to Roblox's website.
local tool = script.Parent
tool.Activated:connect(function()
	local character = tool.Parent
	local humanoid = character:findFirstChild("Humanoid")
	if not tool.Enabled or humanoid == nil then return end
	tool.Enabled = false
	local torso = character.Torso
	local there = humanoid.TargetPoint
	local way = Vector3.new(there.x - torso.Position.x, 0, there.z - torso.Position.z)
	if way.magnitude < 5 then way = way.unit * 5 elseif way.magnitude > 30 then way = way.unit * 30 end
	local at = torso.Position + way
	-- the wall faces you, and stands straight along the world
	local wide = if math.abs(way.x) > math.abs(way.z) then Vector3.new(0, 0, 1) else Vector3.new(1, 0, 0)
	local _, floor = workspace:FindPartOnRay(Ray.new(Vector3.new(at.x, math.max(there.y, torso.Position.y) + 4, at.z), Vector3.new(0, -60, 0)), character)
	local color = BrickColor.Random()
	local wall = Instance.new("Model")
	wall.Name = "Wall"
	wall.Parent = workspace
	for row = 0, 3 do
		for i = -1, 1 do
			local brick = Instance.new("Part")
			brick.Size = if wide.x == 1 then Vector3.new(4, 1.2, 2) else Vector3.new(2, 1.2, 4)
			brick.BrickColor = color
			brick.TopSurface = Enum.SurfaceType.Studs
			brick.BottomSurface = Enum.SurfaceType.Inlet
			brick.CFrame = CFrame.new(Vector3.new(at.x, floor.y + 0.6 + row * 1.2, at.z) + wide * (i * 4 + (row % 2) * 2 - 1))
			brick.Parent = wall
			brick:MakeJoints()
			wait(0.04)
		end
	end
	game:GetService("Debris"):AddItem(wall, 24)
	wait(3)
	tool.Enabled = true
end)
