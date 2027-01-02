#include "files_api.h"
#include <Luau.h>
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "apps.h"
#include "files.h"

namespace files_api {
static bool trusted = false; static char own[24];

// "notes.txt" is mine/ID/notes.txt. Aordos' own apps may also say mine/... and, only for reading, system/...
static const char *path(lua_State *L, int i, bool writing, char (&to)[files::LONGEST]) {
  const char *name = luaL_optstring(L, i, ""); const bool system = !strncmp(name, "system", 6) && (!name[6] || name[6] == '/'), mine = !strncmp(name, "mine", 4) && (!name[4] || name[4] == '/');
  if (strstr(name, "..") || strchr(name, '\\') || name[0] == '/' || strlen(name) > 50) luaL_error(L, "this is no name for a file: '%.60s'", name);
  for (const char *s = name; *s; s++) if ((unsigned char)*s < 32) luaL_error(L, "the name of a file cannot have such characters");
  if (system || mine) { if (!trusted) luaL_error(L, "this app can only use its own files"); if (system && writing) luaL_error(L, "the folder system belongs to Aordos"); snprintf(to, sizeof to, "%s", name); }
  else snprintf(to, sizeof to, "%s%s%s", own, *name ? "/" : "", name);
  return to;
}
static bool isApp(const char *name) { const char *dot = strrchr(name, '.'); return !strncmp(name, "mine/", 5) && !strchr(name + 5, '/') && dot && (!strcmp(dot, ".luau") || !strcmp(dot, ".rbxl")); }
static int answer(lua_State *L, bool ok) { lua_pushboolean(L, ok); if (ok) return 1; lua_pushstring(L, files::why()); return 2; }
static const size_t MOST = 400 * 1024;

static int load(lua_State *L) {
  char p[files::LONGEST]; size_t n; path(L, 1, false, p);
  if (!files::sizeOf(p, n)) { lua_pushnil(L); lua_pushstring(L, files::why()); return 2; }
  if (n > MOST) { lua_pushnil(L); lua_pushstring(L, "it is too large to be read at once"); return 2; }
  void *room = lua_newuserdata(L, n + 1);                // first, because a lack of memory would jump away and lose what was loaded
  char *t = files::load(p, n); if (!t) { lua_pushnil(L); lua_pushstring(L, files::why()); return 2; }
  memcpy(room, t, n); hw::slowFree(t); lua_pushlstring(L, (char *)room, n); return 1;
}
static int save(lua_State *L) {
  char p[files::LONGEST]; size_t n; path(L, 1, true, p); const char *s = luaL_checklstring(L, 2, &n);
  const bool ok = files::save(p, s, n); if (ok && isApp(p)) { apps::stored(p); apps::change(); }
  return answer(L, ok);
}
static int remove(lua_State *L) { char p[files::LONGEST]; path(L, 1, true, p); const bool ok = files::remove(p); if (ok && isApp(p)) apps::change(); return answer(L, ok); }
static int size(lua_State *L) { char p[files::LONGEST]; size_t n; if (files::sizeOf(path(L, 1, false, p), n)) lua_pushnumber(L, (double)n); else lua_pushnil(L); return 1; }
static int list(lua_State *L) {
  char p[files::LONGEST]; path(L, 1, false, p);
  files::Item *items = (files::Item *)lua_newuserdata(L, 200 * sizeof(files::Item)); const int n = files::list(p, items, 200);
  lua_newtable(L);
  for (int i = 0; i < n; i++) {
    lua_newtable(L); lua_pushstring(L, items[i].name); lua_setfield(L, -2, "name"); lua_pushnumber(L, (double)items[i].size); lua_setfield(L, -2, "size");
    lua_pushboolean(L, items[i].isFolder); lua_setfield(L, -2, "folder"); lua_rawseti(L, -2, i + 1);
  }
  return 1;
}
void add(lua_State *L, const App &app) {
  trusted = apps::trusted(app); snprintf(own, sizeof own, "mine/%s", app.id);
  static const luaL_Reg F[] = { { "load", load }, { "save", save }, { "remove", remove }, { "size", size }, { "list", list }, { nullptr, nullptr } };
  luaL_register(L, "files", F); lua_pop(L, 1);
}
}
