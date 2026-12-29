--@name Test: nests pcall forever
--@hidden
--@expect deepest
local app, depth = {}, 0
local function f() depth += 1; local ok, m = pcall(f); if not ok then error(m, 0) end end
function app.start() local ok, m = pcall(f); error("deepest " .. depth .. ": " .. tostring(m)) end
return app
