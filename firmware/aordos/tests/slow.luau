--@name Test: slow but allowed
--@hidden
--@expect three slow pictures
--@keeps-running
-- Uses almost the whole time limit in every call. Aordos must not mistake that for a freeze.
local app, pictures = {}, 0
local function busy()
	local start = os.clock()
	while os.clock() - start < 1.7 do end
end
busy()
function app.start() busy() end
function app.update() busy() end
function app.draw()
	busy()
	pictures += 1
	if pictures == 3 then print("three slow pictures") end
end
return app
