--@name Test: syntax mistake
--@hidden
--@expect :5: Expected identifier
local app = {}
local x = = 5
return app
