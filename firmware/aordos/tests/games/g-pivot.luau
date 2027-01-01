--@game
--@name Test: a model that empties itself while it moves
--@hidden
--@expect survived: 0 parts, nil nil
--@keeps-running
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
local source = Instance.new("Model")
for _ = 1, 40 do Instance.new("Part", source).Anchored = true end
local m = source:Clone()
m.Parent = workspace
m:GetChildren()[1]:GetPropertyChangedSignal("CFrame"):Connect(function() m:ClearAllChildren() end)
for _ = 1, 120 do -- until Luau has forgotten the other parts
	table.create(2000, 0)
	task.wait()
end
m:PivotTo(CFrame.new(0, 50, 0))
-- The world itself has no copy. Once this copied the whole level
print("survived: " .. #m:GetChildren() .. " parts,", workspace:Clone(), game:Clone())
