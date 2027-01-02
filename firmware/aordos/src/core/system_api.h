// The newer half of the library "system": shared Luau files, the keyboard, messages, timers, the light and the time zone.
#pragma once
struct lua_State; struct App;
namespace system_api {
void begin();                     // sets the light as it was
void add(lua_State *L, const App &app);   // "system" must be there already
}
