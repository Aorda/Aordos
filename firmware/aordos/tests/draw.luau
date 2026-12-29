--@name Test: wrong argument in draw
--@hidden
--@expect invalid argument #1 to
local app = {}
function app.draw() screen.clear("red") end
return app
