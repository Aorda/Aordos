#include "types.h"
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"

namespace types {

void newType(lua_State *L, Tag tag, const char *name, const Function *meta) {
  lua_newtable(L);
  for (; meta && meta->name; meta++) { lua_pushcfunction(L, meta->f, meta->name); lua_setfield(L, -2, meta->name); }
  lua_pushstring(L, name); lua_setfield(L, -2, "__type");
  lua_pushstring(L, "This type is locked"); lua_setfield(L, -2, "__metatable");
  lua_setreadonly(L, -1, true);
  lua_setuserdatametatable(L, tag);
}
void *check(lua_State *L, int arg, Tag tag, const char *name) {
  void *p = lua_touserdatatagged(L, arg, tag);
  if (!p) luaL_typeerror(L, arg, name);
  return p;
}
void wrongMember(lua_State *L, const char *type, const char *key) { luaL_error(L, "%s is not a valid member of %s", key, type); }

void pushColor3(lua_State *L, Color3 c) { *(Color3 *)lua_newuserdatataggedwithmetatable(L, sizeof(Color3), COLOR3) = c; }
Color3 toColor3(lua_State *L, int arg) { return *(Color3 *)check(L, arg, COLOR3, "Color3"); }

static float number(lua_State *L, int i) { return (float)luaL_optnumber(L, i, 0); }
static int colorNew(lua_State *L) { pushColor3(L, { number(L, 1), number(L, 2), number(L, 3) }); return 1; }
static int colorRGB(lua_State *L) { pushColor3(L, { number(L, 1) / 255, number(L, 2) / 255, number(L, 3) / 255 }); return 1; }
static int colorHSV(lua_State *L) {
  float h = number(L, 1) * 6, s = number(L, 2), v = number(L, 3);
  auto part = [&](float n) { float k = fmodf(n + h, 6); return v - v * s * fmaxf(0, fminf(fminf(k, 4 - k), 1)); };
  pushColor3(L, { part(5), part(3), part(1) });
  return 1;
}
static int colorHex(lua_State *L) {
  const char *s = luaL_checkstring(L, 1); if (*s == '#') s++;
  char *end; long v = strtol(s, &end, 16);
  if (*end || (strlen(s) != 6 && strlen(s) != 3)) luaL_error(L, "Color3.fromHex needs a colour like \"#F28C28\"");
  if (strlen(s) == 3) v = (v >> 8 & 15) * 0x110000 | (v >> 4 & 15) * 0x1100 | (v & 15) * 0x11;
  pushColor3(L, { (v >> 16 & 255) / 255.0f, (v >> 8 & 255) / 255.0f, (v & 255) / 255.0f });
  return 1;
}
static int colorIndex(lua_State *L) {
  Color3 *c = (Color3 *)lua_touserdatatagged(L, 1, COLOR3); const char *k = luaL_checkstring(L, 2);
  if (c && k[0] && !k[1]) {
    if (*k == 'R' || *k == 'r') { lua_pushnumber(L, c->r); return 1; }
    if (*k == 'G' || *k == 'g') { lua_pushnumber(L, c->g); return 1; }
    if (*k == 'B' || *k == 'b') { lua_pushnumber(L, c->b); return 1; }
  }
  wrongMember(L, "Color3", k);
}
static int colorCall(lua_State *L) {
  Color3 c = toColor3(L, 1); const char *k = lua_namecallatom(L, nullptr);
  if (!strcmp(k, "Lerp")) { Color3 d = toColor3(L, 2); float t = (float)luaL_checknumber(L, 3); pushColor3(L, { c.r + (d.r - c.r) * t, c.g + (d.g - c.g) * t, c.b + (d.b - c.b) * t }); return 1; }
  if (!strcmp(k, "ToHSV")) {
    float v = fmaxf(c.r, fmaxf(c.g, c.b)), d = v - fminf(c.r, fminf(c.g, c.b)), h = d <= 0 ? 0 : v == c.r ? fmodf((c.g - c.b) / d + 6, 6) : v == c.g ? (c.b - c.r) / d + 2 : (c.r - c.g) / d + 4;
    lua_pushnumber(L, h / 6); lua_pushnumber(L, v > 0 ? d / v : 0); lua_pushnumber(L, v); return 3;
  }
  if (!strcmp(k, "ToHex")) { auto b = [](float f) { return (int)(fmaxf(0, fminf(f, 1)) * 255 + 0.5f); }; char s[8]; snprintf(s, sizeof s, "%02x%02x%02x", b(c.r), b(c.g), b(c.b)); lua_pushstring(L, s); return 1; }
  wrongMember(L, "Color3", k);
}
static int colorEq(lua_State *L) { Color3 a = toColor3(L, 1), b = toColor3(L, 2); lua_pushboolean(L, a.r == b.r && a.g == b.g && a.b == b.b); return 1; }
static int colorText(lua_State *L) { Color3 c = toColor3(L, 1); char s[64]; snprintf(s, sizeof s, "%g, %g, %g", c.r, c.g, c.b); lua_pushstring(L, s); return 1; }

static int exactClock(lua_State *L) { lua_pushnumber(L, hw::seconds()); return 1; }   // Luau's own only counts in steps of 10 ms here

void add(lua_State *L) {
  lua_getglobal(L, "os"); lua_pushcfunction(L, exactClock, "clock"); lua_setfield(L, -2, "clock"); lua_pop(L, 1);
  static const Function META[] = { { "__index", colorIndex }, { "__namecall", colorCall }, { "__eq", colorEq }, { "__tostring", colorText }, { nullptr, nullptr } };
  newType(L, COLOR3, "Color3", META);
  static const luaL_Reg COLOR[] = { { "new", colorNew }, { "fromRGB", colorRGB }, { "fromHSV", colorHSV }, { "fromHex", colorHex }, { nullptr, nullptr } };
  luaL_register(L, "Color3", COLOR); lua_pop(L, 1);
}

}
