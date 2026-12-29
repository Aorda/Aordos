--@game
--@name Test: endless loop in a game
--@hidden
--@expect busy for more than 2 seconds
--@keeps-running
print("before")
while true do end
