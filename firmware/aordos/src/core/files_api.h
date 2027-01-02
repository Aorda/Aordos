// The library "files" for apps. Every app has a folder of its own, mine/ID. Only Aordos' own apps see all of "mine".
#pragma once
struct lua_State; struct App;
namespace files_api { void add(lua_State *L, const App &app); }
