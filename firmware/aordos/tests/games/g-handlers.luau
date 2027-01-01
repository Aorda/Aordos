--@game
--@name Test: handlers that take away what has just arrived
--@hidden
--@expect handlers: ok
--@keeps-running
-- With GUARD=1 (games.ps1) the engine crashes if it still works with what a handler has removed
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
local wrong = {}
local function check(name, ok) if not ok then table.insert(wrong, name) end end
local Players = game:GetService("Players")
Players.RespawnTime = 0.2

-- two handlers, and the first one writes a new value: the second one still gets the old one
local text, seen = Instance.new("StringValue", workspace), {}
text.Changed:Connect(function(v) if #v > 50 then text.Value = "short" end end)
text.Changed:Connect(function(v) table.insert(seen, v) end)
text.Value = string.rep("abc", 40)
check("old text", #seen == 2 and seen[1] == "short" and seen[2] == string.rep("abc", 40))
local holder, name = Instance.new("ObjectValue", workspace), nil
holder.Changed:Connect(function(o) if o then o:Destroy() end end)
holder.Changed:Connect(function(o) if o then name = o.Name end end)
do local f = Instance.new("Folder", workspace) f.Name = "gone" holder.Value = f end
check("object", name == "gone")

-- a character that is sent away the moment it arrives, as old scripts did it
local sent = 0
local door = workspace.ChildAdded:Connect(function(m) if m.Name == "Player1" then sent += 1 m:Destroy() end end)
task.wait(1)
check("sent away", sent >= 2 and sent < 8)
door:Disconnect()
task.wait(0.5)
local me = Players.LocalPlayer
check("there after all", workspace:FindFirstChild("Player1") ~= nil and me.Character ~= nil)

-- a character that arrives without an arm
local arm = workspace.DescendantAdded:Connect(function(d) if d.Name == "Player1" and d:FindFirstChild("Left Arm") then d["Left Arm"]:Destroy() end end)
me.Character.Humanoid.Health = 0
task.wait(1)
arm:Disconnect()
check("without an arm", me.Character and me.Character.Humanoid.Health > 0 and not me.Character:FindFirstChild("Left Arm"))

-- a tool whose holder is emptied while he takes it
local function tool() local t = Instance.new("Tool") local h = Instance.new("Part") h.Name, h.Parent = "Handle", t return t end
local thief = workspace.DescendantAdded:Connect(function(d) if d.Name == "RightGrip" then d.Parent.Parent:ClearAllChildren() end end)
tool().Parent = me.Character
task.wait(0.5)
thief:Disconnect()

-- a backpack that is removed while it is being filled
tool().Parent = game.StarterPack
tool().Parent = game.StarterPack
local filled = 0
local thief2 = me.DescendantAdded:Connect(function(c) if c:IsA("Tool") then filled += 1 me:ClearAllChildren() end end)
if me.Character and me.Character.Parent then me.Character:Destroy() end
task.wait(1)
check("backpack", filled == 1)
thief2:Disconnect()
print(if #wrong == 0 then "handlers: ok" else "handlers: wrong: " .. table.concat(wrong, ", "))
