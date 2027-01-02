// The internet for apps: requests over HTTPS, and the Wi-Fi that Aordos remembers. The library "web" in Luau.
#pragma once
#include <stddef.h>
#include <stdint.h>
struct lua_State;
struct App;

namespace web {
void begin();                                           // joins the network that was used last
void step();                                            // for every picture, also when no app runs
void add(lua_State *L, const App &app);
void deliver(lua_State *L);                             // tells the app what has arrived. Inside a protected call
void close();                                           // the app closes: its requests are forgotten
bool useNetwork(const char *name, const char *password);   // and remembers it. An empty name forgets it
bool keepKey(const char *key);                          // the key for Claude. Apps can never read it
bool hasKey();
bool pretend();                                         // for tests: Claude's answers come from the PC instead
void pretend(bool on);
}
