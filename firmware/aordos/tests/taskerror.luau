--@name Test: error inside a task
--@hidden
--@expect broken task
local app = {}
function app.start() task.delay(0.3, function() error("broken task") end) end
return app
