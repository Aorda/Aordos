--@name Test: error in update
--@hidden
--@expect went wrong after a second
local app, t = {}, 0
function app.update(dt) t += dt; if t > 1 then error("went wrong after a second") end end
function app.draw() screen.clear(Color3.new(0, 0.4, 0)) end
return app
