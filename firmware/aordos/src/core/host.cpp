#include "host.h"
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "compiler.h"
#include "engine_api.h"
#include "icons.h"
#include "shell.h"
#include "stage_api.h"
#include "types.h"
#include "vm.h"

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
static int screenAlpha(lua_State *S) { gfx::setAlpha(num(S, 1)); return 0; }
static int screenRect(lua_State *S) { gfx::rect(num(S, 1), num(S, 2), num(S, 3), num(S, 4), color(S, 5), (float)luaL_optnumber(S, 6, 0)); return 0; }
static int screenCircle(lua_State *S) { gfx::circle(num(S, 1), num(S, 2), num(S, 3), color(S, 4)); return 0; }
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
  set("fastMemoryFree", hw::fastFree());
  set("programSize", hw::programSize()); set("programSpace", 1792 * 1024);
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

static const luaL_Reg SCREEN[] = { { "clear", screenClear }, { "alpha", screenAlpha }, { "rect", screenRect }, { "circle", screenCircle }, { "line", screenLine },
  { "text", screenText }, { "textSize", screenTextSize }, { "icon", screenIcon }, { nullptr, nullptr } };
static const luaL_Reg SYSTEM[] = { { "open", systemOpen }, { "home", systemHome }, { "clock", systemClock }, { "apps", systemApps }, { "games", systemGames },
  { "info", systemInfo }, { nullptr, nullptr } };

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
  static const char *const KINDS[] = { "touchDown", "touchMove", "touchUp", "keyDown", "keyUp" };
  lua_newtable(S);
  lua_pushstring(S, KINDS[e.kind]); lua_setfield(S, -2, "kind");
  if (e.kind <= Event::TOUCH_UP) {
    lua_pushinteger(S, e.finger + 1); lua_setfield(S, -2, "finger");
    lua_pushinteger(S, e.x); lua_setfield(S, -2, "x");
    lua_pushinteger(S, e.y - offsetY); lua_setfield(S, -2, "y");
  } else { lua_pushstring(S, e.key); lua_setfield(S, -2, "key"); }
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
  engine_api::close();
  stage_api::close();
  T = nullptr;
  vm.close();
}

bool open(App *a, int width, int height, const char *argument) {
  close();
  app = a; appRef = LUA_NOREF; errorText[0] = 0;
  size_t size; const char *problem = nullptr;
  char *code = compiler::compile(a->source, a->size, &size, &problem);
  if (!code) { snprintf(errorText, sizeof errorText, "%s", problem); return false; }

  // Set up the Luau space. The memory limit starts after this, so nothing here can fail halfway.
  if (!vm.open(nullptr)) { free(code); snprintf(errorText, sizeof errorText, "There is not enough free memory to start %s.", a->name); return false; }
  lua_State *S = vm.L;
  lua_pushcfunction(S, print, "print"); lua_setglobal(S, "print");
  luaL_register(S, "screen", SCREEN);
  lua_pushinteger(S, width); lua_setfield(S, -2, "width");
  lua_pushinteger(S, height); lua_setfield(S, -2, "height");
  luaL_register(S, "system", SYSTEM);
  engine_api::add(S);
  stage_api::add(S);
  lua_settop(S, 0);
  bool ok = prelude && luau_load(S, "=Aordos", prelude, preludeSize, 0) == 0 && lua_pcall(S, 0, 1, 0) == 0;
  if (!ok) {
    snprintf(errorText, sizeof errorText, "Aordos itself has a mistake: %s", lua_tostring(S, -1) ? lua_tostring(S, -1) : "?");
    vm.close(); free(code);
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
  free(code);
  Call start = { Call::START }; start.argument = argument;
  return ok && call(start);
}

bool update(float dt) { Call c = { Call::UPDATE }; c.dt = dt; return call(c); }
bool draw() { return call({ Call::DRAW }); }
bool input(const Event &e, int offsetY) { Call c = { Call::INPUT }; c.event = &e; c.offsetY = offsetY; return call(c); }

}
