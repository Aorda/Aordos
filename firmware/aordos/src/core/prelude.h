// Luau that runs in every app before the app itself. It adds task, and the buttons that look the same everywhere.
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

-- The way home, for apps that fill the whole screen: a little planet in the top left corner. gray: 0 to 1
local PAPER, INK, PLANET = Color3.fromHex("#F5EFE1"), Color3.fromHex("#141828"), {}
for i, hex in { "#FFC93C", "#5DBB63", "#3F9BDC" } do PLANET[i] = Color3.fromHex(hex) end
function screen.homeButton(pressed, gray)
	local function tone(i, light) return if gray and gray > 0 then PLANET[i]:Lerp(Color3.new(light, light, light), gray) else PLANET[i] end
	screen.alpha(if pressed then 0.6 else 0.35)
	screen.rect(20, 22, 54, 54, INK, 17)
	screen.alpha(1)
	screen.rect(39, 32, 7, 14, tone(1, 0.95), 2)
	screen.circle(47, 53, 12, tone(2, 0.6))
	screen.circle(43, 56, 4.5, tone(3, 0.5))
end
function screen.onHomeButton(x, y) return x < 92 and y < 92 end
-- A button: text in the middle, darker while a finger is on it
function screen.button(text, x, y, width, height, color, pressed)
	screen.alpha(0.35)
	screen.rect(x, y + 5, width, height, INK, 20)
	screen.alpha(1)
	local down = if pressed then 4 else 0
	screen.rect(x, y + down, width, height, if pressed then color:Lerp(INK, 0.15) else color, 20)
	screen.text(text, x + width / 2, y + down + height / 2 - 16, PAPER, "normal", "center")
end

-- web.fetch(options) waits for the answer, inside task.spawn
function web.fetch(options)
	local answer
	web.request(options, function(a) answer = a end)
	while not answer do task.wait() end
	return answer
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
