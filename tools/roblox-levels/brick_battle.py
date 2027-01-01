"""Builds the level Brick Battle and saves it as a Roblox place file, which Aordos then loads like any other.

   py brick_battle.py ..\\..\\firmware\\aordos\\games\\brick-battle.rbxl

   Made for Aordos in the style of the old brick battle levels: a castle on each side, a river of lava, and everything
   is held together only by studs, so everything can be blown up. Nothing in it is taken from a Roblox level.
"""
import math, sys
from levels import *

STUDS, INLET = 3, 4
RED, BLUE, YELLOW, GREEN, DARK_GREEN, WHITE, GREY, DARK_GREY, BLACK, BROWN, ORANGE = 21, 23, 24, 37, 28, 1, 194, 199, 26, 192, 106

def node(cls, name, parent, **p):
    o = Node(cls); o.props['Name'] = (TEXT, name.encode()); o.props.update(p); o.parent = parent
    if parent: parent.children.append(o)
    return o
def around_y(degrees):
    a = math.radians(degrees); c, s = math.cos(a), math.sin(a)
    return turn(2) if degrees == 0 else (c, 0, s, 0, 1, 0, -s, 0, c)
def brick(name, pos, size, color, parent, anchored=False, cls='Part', degrees=0, **more):
    return node(cls, name, parent, CFrame=(CFRAME, (around_y(degrees), pos)), size=(VECTOR3, size), Anchored=(BOOL, anchored), BrickColor=(BRICK, color),
                TopSurface=(ENUM, STUDS), BottomSurface=(ENUM, INLET), **more)
def script(name, parent, source): return node('Script', name, parent, Source=(TEXT, source.strip().encode()))

ws = node('Workspace', 'Workspace', None)
lighting = node('Lighting', 'Lighting', None, ClockTime=(FLOAT, 15.0))
pack = node('StarterPack', 'StarterPack', None)
H = 2.4                                        # the height of one row of bricks

# ---- The ground: two halves, and lava between them ----
brick('Blue side', (0, -2, 59), (150, 4, 94), GREEN, ws, True)
brick('Red side', (0, -2, -59), (150, 4, 94), GREEN, ws, True)
lava = brick('Lava', (0, -3.4, 0), (150, 1.2, 24), ORANGE, ws, True, Material=(ENUM, 288))
script('Burn', lava, '''
script.Parent.Touched:connect(function(hit)
	local humanoid = hit.Parent and hit.Parent:findFirstChild("Humanoid")
	if humanoid then humanoid.Health = 0 end
end)
''')

# ---- Everything that can break is in one model, so that it can be put back together ----
town = node('Model', 'Town', ws)

def ring(model, x, z, w, d, y, color, row, door=None, thick=2):
    """One row of a square wall. Every second row goes around the corners the other way. door: the side that stays open in the lower rows."""
    a, b = (w, d - 2 * thick) if row % 2 == 0 else (w - 2 * thick, d)
    for side in (-1, 1):                       # front and back
        zz = z + side * (d - thick) / 2
        if door == side and row < 3:
            for s in (-1, 1): brick('Wall', (x + s * (a / 2 + 3) / 2, y, zz), (a / 2 - 3, H, thick), color, model)
        elif a > 14:                           # long walls are made of two bricks, shifted from row to row
            cut = 3 if row % 4 < 2 else -3
            brick('Wall', (x - a / 4 + cut / 2, y, zz), (a / 2 + cut, H, thick), color, model); brick('Wall', (x + a / 4 + cut / 2, y, zz), (a / 2 - cut, H, thick), color, model)
        else: brick('Wall', (x, y, zz), (a, H, thick), color, model)
    for side in (-1, 1): brick('Wall', (x + side * (w - thick) / 2, y, z), (thick, H, b), color, model)

def tower(name, x, z, color, rows, size=10):
    m = node('Model', name, town)
    for r in range(rows): ring(m, x, z, size, size, H * (r + 0.5), color if r % 2 == 0 else WHITE, r)
    top = H * rows
    brick('Roof', (x, top + 0.6, z), (size + 2, 1.2, size + 2), color, m)
    for a in (-1, 1):
        for b in (-1, 1): brick('Battlement', (x + a * (size / 2), top + 2.4, z + b * (size / 2)), (2, 2.4, 2), color, m)
    return m
def castle(name, z, color, toward):
    """toward: the side with the gate, -1 or 1"""
    m = node('Model', name, town)
    for r in range(4): ring(m, 0, z, 36, 24, H * (r + 0.5), GREY if r % 2 == 0 else DARK_GREY, r, toward)
    brick('Lintel', (0, H * 4 + 0.6, z + toward * 11), (36, 1.2, 2), color, m)
    brick('Lintel', (0, H * 4 + 0.6, z - toward * 11), (36, 1.2, 2), color, m)
    for side in (-1, 1): brick('Lintel', (side * 17, H * 4 + 0.6, z), (2, 1.2, 20), color, m)
    for x in range(-16, 17, 8): brick('Battlement', (x, H * 4 + 2.4, z + toward * 11), (3, 2.4, 2), color, m)
    brick('Pole', (12, 12, z - toward * 7), (1, 24, 1), BROWN, m)
    brick('Flag', (15.5, 21.6, z - toward * 7), (6, 3.6, 0.4), color, m, LeftSurface=(ENUM, 2))
def tree(x, z, tall):
    m = node('Model', 'Tree', town)
    brick('Trunk', (x, tall / 2, z), (2, tall, 2), BROWN, m)
    for i, s in enumerate((8, 6, 4)): brick('Leaves', (x, tall + 1.2 + i * 2.4, z), (s, 2.4, s), (DARK_GREEN, GREEN, DARK_GREEN)[i], m, degrees=0)
def crates(x, z, color):
    for a, b, c in ((-2, 0.0, 0), (2.2, 0.0, 0.5), (0, 4.0, 0.3)): brick('Crate', (x + a, b + 2, z + c), (4, 4, 4), color if b else BROWN, node('Model', 'Crate', town), degrees=0)

castle('Blue castle', 62, BLUE, -1); castle('Red castle', -62, RED, 1)
tower('Blue tower', -40, 34, BLUE, 7); tower('Blue tower', 40, 34, BLUE, 7)
tower('Red tower', -40, -34, RED, 7); tower('Red tower', 40, -34, RED, 7)
for x, z, t in ((-60, 60, 8), (-54, 80, 6), (58, 66, 9), (64, 44, 7), (-62, -56, 8), (56, -76, 7), (62, -48, 9), (-50, -80, 6), (-18, 28, 6), (20, -28, 6)): tree(x, z, t)
crates(16, 30, YELLOW); crates(-14, -30, YELLOW); crates(-28, 50, ORANGE); crates(28, -50, ORANGE)

# ---- Three bridges. The side ones are planks that only hold on to their two posts ----
for x, color in ((-40, BROWN), (0, GREY), (40, BROWN)):
    m = node('Model', 'Bridge', town); w = 12 if x == 0 else 7
    for side in (-1, 1): brick('Post', (x, -1.6, side * 10), (w, 3.2, 4), DARK_GREY, m, True)
    for i in range(5): brick('Plank', (x, 0.6, -9.6 + i * 4.8), (w, 1.2, 4.8), color, m, FrontSurface=(ENUM, 2), BackSurface=(ENUM, 2))

# ---- Where you begin ----
brick('Spawn', (0, 0.6, 59), (8, 1.2, 8), BLUE, ws, True, 'SpawnLocation')   # looking out through the gate

# ---- Weapons, written the way it was done then ----
TAG = '''
local function tag(target)   -- so that the game knows whose point it is
	local old = target:findFirstChild("creator")
	if old then old:remove() end
	local value = Instance.new("ObjectValue")
	value.Name = "creator"
	value.Value = game.Players.LocalPlayer
	value.Parent = target
end
'''
sword = node('Tool', 'Sword', pack, Grip=(CFRAME, ((1, 0, 0, 0, 1, 0, 0, 0, 1), (0, 0, 1.6))))
brick('Handle', (0, 60, 0), (0.6, 0.8, 4.6), GREY, sword)
script('Blade', sword, TAG + '''
local tool, handle = script.Parent, script.Parent.Handle
local sharp = 0
handle.Touched:connect(function(hit)
	local humanoid = hit.Parent and hit.Parent:findFirstChild("Humanoid")
	if humanoid == nil or hit.Parent == tool.Parent or time() > sharp then return end
	sharp = 0
	tag(humanoid)
	humanoid:TakeDamage(50)
end)
tool.Activated:connect(function()
	if not tool.Enabled then return end
	tool.Enabled = false
	local anim = Instance.new("StringValue")
	anim.Name = "toolanim"
	anim.Value = "Slash"
	anim.Parent = tool
	sharp = time() + 0.5
	wait(0.45)
	tool.Enabled = true
end)
''')
rocket = node('Tool', 'Rocket', pack)
brick('Handle', (0, 60, 0), (1, 1, 4), BLACK, rocket)
script('Launcher', rocket, TAG + '''
local tool = script.Parent
local function explode(missile)
	if missile.Parent == nil then return end
	local boom = Instance.new("Explosion")
	boom.Position = missile.Position
	boom.BlastRadius = 7
	boom.Hit:connect(function(part)
		local humanoid = part.Parent and part.Parent:findFirstChild("Humanoid")
		if humanoid and part.Parent ~= tool.Parent then tag(humanoid) end
	end)
	boom.Parent = game.Workspace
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
	missile.Name = "Missile"
	missile.Size = Vector3.new(1, 1, 3)
	missile.BrickColor = BrickColor.new("Bright blue")
	missile.CFrame = CFrame.new(from + way * 5, from + way * 9)
	local push = Instance.new("BodyVelocity")
	push.maxForce = Vector3.new(1e7, 1e7, 1e7)
	push.velocity = way * 70
	push.Parent = missile
	missile.Touched:connect(function(hit)
		if not hit:IsDescendantOf(character) then explode(missile) end
	end)
	missile.Parent = game.Workspace
	game:GetService("Debris"):AddItem(missile, 6)
	wait(1.2)
	tool.Enabled = true
end)
''')
bomb = node('Tool', 'Bomb', pack)
brick('Handle', (0, 60, 0), (2, 2, 2), BLACK, bomb, shape=(ENUM, 0))
script('Fuse', bomb, '''
local tool = script.Parent
tool.Activated:connect(function()
	local character = tool.Parent
	local torso = character:findFirstChild("Torso")
	if not tool.Enabled or torso == nil then return end
	tool.Enabled = false
	tool.Handle.Transparency = 1
	local bomb = Instance.new("Part")
	bomb.Name = "Bomb"
	bomb.Shape = Enum.PartType.Ball
	bomb.Size = Vector3.new(2, 2, 2)
	bomb.BrickColor = BrickColor.new("Really black")
	bomb.CFrame = CFrame.new(torso.Position + torso.CFrame.lookVector * 3)
	bomb.Velocity = torso.CFrame.lookVector * 18 + Vector3.new(0, 12, 0)
	bomb.Parent = game.Workspace
	for i = 1, 6 do
		wait(0.5 - i * 0.05)
		bomb.BrickColor = BrickColor.new(if i % 2 == 0 then "Really black" else "Really red")
	end
	local boom = Instance.new("Explosion")
	boom.Position = bomb.Position
	boom.BlastRadius = 11
	boom.Hit:connect(function(part)
		local humanoid = part.Parent and part.Parent:findFirstChild("Humanoid")
		if humanoid and humanoid:findFirstChild("creator") == nil then
			local value = Instance.new("ObjectValue")
			value.Name = "creator"
			value.Value = game.Players.LocalPlayer
			value.Parent = humanoid
		end
	end)
	boom.Parent = game.Workspace
	bomb:remove()
	wait(1.5)
	tool.Handle.Transparency = 0
	tool.Enabled = true
end)
''')

# ---- The ones you fight: an old blocky body, made only once and then copied ----
storage = node('ServerStorage', 'ServerStorage', None)
zombie = node('Model', 'Zombie', storage)
def limb(name, pos, size, color): return node('Part', name, zombie, CFrame=(CFRAME, (turn(2), pos)), size=(VECTOR3, size), BrickColor=(BRICK, color))
torso = limb('Torso', (0, 3, 0), (2, 2, 1), BROWN); head = limb('Head', (0, 4.6, 0), (1.2, 1.2, 1.2), DARK_GREEN)
arms = [limb('Right Arm', (1.5, 3, 0), (1, 2, 1), DARK_GREEN), limb('Left Arm', (-1.5, 3, 0), (1, 2, 1), DARK_GREEN)]
legs = [limb('Right Leg', (0.5, 1, 0), (1, 2, 1), BLACK), limb('Left Leg', (-0.5, 1, 0), (1, 2, 1), BLACK)]
zombie.props['PrimaryPart'] = (REF, torso)
RIGHT, LEFT, FLAT = (0, 0, 1, 0, 1, 0, -1, 0, 0), (0, 0, -1, 0, 1, 0, 1, 0, 0), (-1, 0, 0, 0, 0, 1, 0, 1, 0)   # the joints of the classic body
def joint(name, part, t, a, b): node('Motor6D', name, torso, Part0=(REF, torso), Part1=(REF, part), C0=(CFRAME, (t, a)), C1=(CFRAME, (t, b)))
joint('Neck', head, FLAT, (0, 1, 0), (0, -0.6, 0))
joint('Right Shoulder', arms[0], RIGHT, (1, 0.5, 0), (-0.5, 0.5, 0)); joint('Left Shoulder', arms[1], LEFT, (-1, 0.5, 0), (0.5, 0.5, 0))
joint('Right Hip', legs[0], RIGHT, (1, -1, 0), (0.5, 1, 0)); joint('Left Hip', legs[1], LEFT, (-1, -1, 0), (-0.5, 1, 0))
for side in (-1, 1):
    eye = limb('Eye', (side * 0.28, 4.7, -0.6), (0.26, 0.26, 0.1), 1004); eye.props.update(Material=(ENUM, 288), CanCollide=(BOOL, False))
    node('Weld', 'Weld', head, Part0=(REF, head), Part1=(REF, eye), C0=(CFRAME, (turn(2), (side * 0.28, 0.1, -0.6))))
node('Humanoid', 'Humanoid', zombie, WalkSpeed=(FLOAT, 9.0), MaxHealth=(FLOAT, 100.0), Health_XML=(FLOAT, 100.0))

# ---- The rules ----
service = node('ServerScriptService', 'ServerScriptService', None)
script('Rules', service, '''
local player = game.Players.LocalPlayer
game.Players.RespawnTime = 3
local stats = Instance.new("IntValue")
stats.Name = "leaderstats"
local kos = Instance.new("IntValue") kos.Name = "KOs" kos.Parent = stats
local waves = Instance.new("IntValue") waves.Name = "Wave" waves.Parent = stats
stats.Parent = player

local function protect(character)   -- nobody can hurt you in the first seconds
	local shield = Instance.new("ForceField", character)
	game:GetService("Debris"):AddItem(shield, 4)
end
player.CharacterAdded:connect(protect)

local original = workspace.Town:clone()
local model = game.ServerStorage.Zombie
local hint = Instance.new("Hint", workspace)
local alive = 0

local function near(position)
	local character = player.Character
	local torso = character and character:findFirstChild("Torso")
	local humanoid = character and character:findFirstChild("Humanoid")
	if torso == nil or humanoid == nil or humanoid.Health <= 0 then return nil, nil end
	return torso, humanoid
end

-- Where to walk next. Two things are in the way: the lava, with a bridge in the middle, and the castles, with one gate each
local function inside(p) return math.abs(p.x) < 18 and math.abs(p.z) > 50 and math.abs(p.z) < 74 end
local function nextStop(here, there)
	if inside(here) and not inside(there) then return Vector3.new(0, 3, if here.z > 0 then 46 else -46) end
	if (here.z > 0) ~= (there.z > 0) or math.abs(here.z) < 13 then   -- over the bridge
		local side = if there.z > 0 then 1 else -1
		if math.abs(here.x) > 4 and math.abs(here.z) >= 13 then return Vector3.new(0, 3, -15 * side) end
		return Vector3.new(0, 3, 16 * side)
	end
	if inside(there) and not inside(here) then
		local side = if there.z > 0 then 1 else -1
		if math.abs(here.x) > 1.8 then return Vector3.new(0, 3, 46 * side) end
		return Vector3.new(0, 3, 55 * side)
	end
	return there
end

local function addZombie(number)
	local zombie = model:clone()
	local humanoid, torso = zombie.Humanoid, zombie.Torso
	humanoid.WalkSpeed = 8 + math.min(6, waves.Value) + number % 3
	zombie.Parent = workspace
	zombie:MoveTo(Vector3.new(-18 + (number * 13) % 37, 3, -42 - number % 2 * 5))
	alive = alive + 1
	local bite = 0
	local function hit(part)
		local torso, mine = near()
		if torso and part.Parent == torso.Parent and time() > bite and humanoid.Health > 0 then
			bite = time() + 0.8
			mine:TakeDamage(10)
		end
	end
	zombie["Left Arm"].Touched:connect(hit)
	zombie["Right Arm"].Touched:connect(hit)
	torso.Touched:connect(hit)
	humanoid.Died:connect(function()
		alive = alive - 1
		for _, part in zombie:children() do
			if part.Name == "Eye" then part:remove() end   -- too small to lie around
		end
		if humanoid:findFirstChild("creator") then kos.Value = kos.Value + 1 end
		wait(3)
		zombie:remove()
	end)
	spawn(function()
		wait(number * 0.15)
		local last, stuck = torso.Position, 0
		while zombie.Parent and humanoid.Health > 0 do
			local target = near()
			if target then
				local here = torso.Position
				humanoid:MoveTo(nextStop(here, target.Position))
				if (target.Position - here).magnitude < 4 then hit(target) end
				if (here - last).magnitude < 1 then stuck = stuck + 1 else stuck = 0 end
				if stuck >= 2 then humanoid.Jump = true end   -- rubble in the way
				last = here
			end
			wait(0.4)
		end
	end)
end

local function banner(text, seconds)
	local message = Instance.new("Message")
	message.Text = text
	message.Parent = workspace
	wait(seconds)
	message:remove()
end

wait(1)
banner("Blow up everything!", 2.5)
while true do
	waves.Value = waves.Value + 1
	local count = math.min(6, 1 + waves.Value)
	for i = 1, count do addZombie(i) end
	while alive > 0 do
		hint.Text = "Wave " .. waves.Value .. ": " .. alive .. " left"
		wait(0.3)
	end
	hint.Text = "Wave " .. waves.Value .. " done"
	if waves.Value % 2 == 0 then
		banner("The castles are back!", 2)
		workspace.Town:remove()
		local new = original:clone()
		new.Parent = workspace
		new:makeJoints()
	else
		banner("Well done!", 2)
	end
	wait(1.5)
end
''')

if __name__ == '__main__':
    roots = [ws, lighting, pack, storage, service]; size = write(roots, sys.argv[1]); n = [o for r in roots for o in r.walk()]
    print(len(n), 'objects,', sum(o.cls in ('Part', 'SpawnLocation') for o in n), 'parts,', size, 'bytes')
