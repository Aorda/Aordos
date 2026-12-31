// The 'stage' library: 3D scenes for apps, at full size and with smooth edges. The home screen uses it.
#pragma once
struct lua_State;

namespace stage_api {
void add(lua_State *L);
void close();        // gives back all memory; called when the app closes
}
