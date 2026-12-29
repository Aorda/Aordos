--@name Test: endless loop that hides errors
--@hidden
--@expect busy for more than 2 seconds
local app = {}
function app.update() while true do pcall(function() while true do end end) end end
return app
