// The library "keys", only for the app Shortcuts: no other app may press keys on the PC.
#pragma once
struct lua_State; struct App;
namespace keys_api { void add(lua_State *L, const App &app); }
