--@name Test: endless loop
--@hidden
--@expect busy for more than 2 seconds
local app = {}
function app.update() while true do end end
return app
