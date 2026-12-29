--@name Test: endless loop in stop
--@hidden
--@expect busy for more than 2 seconds
--@keeps-running
local app = {}
function app.start() system.home() end
function app.stop() while true do end end
return app
