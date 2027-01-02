--@name Test: everyday
--@expect everyday: all 41 checks are good
-- The commands that the everyday apps use, with good and with silly values
local n = 0
local function check(ok, what) if not ok then error("everyday: " .. what, 0) end n += 1 end
local function fails(what, f, ...) check(not pcall(f, ...), what .. " should be refused") end
-- files
check(files.save("a.txt", "one"), "save")
check(files.load("a.txt") == "one" and files.size("a.txt") == 3, "load")
check(files.save("a.txt", string.rep("x", 30000)) and #files.load("a.txt") == 30000, "a longer one over it")
check(files.save("deep/b.txt", "") and files.load("deep/b.txt") == "", "an empty file in a folder")
local names = {}
for _, f in files.list() do names[f.name] = f end
check(names["a.txt"] and names["a.txt"].size == 30000 and names.deep and names.deep.folder, "list")
check(files.remove("a.txt") and files.load("a.txt") == nil and files.size("a.txt") == nil, "remove")
files.remove("deep/b.txt")
files.remove("deep")
for _, bad in { "../x", "/x", "a\\b", "a\nb", string.rep("n", 60), "system/x.txt" } do fails("writing " .. bad, files.save, bad, "x") end
fails("reading above", files.load, "a/../../system/pong.luau")
-- web
for _, o in { {}, { url = "http://example.com" }, { url = "https://" }, { url = "https://a b" }, { url = "https://a\r\nX: y" }, { url = "https://a", headers = { ["a\r\nb"] = "c" } }, { url = "https://a", headers = { a = "b\r\nc" } }, { url = "https://a", method = "GET /\r\n" }, { url = "https://a:99999" }, { url = "https://example.com", key = "claude" }, { url = "https://a", line = 5 } } do fails("a request", web.request, o) end
fails("a key", web.setKey, "x")
check(web.cancel(12345) == false, "cancel")
check(type(web.state().online) == "boolean", "state")
-- the rest
check(keys == nil, "pressing keys on the PC is only for Shortcuts")
for _, s in { 0, -1, 0 / 0, 1e9 } do fails("a timer of " .. s, system.timer, s) end
local id = system.timer(1000, "test")
check(system.timers()[#system.timers()].text == "test", "timers")
check(system.cancelTimer(id) and not system.cancelTimer(id), "cancelTimer")
check(system.check("return 1") == true, "a good script")
local good, why = system.check("local = 1")
check(not good and string.match(why, "^1: "), "a bad script: " .. tostring(why))
fails("a library", system.library, "../pong")
fails("a library", system.library, "nothing")
local ui = system.library("ui")
check(system.library("ui") == ui and ui.length("èğ€") == 3 and #ui.wrap("one two three four", 9) == 3, "ui")
local e = ui.editor({ text = "a\nb" })
e:go(1, 2) e:type("x") e:key("enter") e:type("ş") e:key("backspace") e:key("backspace") e:key("down") e:key("right")
check(e:get() == "ax\nb" and e.line == 2 and e.at == 2, "editor: " .. e:get())
while e:undo() do end
check(e:get() == "a\nb", "undo")
print("everyday: all " .. n .. " checks are good")
error("finished", 0)
