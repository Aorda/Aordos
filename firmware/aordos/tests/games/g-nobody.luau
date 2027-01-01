--@game
--@name Test: a game without a player
--@hidden
--@expect it goes on without him
--@keeps-running
-- The player is removed before the game has even told anybody of him, and some script still knows him
workspace.SignalBehavior = Enum.SignalBehavior.Immediate
local he = game.Players:FindFirstChild("Player1")
game.Players:ClearAllChildren()
task.wait(1)
print(if he.Parent == nil and not workspace:FindFirstChild("Player1") then "it goes on without him" else "he is still there")
