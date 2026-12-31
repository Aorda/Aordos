--@name Test: storage
--@expect storage ok
--@keeps-running
-- Saves so often that one block (4,096 small entries) gets full and Aordos has to tidy its storage, and checks that nothing gets lost or mixed up
local app = {}
local n = 0

function app.start()
	assert(system.save("text", "Grüße, ünïcode") and system.load("text") == "Grüße, ünïcode", "text")
	assert(system.save("yes", true) and system.load("yes") == true, "boolean")
	assert(system.save("no", false) and system.load("no") == false, "false")
	assert(system.save("number", -0.125) and system.load("number") == -0.125, "number")
	assert(system.save("long", string.rep("x", 999)) and #system.load("long") == 999, "long text")
	assert(not pcall(system.save, "long", string.rep("x", 1000)), "too long")
	assert(not pcall(system.save, "table", {}), "table")
	assert(not pcall(system.save, "", 1) and not pcall(system.save, string.rep("n", 25), 1), "bad names")
	assert(system.load("never saved") == nil, "nothing there")
	system.save("gone", 5)
	system.save("gone", nil)
	assert(system.load("gone") == nil, "forgotten")
end

function app.update()
	if n >= 4300 then return end
	for _ = 1, 100 do
		n += 1
		assert(system.save("counter", n), "could not save " .. n)
	end
	if n == 4300 then
		assert(system.load("counter") == 4300 and system.load("text") == "Grüße, ünïcode" and #system.load("long") == 999, "lost something")
		for _, name in { "text", "yes", "no", "number", "long", "counter" } do system.save(name, nil) end
		print("storage ok")
	end
end

return app
