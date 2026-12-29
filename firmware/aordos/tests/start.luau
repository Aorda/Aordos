--@name Test: error in start
--@hidden
--@expect attempt to index nil
local app = {}
function app.start() local a = nil; print(a.b) end
return app
