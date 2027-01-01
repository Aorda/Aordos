--@game
--@name Sky Steps
--@color #2C7FD0
--@part Block -2.8,0.6,1.4 3.2,0.6,3 #5CC46A
--@part Block -2.8,-0.1,1.4 2.6,1,2.4 #9A6B44
--@part Block 0.4,2.2,0.2 2.4,0.6,2.4 #FFC46B
--@part Block 3.2,3.8,-1 3.4,0.6,3.2 #5CC46A
--@part Block 3.2,3.1,-1 2.8,1,2.6 #9A6B44
--@part Cylinder -3.5,1.8,0.8 2,0.4,0.4 #8A5A34 0,0,90
--@part Ball -3.5,3.3,0.8 2.2,2.2,2.2 #3FA558
--@part Cylinder 3.4,6,-1 4,0.25,0.25 #F5EFE1 0,0,90
--@part Block 2.5,7.3,-1 1.7,1.2,0.15 #F0524A
--@part Ball 0.4,3.2,0.2 1,1,1 #FFE27A 0,0,0 glow
-- A small obstacle course. Ordinary Roblox code; in Roblox Studio only FallenPartsDestroyHeight has to be set by hand,
-- in the properties of Workspace, because scripts may not change it there.

local Players = game:GetService("Players")
local RunService = game:GetService("RunService")
local TweenService = game:GetService("TweenService")
local Lighting = game:GetService("Lighting")

Lighting.ClockTime = 10
Players.RespawnTime = 2.5
workspace.FallenPartsDestroyHeight = -40

local course = Instance.new("Folder")
course.Name = "Course"
course.Parent = workspace

local function part(name, size, position, color, className)
	local p = Instance.new(className or "Part")
	p.Name = name
	p.Anchored = true
	p.Size = size
	p.Position = position
	p.Color = color
	p.Parent = course
	return p
end

local SAND = Color3.fromRGB(236, 203, 138)
local BLUE = Color3.fromRGB(66, 135, 220)
local PURPLE = Color3.fromRGB(146, 94, 200)
local GREEN = Color3.fromRGB(86, 178, 96)
local LAVA = Color3.fromRGB(232, 76, 40)
local GOLD = Color3.fromRGB(250, 200, 50)
local STONE = Color3.fromRGB(150, 156, 170)

-- The player's numbers
local stats = {}
Players.PlayerAdded:Connect(function(player)
	local leaderstats = Instance.new("Folder")
	leaderstats.Name = "leaderstats"
	for _, name in { "Stage", "Coins", "Falls" } do
		local value = Instance.new("IntValue")
		value.Name = name
		value.Parent = leaderstats
		stats[name] = value
	end
	stats.Stage.Value = 1
	leaderstats.Parent = player
	player.CharacterAdded:Connect(function(character)
		local humanoid = character:WaitForChild("Humanoid")
		humanoid.Died:Connect(function()
			stats.Falls.Value += 1
		end)
	end)
end)

local function humanoidOf(hit)
	return hit.Parent and hit.Parent:FindFirstChildOfClass("Humanoid")
end

local function deadly(p)
	p.Touched:Connect(function(hit)
		local humanoid = humanoidOf(hit)
		if humanoid then humanoid.Health = 0 end
	end)
end

-- A line at the top of the screen, for a few seconds
local hint, newest = Instance.new("Hint"), 0
local function say(text)
	newest += 1
	local mine = newest
	hint.Text, hint.Parent = text, workspace
	print(text)
	task.delay(4, function()
		if newest == mine then hint.Parent = nil end
	end)
end

-- Checkpoints: only the newest one is where you come back
local checkpoints = {}
local function checkpoint(number, position)
	local pad = part("Checkpoint" .. number, Vector3.new(10, 1, 10), position, GREEN, "SpawnLocation")
	pad.Enabled = number == 1
	checkpoints[number] = pad
	pad.Touched:Connect(function(hit)
		if humanoidOf(hit) and stats.Stage.Value < number then
			stats.Stage.Value = number
			for i, other in checkpoints do other.Enabled = i == number end
			say(if number == #checkpoints then "You made it to the top!" else "Checkpoint " .. number)
			pad.Color = GOLD
			TweenService:Create(pad, TweenInfo.new(0.8), { Color = GREEN }):Play()
		end
	end)
end

local coins = {}
local function coin(position)
	local c = part("Coin", Vector3.new(0.4, 2.2, 2.2), position, GOLD)
	c.Shape = Enum.PartType.Cylinder
	c.CanCollide = false
	table.insert(coins, c)
	c.Touched:Connect(function(hit)
		if humanoidOf(hit) and c.Parent then
			c:Destroy()
			stats.Coins.Value += 1
		end
	end)
end

-- Stage 1: plain jumps
checkpoint(1, Vector3.new(0, 0, 0))
for i = 1, 4 do
	part("Step", Vector3.new(6, 1, 6), Vector3.new((i % 2) * 4 - 2, i * 1.2, -3.5 - i * 9), if i % 2 == 0 then BLUE else SAND)
end
coin(Vector3.new(2, 8, -30.5))
part("Ramp", Vector3.new(8, 6, 12), Vector3.new(0, 7, -54), STONE, "WedgePart").Orientation = Vector3.new(0, 180, 0)
checkpoint(2, Vector3.new(0, 9.5, -67))

-- Stage 2: stairs, then a floor that is lava
for i = 1, 6 do
	part("Stair", Vector3.new(8, 1, 2.5), Vector3.new(0, 9.5 + i, -71.5 - i * 2.5), STONE)
end
local lava = part("Lava", Vector3.new(16, 1, 40), Vector3.new(0, 14, -109), LAVA)
deadly(lava)
for i = 1, 4 do
	local pillar = part("Pillar", Vector3.new(5, 5, 5), Vector3.new((i % 2) * 6 - 3, 15.2, -85 - i * 9.5), PURPLE)
	pillar.Shape = Enum.PartType.Cylinder
	pillar.Orientation = Vector3.new(0, 0, 90)
	if i % 2 == 0 then coin(pillar.Position + Vector3.new(0, 4.6, 0)) end
end
checkpoint(3, Vector3.new(0, 17.5, -135))

-- Stage 3: platforms that move
for i = 1, 3 do
	local start = Vector3.new(-9, 18 + i, -135 - i * 13)
	local platform = part("Mover", Vector3.new(8, 1, 8), start, BLUE)
	local info = TweenInfo.new(2.6 + i * 0.4, Enum.EasingStyle.Sine, Enum.EasingDirection.InOut, -1, true)
	TweenService:Create(platform, info, { Position = start + Vector3.new(18, 0, 0) }):Play()
end
coin(Vector3.new(0, 24, -161))
checkpoint(4, Vector3.new(0, 21.5, -188))

-- Stage 4: spinning arms. Wait until one has passed, then run, or jump over it
local bridge = part("Bridge", Vector3.new(9, 1, 46), Vector3.new(0, 21.5, -216), SAND)
local bars = {}
for i = 1, 3 do
	local middle = Vector3.new(0, 23.2, -201 - (i - 1) * 15)
	local bar = part("Bar", Vector3.new(6, 1, 1), middle, LAVA)
	deadly(bar)
	part("Post", Vector3.new(1.4, 3, 1.4), middle - Vector3.new(0, 0.3, 0), STONE)
	table.insert(bars, { part = bar, middle = middle, speed = (1.3 + i * 0.3) * (if i % 2 == 0 then -1 else 1) })
end
checkpoint(5, Vector3.new(0, 21.5, -244))
local flag = part("Flagpole", Vector3.new(0.6, 14, 0.6), Vector3.new(3.5, 29, -247), STONE)
part("Flag", Vector3.new(4, 2.6, 0.2), flag.Position + Vector3.new(2.3, 5.5, 0), LAVA)

-- Things to look at
for i = 1, 26 do
	local random = Random.new(i)
	local side = if i % 2 == 0 then 1 else -1
	local height = random:NextNumber(4, 14)
	local island = part("Island", Vector3.new(random:NextNumber(10, 22), height, random:NextNumber(10, 22)), Vector3.new(side * random:NextNumber(34, 80), random:NextNumber(-14, 10), -i * 10), GREEN:Lerp(STONE, random:NextNumber()))
	local tree = part("Trunk", Vector3.new(1.6, 6, 1.6), island.Position + Vector3.new(0, height / 2 + 3, 0), Color3.fromRGB(120, 82, 50))
	local crown = part("Crown", Vector3.new(7, 7, 7), tree.Position + Vector3.new(0, 5, 0), GREEN)
	crown.Shape = Enum.PartType.Ball
end

RunService.Heartbeat:Connect(function(dt)
	local t = time()
	for _, bar in bars do
		bar.part.CFrame = CFrame.new(bar.middle) * CFrame.Angles(0, t * bar.speed, 0) * CFrame.new(3.2, 0, 0)
	end
	for _, c in coins do
		if c.Parent then c.CFrame = CFrame.new(c.Position) * CFrame.Angles(0, t * 2.5, 0) end
	end
end)

say("Climb to the flag!")
