--@name Test: task functions
--@hidden
--@expect tasks ok 0.5 a b
--@keeps-running
local app = {}
function app.start()
	local order = {}
	task.delay(0.2, function(x) table.insert(order, x) end, "b")
	task.spawn(function(x) table.insert(order, x); local t = task.wait(0.5); print("tasks ok", string.format("%.1f", t), table.concat(order, " ")) end, "a")
	local never = task.delay(0.1, function() error("cancel did not work") end)
	task.cancel(never)
end
return app
