--@name Test: json
--@expect json: all 31 checks are good
local n = 0
local function same(a, b)
	if type(a) ~= type(b) then return false end
	if type(a) ~= "table" then return a == b end
	for k, v in a do if not same(v, b[k]) then return false end end
	for k in b do if a[k] == nil then return false end end
	return true
end
local function check(ok, what) if not ok then error("json: " .. what, 0) end n += 1 end
for _, v in { 0, -1, 1.5, 1e15, 123456789, 0.1, true, false, "", "a\"b\\c\n\t\r\0\1", "è ğ ş € 😀", {}, { 1, 2, 3 }, { a = { b = { c = "d" } } } } do check(same(json.decode(json.encode(v)), v), "there and back: " .. tostring(v)) end
check(json.encode(json.list({})) == "[]", "an empty list")
check(json.encode({}) == "{}", "an empty object")
check(json.encode(json.decode("[]")) == "[]", "an empty list stays a list")
check(json.encode(json.decode('{"a":[],"b":{}}')) ~= "", "both inside")
check(json.decode("null") == json.null and json.encode(json.null) == "null", "null")
check(json.decode('"\\u00e9\\ud83d\\ude00\\/"') == "é😀/", "letters as numbers")
for _, s in { "", "{", "[1,", '{"a"}', "nul", "01x", '"abc', '{"a":1,}x', '["\\u12"]' } do
	local v, why = json.decode(s)
	check(v == nil and type(why) == "string", "this is no JSON: " .. s)
end
check(json.decode(string.rep("[", 500)) == nil, "too deep")
local circle = {}
circle.a = circle
check(not pcall(json.encode, circle), "a circle")
print("json: all " .. n .. " checks are good")
error("finished", 0)
