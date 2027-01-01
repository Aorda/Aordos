#include "engine_api.h"
#include <Luau.h>
#include <stdio.h>
#include <string.h>
#include "../engine/game.h"
#include "../engine/place/source.h"
#include "../hw/hw.h"
#include "apps.h"
#include "gfx.h"
#include "icons.h"
#include "shell.h"
#include "vm.h"

namespace engine_api {
using namespace engine;

// A large level takes some seconds. Meanwhile the screen shows the game's colour and icon, as Worlds does just before, and a bar
static App *opening = nullptr; static uint32_t drawnAt = 0;
static char played[sizeof(App::id)] = "";   // the pictures of its icon take 50 KB, and there are many games
static void forgetIcon() { if (App *a = played[0] ? apps::find(played) : nullptr) icons::forget(*a); }
static void tell(float done) {
  hw::alive();
  if ((int32_t)(hw::millis() - drawnAt) < 120) return;
  drawnAt = hw::millis();
  gfx::area(0, 0, hw::W, hw::H); gfx::clear(opening->color); icons::draw(*opening, 340, 180, 120);
  const gfx::Color paper = gfx::rgb(245, 239, 225);
  gfx::setAlpha(0.3f); gfx::rect(300, 348, 200, 10, paper, 5); gfx::setAlpha(1); gfx::rect(300, 348, 10 + 190 * done, 10, paper, 5);
  hw::show();
}
static int open(lua_State *L) {
  App *a = apps::find(luaL_checkstring(L, 1));
  if (!a || !a->game) luaL_error(L, "there is no game called '%s'", lua_tostring(L, 1));
  char error[300]; Content c; const uint32_t began = hw::millis(), left = Vm::haltClock();   // the app is not to blame for how long this takes
  opening = a; drawnAt = began + 130;   // what opens at once shows no bar
  bool ok = apps::load(*a, c, error, sizeof error);
  if (ok) {
    place::OnChip level;
    if (c.level[0] && !level.open(c.level)) { apps::unreadable(*a, error, sizeof error); ok = false; }
    else ok = game::open(a->name, c.source, c.size, error, sizeof error, c.level[0] ? &level : nullptr, tell);
    apps::giveBack(c);
  }
  Vm::goOn(left); snprintf(played, sizeof played, "%s", a->id); forgetIcon();
  if (ok) shell::log("[game] opened in %u ms", (unsigned)(hw::millis() - began));
  lua_pushboolean(L, ok);
  if (ok) return 1;
  lua_pushstring(L, error);
  return 2;
}
void pictureTook(unsigned us) { game::pictureTook(us); }
static int closeGame(lua_State *) { game::close(); forgetIcon(); return 0; }
static int update(lua_State *L) { game::update((float)luaL_checknumber(L, 1)); return 0; }
static int draw(lua_State *L) {   // draw(function): the function may draw shapes into the 3D picture, which is much faster
  game::render();
  if (lua_isfunction(L, 1)) {
    gfx::areaIn3D();
    lua_pushvalue(L, 1);
    int status = lua_pcall(L, 0, 0, 0);
    gfx::area(0, 0, 800, 480);
    if (status) lua_error(L);
  }
  game::show();
  return 0;
}
static int input(lua_State *L) {
  luaL_checktype(L, 1, LUA_TTABLE);
  static const char *const KINDS[] = { "touchDown", "touchMove", "touchUp", "keyDown", "keyUp" };
  Event e = {};
  lua_getfield(L, 1, "kind"); const char *k = luaL_checkstring(L, -1); int kind = 0;
  while (kind < 5 && strcmp(KINDS[kind], k)) kind++;
  if (kind == 5) luaL_error(L, "unknown kind of event '%s'", k);
  e.kind = (Event::Kind)kind;
  auto whole = [&](const char *f) { lua_getfield(L, 1, f); return (int)luaL_checknumber(L, -1); };
  if (kind < 3) {
    e.finger = whole("finger") - 1; e.x = whole("x"); e.y = whole("y");
    if (e.finger < 0 || e.finger > 4) luaL_error(L, "finger must be 1 to 5");
  } else { lua_getfield(L, 1, "key"); strncpy(e.key, luaL_checkstring(L, -1), sizeof e.key - 1); }
  game::input(e);
  return 0;
}
static int state(lua_State *L) {
  lua_newtable(L);
  auto number = [&](const char *k, double v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); };
  lua_pushboolean(L, game::running()); lua_setfield(L, -2, "running");
  if (const char *f = game::failure()) { lua_pushstring(L, f); lua_setfield(L, -2, "failure"); }
  float most = 100, h = game::health(most);
  if (h >= 0) { number("health", h); number("maxHealth", most); }
  const game::Controls &c = game::controls();
  if (c.stick) { number("stickX", c.stickX); number("stickY", c.stickY); number("knobX", c.knobX); number("knobY", c.knobY); }
  number("jumpX", game::JUMP_X); number("jumpY", game::JUMP_Y); number("jumpSize", game::JUMP_SIZE); number("stickSize", game::STICK_SIZE);
  lua_pushboolean(L, c.jumping); lua_setfield(L, -2, "jumping");
  number("messages", game::messages());
  bool small = false, held = false; char tool[40];
  if (const char *t = game::shownText(small)) { lua_pushstring(L, t); lua_setfield(L, -2, small ? "hint" : "text"); }   // Hint and Message objects
  lua_newtable(L);
  for (int i = 0; i < 9 && game::tool(i, tool, sizeof tool, held); i++) { lua_newtable(L); lua_pushstring(L, tool); lua_setfield(L, -2, "name"); lua_pushboolean(L, held); lua_setfield(L, -2, "held"); lua_rawseti(L, -2, i + 1); }
  lua_setfield(L, -2, "tools");
  lua_newtable(L);
  char name[40], value[40];
  for (int i = 0, n = game::stats(0, name, sizeof name, value, sizeof value); i < n && i < 6; i++) {
    game::stats(i, name, sizeof name, value, sizeof value);
    lua_newtable(L); lua_pushstring(L, name); lua_setfield(L, -2, "name"); lua_pushstring(L, value); lua_setfield(L, -2, "value"); lua_rawseti(L, -2, i + 1);
  }
  lua_setfield(L, -2, "stats");
  return 1;
}
static int message(lua_State *L) {   // text, isError
  bool error = false; const char *s = game::message(luaL_checkinteger(L, 1) - 1, error);
  if (!s) { lua_pushnil(L); return 1; }
  lua_pushstring(L, s); lua_pushboolean(L, error);
  return 2;
}
static int equip(lua_State *L) { game::equip(luaL_checkinteger(L, 1) - 1); return 0; }
static int numbers(lua_State *L) {
  game::Numbers n = game::numbers(); lua_newtable(L);
  auto number = [&](const char *k, double v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); };
  number("parts", n.parts); number("drawn", n.drawn); number("objects", n.objects); number("scriptMs", n.scriptMs); number("physicsMs", n.physicsMs); number("renderMs", n.renderMs); number("copyMs", n.copyMs);
  number("luauMemory", n.luauMemory); number("engineMemory", n.engineMemory);
  return 1;
}

void add(lua_State *L) {
  static const luaL_Reg ENGINE[] = { { "open", open }, { "close", closeGame }, { "update", update }, { "draw", draw }, { "input", input }, { "state", state }, { "message", message }, { "numbers", numbers }, { "equip", equip }, { nullptr, nullptr } };
  luaL_register(L, "engine", ENGINE); lua_pop(L, 1);
}
void close() { if (game::running()) game::close(); }

}
