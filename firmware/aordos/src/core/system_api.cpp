#include "system_api.h"
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "alerts.h"
#include "apps.h"
#include "compiler.h"
#include "files.h"
#include "keyboard.h"
#include "shell.h"
#include "storage.h"
#include "zone.h"

namespace system_api {
static bool trusted = false;
static void own(lua_State *L) { if (!trusted) luaL_error(L, "only Aordos' own apps may do this"); }

static char *pending = nullptr;
// system.library("ui") runs system/lib/ui.luau once and gives what it returns
static int library(lua_State *L) {
  const char *name = luaL_checkstring(L, 1); char path[files::LONGEST]; lua_settop(L, 1);
  for (const char *s = name; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9')) || s - name > 20) luaL_error(L, "there is no library called '%.30s'", name);
  lua_getfield(L, LUA_REGISTRYINDEX, "libraries"); if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, LUA_REGISTRYINDEX, "libraries"); }
  lua_getfield(L, 2, name); if (!lua_isnil(L, -1)) return 1;
  lua_pop(L, 1);
  snprintf(path, sizeof path, "system/lib/%s.luau", name); size_t n, size; const char *problem = nullptr;
  char *text = files::load(path, n); if (!text) luaL_error(L, "the library %s could not be read: %s. Connect Aordos to the PC and run: aordos.ps1 sync", name, files::why());
  char *code = compiler::compile(text, n, &size, &problem); hw::slowFree(text);
  if (!code) luaL_error(L, "%s: %s", name, problem);
  compiler::release(pending); pending = code;            // what follows may jump away. Then it is freed the next time
  char chunk[32]; snprintf(chunk, sizeof chunk, "=%s", name); const int bad = luau_load(L, chunk, code, size, 0);
  compiler::release(pending); pending = nullptr; if (bad) lua_error(L);
  lua_call(L, 0, 1); lua_pushvalue(L, -1); lua_setfield(L, 2, name);
  return 1;
}
static int keyboardShow(lua_State *L) { keyboard::show(lua_toboolean(L, 1)); return 0; }
static int keyboardHeight(lua_State *L) { lua_pushinteger(L, keyboard::height()); return 1; }

static int notify(lua_State *L) { alerts::show(luaL_checkstring(L, 1)); return 0; }
static int timer(lua_State *L) {
  const double s = luaL_checknumber(L, 1); luaL_argcheck(L, s >= 1 && s <= 30 * 24 * 3600, 1, "between a second and 30 days");
  const int id = alerts::timer(s, luaL_optstring(L, 2, "")); if (!id) luaL_error(L, "there are too many timers"); lua_pushinteger(L, id); return 1;
}
static int cancelTimer(lua_State *L) { lua_pushboolean(L, alerts::cancel(luaL_checkinteger(L, 1))); return 1; }
static int timers(lua_State *L) {
  const alerts::Timer *t; const int n = alerts::timers(t); lua_newtable(L);
  for (int i = 0; i < n; i++) { lua_newtable(L); lua_pushinteger(L, t[i].id); lua_setfield(L, -2, "id"); lua_pushnumber(L, fmax(0, t[i].due - hw::seconds())); lua_setfield(L, -2, "left"); lua_pushstring(L, t[i].text); lua_setfield(L, -2, "text"); lua_rawseti(L, -2, i + 1); }
  return 1;
}
static int messages(lua_State *L) {
  own(L); const alerts::Message *m; const int n = alerts::messages(m); lua_newtable(L);
  for (int i = 0; i < n; i++) { lua_newtable(L); lua_pushstring(L, m[i].text); lua_setfield(L, -2, "text"); if (m[i].at) { lua_pushnumber(L, (double)m[i].at); lua_setfield(L, -2, "at"); } lua_rawseti(L, -2, i + 1); }
  return 1;
}

static float light = 1, kept = 1;       // now, and what is remembered
static int brightness(lua_State *L) {
  if (!lua_isnoneornil(L, 1)) { own(L); light = (float)fmin(1, fmax(0.05, luaL_checknumber(L, 1))); hw::setBrightness(light); if (lua_toboolean(L, 2)) { kept = light; storage::save("!light", "light", &light, sizeof light); } }   // the second argument: remember it
  lua_pushnumber(L, light); return 1;
}
static int timeZone(lua_State *L) {
  if (!lua_isnoneornil(L, 1)) { own(L); const int m = luaL_checkinteger(L, 1); luaL_argcheck(L, m >= -720 && m <= 840, 1, "minutes from -720 to 840"); zone::set(m, lua_toboolean(L, 2)); }
  lua_pushinteger(L, zone::minutes()); lua_pushboolean(L, zone::summer()); return 2;
}
// system.check(text): true, or false and what is wrong with this script, such as "12: Expected 'end'"
static int check(lua_State *L) {
  size_t n, size; const char *s = luaL_checklstring(L, 1, &n), *problem = nullptr; char *code = compiler::compile(s, n, &size, &problem);
  if (!code) { lua_pushboolean(L, 0); lua_pushstring(L, problem); return 2; }
  if (size && !code[0]) { char t[200]; const int k = size - 1 < sizeof t - 1 ? size - 1 : sizeof t - 1; memcpy(t, code + 1, k); t[k] = 0; compiler::release(code); lua_pushboolean(L, 0); lua_pushstring(L, t[0] == ':' ? t + 1 : t); return 2; }   // a compiler that found a mistake gives a zero and the message
  compiler::release(code); lua_pushboolean(L, 1); return 1;
}
static int lastError(lua_State *L) { own(L); const char *id, *text = shell::lastError(id); if (!id[0]) return 0; lua_pushstring(L, id); lua_pushstring(L, text); return 2; }
static int stayAwake(lua_State *L) { own(L); shell::stayAwake(); return 0; }
static int rest(lua_State *) { shell::rest(); return 0; }

void begin() { size_t n; const uint8_t *v = storage::load("!light", "light", n); if (v && n == 4) memcpy(&light, v, 4); if (!(light >= 0.05f && light <= 1)) light = 1; kept = light; hw::setBrightness(light); }
void add(lua_State *L, const App &app) {
  if (light != kept) { light = kept; hw::setBrightness(light); }   // the app before may have dimmed it
  trusted = apps::trusted(app);
  static const luaL_Reg F[] = { { "library", library }, { "keyboard", keyboardShow }, { "keyboardHeight", keyboardHeight }, { "notify", notify }, { "timer", timer }, { "cancelTimer", cancelTimer }, { "timers", timers },
    { "messages", messages }, { "brightness", brightness }, { "zone", timeZone }, { "check", check }, { "lastError", lastError }, { "stayAwake", stayAwake }, { "rest", rest }, { nullptr, nullptr } };
  luaL_register(L, "system", F); lua_pop(L, 1);
}
}
