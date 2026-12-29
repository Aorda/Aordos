// Luau that runs in every app before the app itself. It adds task.
static const char PRELUDE[] = R"LUAU(
task = {}
local waiting, now = {}, 0
local function resume(thread, ...)
	local ok, result = coroutine.resume(thread, ...)
	if not ok then error(result, 0) end
	if coroutine.status(thread) == "suspended" then
		table.insert(waiting, { thread = thread, since = now, at = now + (if type(result) == "number" then result else 0) })
	end
end
function task.spawn(f, ...)
	local thread = if type(f) == "thread" then f else coroutine.create(f)
	resume(thread, ...)
	return thread
end
function task.delay(seconds, f, ...)
	local thread, arguments = coroutine.create(f), table.pack(...)
	table.insert(waiting, { thread = thread, since = now, at = now + (seconds or 0), arguments = arguments })
	return thread
end
function task.defer(f, ...) return task.delay(0, f, ...) end
function task.cancel(thread)
	for i = #waiting, 1, -1 do
		if waiting[i].thread == thread then table.remove(waiting, i) end
	end
end
function task.wait(seconds)
	if not coroutine.isyieldable() then error("task.wait only works inside task.spawn or task.delay", 2) end
	return coroutine.yield(seconds or 0)
end

return function(dt)
	now += dt
	if #waiting == 0 then return end
	local due = {}
	for i = #waiting, 1, -1 do
		if waiting[i].at <= now then table.insert(due, table.remove(waiting, i)) end
	end
	table.sort(due, function(a, b) return a.at < b.at end)
	for _, w in due do
		if w.arguments then resume(w.thread, table.unpack(w.arguments, 1, w.arguments.n)) else resume(w.thread, now - w.since) end
	end
end
)LUAU";
