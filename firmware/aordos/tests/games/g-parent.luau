--@game
--@name Test: scripts that move objects while they move
--@hidden
--@expect everybody has one parent
--@keeps-running
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
local function folder(name) local f = Instance.new("Folder", workspace) f.Name = name return f end
local a, b, c = folder("a"), folder("b"), folder("c")
local good = true
local function places(o) local n = 0 for _, f in { a, b, c } do for _, k in f:GetChildren() do if k == o then n += 1 end end end return n end
for _, event in { "ChildRemoved", "DescendantRemoving" } do
	local o = Instance.new("Part", a)
	local link = a[event]:Connect(function(x) if x.Parent ~= c then x.Parent = c end end)
	pcall(function() o.Parent = b end)
	link:Disconnect()
	if places(o) ~= 1 or not o.Parent or not table.find(o.Parent:GetChildren(), o) then good = false print(event, places(o), o.Parent) end
	o:Destroy()
	if places(o) ~= 0 then good = false print(event, "left", places(o)) end
end
-- Into something that goes away meanwhile
local o = Instance.new("Part", a)
a.ChildRemoved:Once(function() b:Destroy() end)
pcall(function() o.Parent = b end)
-- The game itself stays
pcall(function() game:Destroy() end)
pcall(function() game.Parent = c end)
task.wait(0.2)
print(if good and workspace.Parent == game then "everybody has one parent" else "somebody has two parents")
