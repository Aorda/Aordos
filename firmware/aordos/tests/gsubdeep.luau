--@name Test: nests string.gsub forever
--@hidden
--@expect stack overflow
local app = {}
local function f() return (string.gsub("aaaa", "a", function() return f() end)) end
function app.start() f() end
return app
