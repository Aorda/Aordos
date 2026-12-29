--@name Test: nests table.sort forever
--@hidden
--@expect stack overflow
local app = {}
local function f() table.sort({ 3, 1, 2 }, function(a, b) f(); return a < b end) end
function app.start() f() end
return app
