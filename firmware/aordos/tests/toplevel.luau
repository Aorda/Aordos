--@name Test: endless loop outside any function
--@hidden
--@expect busy for more than 2 seconds
local n = 0
while true do n += 1 end
