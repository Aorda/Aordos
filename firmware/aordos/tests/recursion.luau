--@name Test: calls itself forever
--@hidden
--@expect needs more than its 2 MB
local app = {}
local function f(n) return 1 + f(n + 1) end
function app.start() f(1) end
return app
