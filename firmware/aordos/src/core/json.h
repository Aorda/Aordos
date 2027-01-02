// JSON for apps: json.encode(value), json.decode(text), json.null, json.list(table)
#pragma once
struct lua_State;
namespace json { void add(lua_State *L); }
