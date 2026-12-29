--@name Test: eats all memory
--@hidden
--@expect needs more than its 2 MB
local app, all = {}, {}
function app.update() while true do table.insert(all, string.rep("x", 1000) .. #all) end end
return app
