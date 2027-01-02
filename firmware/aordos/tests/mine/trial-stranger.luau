--@name Test: a stranger
-- An app from the folder "mine", as Claude or a friend might have written it. What belongs to others must be closed to it
local n = 0
local function closed(what, f, ...) if pcall(f, ...) then error("stranger: " .. what .. " is open", 0) end n += 1 end
closed("the notes", files.load, "mine/notes/a.txt")
closed("the list of files", files.list, "mine")
closed("Claude's conversations", files.list, "mine/claude")
closed("other apps", files.save, "mine/other.luau", "return 1")
closed("system", files.load, "system/pong.luau")
closed("removing", files.remove, "mine/other.luau")
closed("joining a network", web.join, "a", "b")
closed("the list of networks", web.networks)
closed("looking for networks", web.scan)
closed("forgetting the network", web.leave)
closed("the key", web.setKey, "")
closed("using the key", web.request, { url = "https://api.anthropic.com/v1/messages", key = "claude" })
closed("messages from the PC", system.messages)
closed("the brightness", system.brightness, 0.1)
closed("the time zone", system.zone, 0)
closed("staying awake", system.stayAwake)
closed("the last error", system.lastError)
if keys ~= nil then error("stranger: keys are open", 0) end
local s = web.state()
if s.network or s.address or s.key ~= nil then error("stranger: the network's name is open", 0) end
for _, name in { "!web", "!shell" } do closed("saving as " .. name, system.save, name, "x") end
if system.load("network") or system.load("!network") or system.load("key") then error("stranger: what Aordos remembers is open", 0) end
if not files.save("own.txt", "mine") or files.load("own.txt") ~= "mine" then error("stranger: its own files do not work", 0) end
files.remove("own.txt")
print("stranger: " .. n .. " doors are closed")
return {}
