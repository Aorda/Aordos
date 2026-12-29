#include "host.h"
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "compiler.h"
#include "shell.h"

namespace host {

Frame frame;
static lua_State *L = nullptr, *T = nullptr;   // the app's Luau space, and the thread it runs on
static App *app = nullptr;
static int handlerRef, dispatchRef, appRef, stepRef;
static char errorText[700];
static char *prelude = nullptr; static size_t preludeSize = 0;

// ---- Memory limit ----
static size_t used = 0; static bool limited = false;
static void *alloc(void *, void *p, size_t oldSize, size_t newSize) {
  if (!newSize) { used -= oldSize; hw::slowFree(p); return nullptr; }
  if (limited && newSize > oldSize && used - oldSize + newSize > MEMORY_LIMIT) return nullptr;
  void *q = hw::slowAlloc(newSize);
  if (!q) return nullptr;
  if (p) { memcpy(q, p, oldSize < newSize ? oldSize : newSize); hw::slowFree(p); }
  used += newSize - oldSize;
  return q;
}
size_t memoryUsed() { return used; }

// ---- Time limit ----
// A timer looks ten times a second whether the app has been busy for too long. If so, it asks Luau to stop
// at the next safe point. The request stays until we are back in C++, so an app cannot swallow it with pcall.
static volatile uint32_t deadline = 0;
static void stopApp(lua_State *S, int gc) {
  if (gc >= 0) return;   // not a safe moment
  lua_rawcheckstack(S, 1);
  luaL_error(S, "stopped because it was busy for more than %d seconds", (int)(TIME_LIMIT / 1000));
}
static void checkTime() {
  if (deadline && (int32_t)(hw::millis() - deadline) >= 0 && L) lua_callbacks(L)->interrupt = stopApp;
}

// ---- What apps can use: screen ----
static gfx::Color color(lua_State *S, int i) {
  const float *v = luaL_checkvector(S, i);
  auto part = [](float f) { return f <= 0 ? 0 : f >= 1 ? 255 : (int)(f * 255 + 0.5f); };
  return gfx::rgb(part(v[0]), part(v[1]), part(v[2]));
}
static float num(lua_State *S, int i) { return (float)luaL_checknumber(S, i); }
static const char *const SIZES[] = { "small", "normal", "large", "huge", nullptr };
static const char *const ALIGNS[] = { "left", "center", "right", nullptr };

static int screenClear(lua_State *S) { gfx::clear(color(S, 1)); return 0; }
static int screenRect(lua_State *S) { gfx::rect(num(S, 1), num(S, 2), num(S, 3), num(S, 4), color(S, 5), (float)luaL_optnumber(S, 6, 0)); return 0; }
static int screenCircle(lua_State *S) { gfx::circle(num(S, 1), num(S, 2), num(S, 3), color(S, 4)); return 0; }
static int screenLine(lua_State *S) { gfx::line(num(S, 1), num(S, 2), num(S, 3), num(S, 4), (float)luaL_optnumber(S, 6, 2), color(S, 5)); return 0; }
static int screenText(lua_State *S) {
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
  App *a = apps::find(luaL_checkstring(S, 1));
  if (!a) luaL_error(S, "there is no app called '%s'", lua_tostring(S, 1));
  gfx::icon(a->icon, num(S, 2), num(S, 3), luaL_checkinteger(S, 4), color(S, 5));
  return 0;
}

// ---- What apps can use: system ----
static int systemOpen(lua_State *S) {
  if (!shell::open(luaL_checkstring(S, 1))) luaL_error(S, "there is no app called '%s'", lua_tostring(S, 1));
  return 0;
}
static int systemHome(lua_State *) { shell::home(); return 0; }
static int systemClock(lua_State *S) {
  int64_t t = hw::clock();
  if (t) lua_pushnumber(S, (double)t); else lua_pushnil(S);
  return 1;
}
static void pushColor(lua_State *S, gfx::Color c) { lua_pushvector(S, (c >> 11) / 31.0f, (c >> 5 & 63) / 63.0f, (c & 31) / 31.0f); }
static int systemApps(lua_State *S) {
  lua_newtable(S);
  for (int i = 0, k = 1; i < apps::count(); i++) {
    App *a = apps::at(i);
    if (a->hidden) continue;
    lua_newtable(S);
    lua_pushstring(S, a->id); lua_setfield(S, -2, "id");
    lua_pushstring(S, a->name); lua_setfield(S, -2, "name");
    pushColor(S, a->color); lua_setfield(S, -2, "color");
    lua_rawseti(S, -2, k++);
  }
  return 1;
}
static int systemInfo(lua_State *S) {
  lua_newtable(S);
  auto set = [&](const char *k, double v) { lua_pushnumber(S, v); lua_setfield(S, -2, k); };
  set("uptime", hw::millis() / 1000.0);
  set("fps", frame.fps); set("updateMs", frame.updateMs); set("drawMs", frame.drawMs);
  set("appMemory", used); set("appMemoryLimit", MEMORY_LIMIT);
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

static const luaL_Reg SCREEN[] = { { "clear", screenClear }, { "rect", screenRect }, { "circle", screenCircle }, { "line", screenLine },
  { "text", screenText }, { "textSize", screenTextSize }, { "icon", screenIcon }, { nullptr, nullptr } };
static const luaL_Reg SYSTEM[] = { { "open", systemOpen }, { "home", systemHome }, { "clock", systemClock }, { "apps", systemApps },
  { "info", systemInfo }, { nullptr, nullptr } };

// ---- Calling the app ----
struct Call {
  enum What { LOAD, START, UPDATE, DRAW, INPUT, STOP } what;
  const char *code; size_t size;   // LOAD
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
    case Call::START: if (getMethod(S, "start")) lua_call(S, 0, 0); break;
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
  const char *m = lua_tostring(S, 1);
  size_t n = snprintf(errorText, sizeof errorText, "%s\n", m ? m : "The app raised an error that is not a text.");
  for (const char *s = lua_debugtrace(S), *e; *s && n < sizeof errorText - 1; s = *e ? e + 1 : e) {
    e = strchr(s, '\n'); if (!e) e = s + strlen(s);
    if (strncmp(s, "[C]", 3)) n += snprintf(errorText + n, sizeof errorText - n, "%.*s\n", (int)(e - s), s);   // only lines from the app
  }
  return 1;
}
static bool call(Call c) {
  hw::alive();   // each call has its own time limit, so many slow calls in a row are not a freeze
  errorText[0] = 0;
  lua_settop(T, 0);
  lua_getref(T, handlerRef); lua_getref(T, dispatchRef); lua_pushlightuserdata(T, &c);
  deadline = (hw::millis() + TIME_LIMIT) | 1;
  int status = lua_pcall(T, 1, 0, 1);
  deadline = 0; lua_callbacks(L)->interrupt = nullptr;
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
  hw::every100ms(checkTime);
}
bool running() { return L != nullptr; }
const char *error() { return errorText; }

void close() {
  if (!L) return;
  if (appRef != LUA_NOREF && !call({ Call::STOP })) shell::log("%s failed while stopping: %s", app->name, errorText);
  lua_State *old = L;
  L = T = nullptr;
  limited = false;
  lua_close(old);
  if (used) shell::log("%s left %u bytes behind", app->name, (unsigned)used);
}

bool open(App *a, int width, int height) {
  close();
  app = a; appRef = LUA_NOREF; errorText[0] = 0;
  size_t size; const char *problem = nullptr;
  char *code = compiler::compile(a->source, a->size, &size, &problem);
  if (!code) { snprintf(errorText, sizeof errorText, "%s", problem); return false; }

  // Set up the Luau space. The memory limit starts after this, so nothing here can fail halfway.
  lua_State *S = lua_newstate(alloc, nullptr);
  if (!S) { free(code); snprintf(errorText, sizeof errorText, "There is not enough free memory to start %s.", a->name); return false; }
  luaL_openlibs(S);
  lua_pushcfunction(S, print, "print"); lua_setglobal(S, "print");
  luaL_register(S, "screen", SCREEN);
  lua_pushinteger(S, width); lua_setfield(S, -2, "width");
  lua_pushinteger(S, height); lua_setfield(S, -2, "height");
  luaL_register(S, "system", SYSTEM);
  lua_settop(S, 0);
  bool ok = prelude && luau_load(S, "=Aordos", prelude, preludeSize, 0) == 0 && lua_pcall(S, 0, 1, 0) == 0;
  if (!ok) {
    snprintf(errorText, sizeof errorText, "Aordos itself has a mistake: %s", lua_tostring(S, -1) ? lua_tostring(S, -1) : "?");
    lua_close(S); free(code);
    return false;
  }
  stepRef = lua_ref(S, -1); lua_pop(S, 1);
  lua_pushcfunction(S, onError, "onError"); handlerRef = lua_ref(S, -1); lua_pop(S, 1);
  lua_pushcfunction(S, dispatch, "Aordos"); dispatchRef = lua_ref(S, -1); lua_pop(S, 1);
  luaL_sandbox(S);
  T = lua_newthread(S);   // stays on the stack of S, so it is not cleaned up
  luaL_sandboxthread(T);
  L = S; limited = true;

  Call load = { Call::LOAD }; load.code = code; load.size = size;
  ok = call(load);
  free(code);
  return ok && call({ Call::START });
}

bool update(float dt) { Call c = { Call::UPDATE }; c.dt = dt; return call(c); }
bool draw() { return call({ Call::DRAW }); }
bool input(const Event &e, int offsetY) { Call c = { Call::INPUT }; c.event = &e; c.offsetY = offsetY; return call(c); }

}
