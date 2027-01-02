#include "host.h"
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "compiler.h"
#include "engine_api.h"
#include "files.h"
#include "files_api.h"
#include "icons.h"
#include "json.h"
#include "keys_api.h"
#include "pictures.h"
#include "shell.h"
#include "stage_api.h"
#include "storage.h"
#include "system_api.h"
#include "types.h"
#include "vm.h"
#include "web.h"

namespace host {

Frame frame;
static Vm vm;                    // the app's Luau space
static lua_State *T = nullptr;   // the thread it runs on
static App *app = nullptr;
static int handlerRef, dispatchRef, appRef, stepRef;
static char errorText[700];
static char *prelude = nullptr; static size_t preludeSize = 0;

size_t memoryUsed() { return vm.memoryUsed(); }

// ---- What apps can use: screen ----
static gfx::Color color(lua_State *S, int i) {
  types::Color3 v = types::toColor3(S, i);
  auto part = [](float f) { return f <= 0 ? 0 : f >= 1 ? 255 : (int)(f * 255 + 0.5f); };
  return gfx::rgb(part(v.r), part(v.g), part(v.b));
}
static float num(lua_State *S, int i) { return (float)luaL_checknumber(S, i); }
static const char *const SIZES[] = { "small", "normal", "large", "huge", nullptr };
static const char *const ALIGNS[] = { "left", "center", "right", nullptr };

static int screenClear(lua_State *S) { gfx::clear(color(S, 1)); return 0; }
static int screenClip(lua_State *S) { if (gfx::isIn3D()) return 0; if (lua_isnoneornil(S, 1)) gfx::noClip(); else gfx::clip(num(S, 1), num(S, 2), num(S, 3), num(S, 4)); return 0; }
static int screenAlpha(lua_State *S) { gfx::setAlpha(num(S, 1)); return 0; }
static int screenRect(lua_State *S) { gfx::rect(num(S, 1), num(S, 2), num(S, 3), num(S, 4), color(S, 5), (float)luaL_optnumber(S, 6, 0)); return 0; }
static int screenCircle(lua_State *S) { gfx::circle(num(S, 1), num(S, 2), num(S, 3), color(S, 4)); return 0; }
static int screenAround(lua_State *S) { gfx::around(num(S, 1), num(S, 2), num(S, 3), color(S, 4)); return 0; }
static int screenHouse(lua_State *S) { gfx::house(num(S, 1), num(S, 2), num(S, 3), color(S, 4), color(S, 5)); return 0; }
static int screenLine(lua_State *S) { gfx::line(num(S, 1), num(S, 2), num(S, 3), num(S, 4), (float)luaL_optnumber(S, 6, 2), color(S, 5)); return 0; }
static int screenText(lua_State *S) {
  if (gfx::isIn3D()) luaL_error(S, "text can only be drawn after engine.draw");
  lua_settop(S, 6);   // luaL_tolstring adds a value, which must not land in the place of a missing argument
  size_t n; const char *s = luaL_tolstring(S, 1, &n);
  float x = num(S, 2), y = num(S, 3); gfx::Color c = color(S, 4);
  gfx::Size size = (gfx::Size)luaL_checkoption(S, 5, "normal", SIZES);
  int align = luaL_checkoption(S, 6, "left", ALIGNS);
  if (align) x -= gfx::textWidth(s, n, size) / (align == 1 ? 2.0f : 1.0f);
  gfx::text(s, n, x, y, c, size);
  return 0;
}
static int screenTextSize(lua_State *S) {
  lua_settop(S, 2);
  size_t n; const char *s = luaL_tolstring(S, 1, &n);
  gfx::Size size = (gfx::Size)luaL_checkoption(S, 2, "normal", SIZES);
  lua_pushinteger(S, gfx::textWidth(s, n, size)); lua_pushinteger(S, gfx::lineHeight(size));
  return 2;
}
static int screenIcon(lua_State *S) {
  if (gfx::isIn3D()) luaL_error(S, "icons can only be drawn after engine.draw");
  App *a = apps::find(luaL_checkstring(S, 1));
  if (!a) luaL_error(S, "there is no app called '%s'", lua_tostring(S, 1));
  icons::draw(*a, num(S, 2), num(S, 3), luaL_checkinteger(S, 4));
  return 0;
}

// ---- What apps can use: system ----
static int systemOpen(lua_State *S) {
  if (!shell::open(luaL_checkstring(S, 1), luaL_optstring(S, 2, nullptr))) luaL_error(S, "there is no app called '%s'", lua_tostring(S, 1));
  return 0;
}
static int systemHome(lua_State *) { shell::home(); return 0; }
static int systemClock(lua_State *S) {
  int64_t t = hw::clock();
  if (t) lua_pushnumber(S, (double)t); else lua_pushnil(S);
  return 1;
}
// system.save(name, value) keeps a string, number or boolean without power; nil forgets it. system.load(name) gets it back
static int systemSave(lua_State *S) {
  const char *name = luaL_checkstring(S, 1); char value[storage::LONGEST]; size_t n = 0;
  luaL_argcheck(S, name[0] && name[0] != '!' && strlen(name) <= 24, 1, "a name has 1 to 24 characters and does not begin with !");
  switch (lua_type(S, 2)) {
    case LUA_TNONE: case LUA_TNIL: break;
    case LUA_TBOOLEAN: value[0] = 'b'; value[1] = lua_toboolean(S, 2); n = 2; break;
    case LUA_TNUMBER: { double d = lua_tonumber(S, 2); value[0] = 'n'; memcpy(value + 1, &d, 8); n = 9; break; }
    case LUA_TSTRING: { size_t l; const char *s = lua_tolstring(S, 2, &l); if (l > sizeof value - 1) luaL_error(S, "a text can have up to %d characters", (int)sizeof value - 1); value[0] = 's'; memcpy(value + 1, s, l); n = l + 1; break; }
    default: luaL_error(S, "only texts, numbers and true or false can be saved, not a %s", luaL_typename(S, 2));
  }
  lua_pushboolean(S, storage::save(app->id, name, value, n));
  return 1;
}
static int systemLoad(lua_State *S) {
  size_t n; const uint8_t *v = storage::load(app->id, luaL_checkstring(S, 1), n);
  if (!v || n < 1) lua_pushnil(S);
  else if (v[0] == 'b') lua_pushboolean(S, n > 1 && v[1]);
  else if (v[0] == 'n' && n == 9) { double d; memcpy(&d, v + 1, 8); lua_pushnumber(S, d); }
  else lua_pushlstring(S, (const char *)v + 1, n - 1);
  return 1;
}
// system.notice(text, seconds) shows a short message above the app's building, from then on. system.notice() takes it back
static int systemNotice(lua_State *S) {
  char value[60]; double at = (double)hw::clock();
  if (lua_isnoneornil(S, 1) || !at) { storage::save(app->id, "!notice", nullptr, 0); return 0; }
  size_t n; const char *s = luaL_checklstring(S, 1, &n); at += luaL_optnumber(S, 2, 0);
  if (n > 40) n = 40;
  memcpy(value, &at, 8); memcpy(value + 8, s, n);
  storage::save(app->id, "!notice", value, 8 + n);
  return 0;
}
static void pushColor(lua_State *S, gfx::Color c) { types::pushColor3(S, { (c >> 11) / 31.0f, (c >> 5 & 63) / 63.0f, (c & 31) / 31.0f }); }
static int listApps(lua_State *S, bool games) {
  lua_newtable(S);
  for (int i = 0, k = 1; i < apps::count(); i++) {
    App *a = apps::at(i);
    if (a->hidden || a->game != games) continue;
    lua_newtable(S);
    lua_pushstring(S, a->id); lua_setfield(S, -2, "id");
    lua_pushstring(S, a->name); lua_setfield(S, -2, "name");
    pushColor(S, a->color); lua_setfield(S, -2, "color");
    if (a->by[0]) { lua_pushstring(S, a->by); lua_setfield(S, -2, "by"); }
    size_t n; double at, now = (double)hw::clock();
    if (const uint8_t *v = storage::load(a->id, "!notice", n)) { memcpy(&at, v, 8); if (now && now >= at) { lua_pushlstring(S, (const char *)v + 8, n - 8); lua_setfield(S, -2, "notice"); } }
    if (!strcmp(a->id, "system") && files::problem()) { lua_pushstring(S, "Files are missing"); lua_setfield(S, -2, "notice"); }
    lua_rawseti(S, -2, k++);
  }
  return 1;
}
static int systemApps(lua_State *S) { return listApps(S, false); }
static int systemGames(lua_State *S) { return listApps(S, true); }
static int systemInfo(lua_State *S) {
  lua_newtable(S);
  auto set = [&](const char *k, double v) { lua_pushnumber(S, v); lua_setfield(S, -2, k); };
  set("uptime", hw::millis() / 1000.0);
  set("fps", frame.fps); set("updateMs", frame.updateMs); set("drawMs", frame.drawMs);
  set("appMemory", vm.memoryUsed()); set("appMemoryLimit", MEMORY_LIMIT);
  set("slowMemory", hw::slowUsed()); set("slowMemoryTotal", hw::slowTotal());
  set("fastMemoryFree", hw::fastFree()); set("fastMemoryTotal", 512 * 1024);
  set("programSize", hw::programSize()); set("programSpace", hw::PROGRAM_SPACE);
  set("chipUsed", files::used()); set("chipSpace", files::total());
  if (const char *p = files::problem()) { lua_pushstring(S, p); lua_setfield(S, -2, "chipProblem"); }   // what is wrong with the files, and what to do
  return 1;
}
static int print(lua_State *S) {
  char line[200]; size_t k = 0;
  for (int i = 1, n = lua_gettop(S); i <= n && k < sizeof line - 1; i++) {
    k += snprintf(line + k, sizeof line - k, "%s%s", i > 1 ? " " : "", luaL_tolstring(S, i, nullptr));
    lua_pop(S, 1);
  }
  shell::log("[%s] %s", app->name, line);
  return 0;
}

static const luaL_Reg SCREEN[] = { { "clear", screenClear }, { "clip", screenClip }, { "alpha", screenAlpha }, { "rect", screenRect }, { "circle", screenCircle }, { "around", screenAround }, { "line", screenLine }, { "house", screenHouse },
  { "text", screenText }, { "textSize", screenTextSize }, { "icon", screenIcon }, { nullptr, nullptr } };
static const luaL_Reg SYSTEM[] = { { "open", systemOpen }, { "home", systemHome }, { "clock", systemClock }, { "apps", systemApps }, { "games", systemGames },
  { "info", systemInfo }, { "save", systemSave }, { "load", systemLoad }, { "notice", systemNotice }, { nullptr, nullptr } };

// ---- Calling the app ----
struct Call {
  enum What { LOAD, START, UPDATE, DRAW, INPUT, STOP } what;
  const char *code; size_t size;   // LOAD
  const char *argument;            // START
  float dt;                        // UPDATE
  const Event *event; int offsetY; // INPUT
};
static bool getMethod(lua_State *S, const char *name) {
  lua_getref(S, appRef); lua_rawgetfield(S, -1, name); lua_remove(S, -2);
  if (!lua_isnil(S, -1)) return true;
  lua_pop(S, 1);
  return false;
}
static void pushEvent(lua_State *S, const Event &e, int offsetY) {
  static const char *const KINDS[] = { "touchDown", "touchMove", "touchUp", "keyDown", "keyUp", "text" };
  lua_newtable(S);
  lua_pushstring(S, KINDS[e.kind]); lua_setfield(S, -2, "kind");
  if (e.kind <= Event::TOUCH_UP) {
    lua_pushinteger(S, e.finger + 1); lua_setfield(S, -2, "finger");
    lua_pushinteger(S, e.x); lua_setfield(S, -2, "x");
    lua_pushinteger(S, e.y - offsetY); lua_setfield(S, -2, "y");
  } else { lua_pushstring(S, e.key); lua_setfield(S, -2, e.kind == Event::TEXT ? "text" : "key"); }
}
// Everything that can fail happens in here, inside lua_pcall. C++ objects with destructors must stay
// out of these functions: Luau jumps over them when something goes wrong.
static int dispatch(lua_State *S) {
  const Call &c = *(const Call *)lua_tolightuserdata(S, 1);
  lua_settop(S, 0);
  switch (c.what) {
    case Call::LOAD: {
      char chunk[40]; snprintf(chunk, sizeof chunk, "=%s", app->name);
      if (luau_load(S, chunk, c.code, c.size, 0)) lua_error(S);
      lua_call(S, 0, 1);
      if (!lua_istable(S, -1)) luaL_error(S, "the app must end by returning its table, for example: return app");
      appRef = lua_ref(S, -1);
      break;
    }
    case Call::START: if (getMethod(S, "start")) { if (c.argument) lua_pushstring(S, c.argument); lua_call(S, c.argument ? 1 : 0, 0); } break;
    case Call::UPDATE:
      web::deliver(S); lua_settop(S, 0);
      lua_getref(S, stepRef); lua_pushnumber(S, c.dt); lua_call(S, 1, 0);   // wakes up task.wait
      if (getMethod(S, "update")) { lua_pushnumber(S, c.dt); lua_call(S, 1, 0); }
      break;
    case Call::DRAW: if (getMethod(S, "draw")) lua_call(S, 0, 0); break;
    case Call::INPUT: if (getMethod(S, "input")) { pushEvent(S, *c.event, c.offsetY); lua_call(S, 1, 0); } break;
    case Call::STOP: if (getMethod(S, "stop")) lua_call(S, 0, 0); break;
  }
  return 0;
}
static int onError(lua_State *S) {   // keeps the message and where it happened, without using the app's memory
  Vm::describe(S, lua_tostring(S, 1), errorText, sizeof errorText);
  return 1;
}
static bool call(Call c) {
  errorText[0] = 0;
  lua_settop(T, 0);
  lua_getref(T, handlerRef); lua_getref(T, dispatchRef); lua_pushlightuserdata(T, &c);
  vm.startClock(TIME_LIMIT);
  int status = lua_pcall(T, 1, 0, 1);
  vm.stopClock();
  if (status == LUA_ERRMEM) snprintf(errorText, sizeof errorText, "%s needs more than its %u MB of memory.", app->name, (unsigned)(MEMORY_LIMIT >> 20));
  else if (status && !errorText[0]) snprintf(errorText, sizeof errorText, "%s", lua_tostring(T, -1) ? lua_tostring(T, -1) : "Unknown error");
  lua_settop(T, 0);
  return status == 0;
}

// ---- Life of an app ----
#include "prelude.h"

void begin() {
  const char *problem = nullptr;
  prelude = compiler::compile(PRELUDE, sizeof PRELUDE - 1, &preludeSize, &problem);
  if (!prelude) shell::log("prelude: %s", problem);
  Vm::begin();
}
bool running() { return vm.L != nullptr; }
const char *error() { return errorText; }

void close() {
  if (!vm.L) return;
  if (T && appRef != LUA_NOREF && !call({ Call::STOP })) shell::log("%s failed while stopping: %s", app->name, errorText);
  web::close();
  engine_api::close();
  stage_api::close();
  pictures::forget();
  T = nullptr;
  vm.close();
}

bool open(App *a, int width, int height, const char *argument) {
  close();
  app = a; appRef = LUA_NOREF; errorText[0] = 0;
  size_t size; const char *problem = nullptr; Content c;
  if (!apps::load(*a, c, errorText, sizeof errorText)) return false;
  char *code = compiler::compile(c.source, c.size, &size, &problem);
  apps::giveBack(c);
  if (!code) { snprintf(errorText, sizeof errorText, "%s", problem); return false; }

  // Set up the Luau space. The memory limit starts after this, so nothing here can fail halfway.
  if (!vm.open(nullptr)) { compiler::release(code); snprintf(errorText, sizeof errorText, "There is not enough free memory to start %s.", a->name); return false; }
  lua_State *S = vm.L;
  lua_pushcfunction(S, print, "print"); lua_setglobal(S, "print");
  luaL_register(S, "screen", SCREEN);
  lua_pushinteger(S, width); lua_setfield(S, -2, "width");
  lua_pushinteger(S, height); lua_setfield(S, -2, "height");
  luaL_register(S, "system", SYSTEM);
  engine_api::add(S);
  stage_api::add(S);
  lua_settop(S, 0);
  json::add(S); web::add(S, *a); files_api::add(S, *a); system_api::add(S, *a); keys_api::add(S, *a);
  lua_settop(S, 0);
  bool ok = prelude && luau_load(S, "=Aordos", prelude, preludeSize, 0) == 0 && lua_pcall(S, 0, 1, 0) == 0;
  if (!ok) {
    snprintf(errorText, sizeof errorText, "Aordos itself has a mistake: %s", lua_tostring(S, -1) ? lua_tostring(S, -1) : "?");
    vm.close(); compiler::release(code);
    return false;
  }
  stepRef = lua_ref(S, -1); lua_pop(S, 1);
  lua_pushcfunction(S, onError, "onError"); handlerRef = lua_ref(S, -1); lua_pop(S, 1);
  lua_pushcfunction(S, dispatch, "Aordos"); dispatchRef = lua_ref(S, -1); lua_pop(S, 1);
  luaL_sandbox(S);
  T = lua_newthread(S);   // stays on the stack of S, so it is not cleaned up
  luaL_sandboxthread(T);
  vm.limitMemory(MEMORY_LIMIT);

  Call load = { Call::LOAD }; load.code = code; load.size = size;
  ok = call(load);
  compiler::release(code);
  Call start = { Call::START }; start.argument = argument;
  return ok && call(start);
}

bool update(float dt) { Call c = { Call::UPDATE }; c.dt = dt; return call(c); }
bool draw() { return call({ Call::DRAW }); }
bool input(const Event &e, int offsetY) { Call c = { Call::INPUT }; c.event = &e; c.offsetY = offsetY; return call(c); }

}
