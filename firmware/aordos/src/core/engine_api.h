// The "engine" library: lets an Aordos app run a game and draw around it.
#pragma once
struct lua_State;
namespace engine_api {
void add(lua_State *L);
void close();      // the app closes, so its game does too
void pictureTook(unsigned us);   // the whole picture, without waiting for the screen
}
