--@name Test: cannot change shared tables
--@hidden
--@expect readonly
local app = {}
function app.start() screen.clear = nil end
return app
