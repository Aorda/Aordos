static const char* SCENE=R"LUA(
local RunService = game:GetService("RunService")
local function block(name, position, size, color)
	local part = Instance.new("Part")
	part.Name = name
	part.Anchored = true
	part.Size = size
	part.Position = position
	part.Color = color
	part.Parent = workspace
	return part
end
block("Baseplate", Vector3.new(0, -1, 0), Vector3.new(160, 2, 160), Color3.fromRGB(86, 132, 74))
local palette = { Color3.fromRGB(226, 88, 62), Color3.fromRGB(245, 184, 65), Color3.fromRGB(66, 135, 200), Color3.fromRGB(150, 94, 190), Color3.fromRGB(80, 180, 160) }
for i = 1, 14 do
	local a = i / 14 * math.pi * 1.5
	block("Step" .. i, Vector3.new(math.cos(a) * 22, i * 1.6, math.sin(a) * 22), Vector3.new(6, 1, 6), palette[i % #palette + 1])
end
local rng = Random.new(7)
for i = 1, COUNT - 1 - 14 - 12 do
	local h = rng:NextInteger(2, 9)
	local x, z = rng:NextInteger(-76, 76), rng:NextInteger(-76, 76)
	if math.abs(x) < 30 and math.abs(z) < 30 then x += 45 end
	block("Block" .. i, Vector3.new(x, h / 2, z), Vector3.new(rng:NextInteger(2, 5), h, rng:NextInteger(2, 5)), palette[rng:NextInteger(1, #palette)])
end
local spinners = {}
for i = 1, 12 do
	local s = block("Spinner" .. i, Vector3.new(0, i * 2, 0), Vector3.new(13 - i * 0.7, 1, 2), Color3.fromHSV(i / 12, 0.75, 0.95))
	table.insert(spinners, s)
end
local t = 0
RunService.Heartbeat:Connect(function(dt)
	t += dt
	for i, s in spinners do
		s.CFrame = CFrame.new(0, i * 2, 0) * CFrame.Angles(0, t * (1 + i * 0.15), 0)
	end
	local a = 0.7 + t * 0.1
	workspace.CurrentCamera.CFrame = CFrame.lookAt(Vector3.new(math.cos(a) * 52, 27, math.sin(a) * 52), Vector3.new(0, 9, 0))
end)
)LUA";
