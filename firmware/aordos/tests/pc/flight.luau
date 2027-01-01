-- For detail-test.ps1: the camera looks down on the whole level. After the first second it flies around and looks about
local xs, ys, zs = {}, {}, {}
for _, p in workspace:GetDescendants() do if p:IsA("BasePart") then table.insert(xs, p.Position.X) table.insert(ys, p.Position.Y) table.insert(zs, p.Position.Z) end end
table.sort(xs) table.sort(ys) table.sort(zs)
local function at(l, k) return l[math.clamp(math.floor(#l * k), 1, #l)] end
local middle = Vector3.new(at(xs, .5), at(ys, .5), at(zs, .5))
local size = Vector3.new(at(xs, .9) - at(xs, .1), 0, at(zs, .9) - at(zs, .1)).Magnitude
local c = workspace.CurrentCamera
c.CameraType = Enum.CameraType.Scriptable
local way = game:GetService("RunService").RenderStepped
local a = 0
c.CFrame = CFrame.lookAt(middle + Vector3.new(size * 0.45, size * 0.25 + 10, size * 0.45), middle)
way:Connect(function(dt)
	if time() < 1.02 then return end
	a += dt
	local r = size * (0.35 + 0.15 * math.sin(a * 0.7))
	c.CFrame = CFrame.lookAt(middle + Vector3.new(math.cos(a * 0.3 + 0.8) * r, size * 0.15 + 10, math.sin(a * 0.3 + 0.8) * r), middle + Vector3.new(math.sin(a) * size * 0.2, 0, math.cos(a * 1.3) * size * 0.2))
end)
