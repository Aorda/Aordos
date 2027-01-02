#include "scripts.h"
#include <Luau.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include "../../core/compiler.h"
#include "../../hw/hw.h"

namespace engine {

// Of the 6,692 KB of slow memory behind the two screen pictures, 512 are the stack, and the app around the game needs some
// of the rest. So the two share: what the engine has taken, Luau cannot have, and the other way round
size_t Scripts::memoryLimit = 2 * 1024 * 1024, Scripts::memoryTogether = 5325 * 1024;
static Scripts *current = nullptr;
size_t Scripts::room() const { const size_t used = memoryUsed(); return used >= memoryTogether ? 1 : std::min(memoryLimit, memoryTogether - used); }
static bool agrees(size_t engine) {
  Vm &v = current->vm;
  if (engine + v.memoryUsed() + 512 * 1024 > Scripts::memoryTogether) return false;   // without room for its next steps, Luau would have to stop the whole game
  if (v.memoryLimit()) v.limitMemory(std::min(Scripts::memoryLimit, Scripts::memoryTogether - engine));   // a script runs at this moment: it gets less from now on
  return true;
}
Scripts &Scripts::of(lua_State *L) { return *(Scripts *)Vm::of(L).owner; }
void Scripts::say(const char *text, bool isError) { if (output) output(text, isError); }

bool Scripts::open() {
  if (!prepareNames() || !vm.open(this)) return false;
  world.listener = this; current = this; luauAgrees = agrees; refused = false;
  lua_State *L = vm.L;
  bindObjects(L); bindLibrary(L);
  lua_callbacks(L)->userthread = [](lua_State *from, lua_State *t) { if (from) lua_setthreaddata(t, lua_getthreaddata(from)); };   // what a script starts belongs to it
  lua_newtable(L); modulesRef = lua_ref(L, -1); lua_pop(L, 1);
  seed = (uint64_t)(hw::seconds() * 1e6);   // chance depends on when the game was opened, and on nothing else, so that tests can repeat a game
  lua_getglobal(L, "math"); lua_getfield(L, -1, "randomseed"); lua_pushinteger(L, (int)(seed & 0x7FFFFFFF)); lua_call(L, 1, 0); lua_pop(L, 1);
  luaL_sandbox(L);
  static const char *const SHARED[] = { "_G", "shared" };   // these two are for scripts to share things
  for (const char *n : SHARED) { lua_getglobal(L, n); lua_setreadonly(L, -1, false); lua_pop(L, 1); }
  return true;
}
void Scripts::close() {
  world.listener = nullptr;
  world.each([&](Object &o) { gone(o); });
  for (int i = 0; i < renders.count; i++) engine::drop(renders[i]);
  renders.clear();
  for (int i = 0; i < sleepers.count; i++) engine::drop(sleepers[i].name);
  sleepers.clear();
  for (int i = 0; i < jobs.count; i++) drop(jobs[i].ear);
  jobs.clear();
  for (int i = 0; i < tweens.count; i++) tweens[i]->releaseLater();
  tweens.clear(); leaving.clear(); known.clear();
  luauAgrees = nullptr; vm.close();   // also lets go of all objects that scripts held
}

// ---- Threads. Every script and every event handler runs in its own ----
lua_State *Scripts::thread(lua_State *L, int &ref) {
  lua_State *t = lua_newthread(L);
  ref = lua_ref(L, -1); lua_pop(L, 1);
  return t;
}
void Scripts::run(lua_State *t, int ref, int args, Ear *ear) {
  lua_State *L = vm.L;
  if (depth >= 24) { say("Too many events that cause each other", true); lua_unref(L, ref); return; }
  if (depth++ == 0) vm.startClock(TIME_LIMIT);
  const bool limited = vm.memoryLimit(); vm.limitMemory(room());
  int status = lua_resume(t, nullptr, args);
  vm.limitMemory(limited ? room() : 0);
  bool late = vm.ranOutOfTime();
  if (--depth == 0) vm.stopClock();
  if (status == LUA_ERRMEM) outOfMemory = true;
  if (status != LUA_OK && status != LUA_YIELD) {
    char text[600];
    if (status == LUA_ERRMEM) snprintf(text, sizeof text, "The game needs more than its %.2g MB of memory", room() / 1048576.0);
    else Vm::describe(t, lua_tostring(t, -1), text, sizeof text);
    say(text, true);
    if (late && ear && ear->on) { ear->on = false; say("This event handler will not be called again", true); }
  }
  lua_unref(L, ref);   // a waiting thread is kept by whoever will wake it
}
void Scripts::later(lua_State *t, int ref, int args, Ear *ear) {
  if (eventDepth > 10) { lua_unref(vm.L, ref); if (ear) drop(ear); say("Too many events that cause each other", true); return; }
  if (!jobs.add({ t, ref, args, ear, eventDepth })) { lua_unref(vm.L, ref); if (ear) drop(ear); world.full(); }
}
void Scripts::flush() {
  for (int i = 0; i < jobs.count; i++) {   // new ones may be added while this runs
    Job j = jobs[i];
    eventDepth = j.depth + 1;
    if (j.thread && (!j.ear || j.ear->on)) { if (j.ear && j.ear->once) j.ear->on = false; run(j.thread, j.ref, j.args, j.ear); } else if (j.thread) lua_unref(vm.L, j.ref);
    if (j.ear) drop(j.ear);
  }
  jobs.count = 0; eventDepth = 0;
}
bool Scripts::sleep(const Sleeper &s) { if (sleepers.add(s)) return true; lua_unref(vm.L, s.ref); engine::drop(s.name); return false; }
void Scripts::wake(double t) {
  now = t;
  for (int i = 0, n = sleepers.count; i < n && i < sleepers.count;) {
    Sleeper s = sleepers[i];
    Object *child = nullptr; bool waitsForChild = s.name != nullptr;
    if (waitsForChild) { Object *p = world.find(s.child); if (p) child = p->findChild(s.name->get()); }
    if (waitsForChild ? !child && s.due > t : s.due > t) { i++; continue; }
    sleepers.removeAt(i); n--;
    if (waitsForChild) { engine::drop(s.name); pushObject(s.thread, child); s.args = 1; } else if (s.tellTime) { lua_pushnumber(s.thread, t - s.since); s.args = 1; }
    run(s.thread, s.ref, s.args);
  }
}
bool Scripts::cancel(lua_State *t) {
  for (int i = 0; i < sleepers.count; i++) if (sleepers[i].thread == t) { lua_unref(vm.L, sleepers[i].ref); engine::drop(sleepers[i].name); sleepers.removeAt(i); return true; }
  for (int i = 0; i < jobs.count; i++) if (jobs[i].thread == t && !jobs[i].ear) { lua_unref(vm.L, jobs[i].ref); jobs[i].thread = nullptr; return true; }
  return false;
}

// ---- Events ----
void Scripts::silence(Ear *e) {
  if (vm.L) { if (e->function) lua_unref(vm.L, e->function); if (e->waiterRef) lua_unref(vm.L, e->waiterRef); }
  e->function = e->waiterRef = 0;
}
void Scripts::forget(Ear *e) { ears[e->place] = ears[ears.count - 1]; ears[e->place]->place = e->place; ears.count--; }
static uint32_t scriptOf(lua_State *t) { return (uint32_t)(uintptr_t)lua_getthreaddata(t); }   // every thread knows the number of the script it belongs to
void Scripts::halt(uint32_t script) {
  for (int i = 0; i < ears.count; i++) if (ears[i]->script == script) { ears[i]->on = false; silence(ears[i]); }
  for (int i = sleepers.count - 1; i >= 0; i--) if (scriptOf(sleepers[i].thread) == script) { lua_unref(vm.L, sleepers[i].ref); engine::drop(sleepers[i].name); sleepers.removeAt(i); }
  for (int i = 0; i < jobs.count; i++) if (jobs[i].thread && scriptOf(jobs[i].thread) == script) { lua_unref(vm.L, jobs[i].ref); jobs[i].thread = nullptr; }
}
void Scripts::drop(Ear *e) {
  if (!e || --e->owners > 0) return;
  silence(e); forget(e);
  engine::drop(e);
}
Scripts::Ear *Scripts::listen(lua_State *L, Object &o, const Member *event, const Member *property, int function, bool once) {
  if (!function) lua_pushthread(L);
  const int ref = lua_ref(L, function ? function : -1);   // first, because Luau may stop here for lack of memory
  if (!function) lua_pop(L, 1);
  Ear *e = make<Ear>();
  if (!e || !ears.add(e)) { engine::drop(e); lua_unref(L, ref); luaL_error(L, "There is not enough memory for more events"); }
  e->place = ears.count - 1; e->script = scriptOf(L);
  e->object = &o; e->event = event; e->property = property; e->once = once; e->on = true; e->owners = 1;
  if (function) e->function = ref; else { e->waiter = L; e->waiterRef = ref; }
  Ear **last = (Ear **)&o.listeners;
  while (*last) last = &(*last)->next;
  *last = e; o.watched = true;
  return e;
}
void Scripts::deliverTo(Ear *e, int count, const Value *args, lua_State *from, int first) {
  lua_State *t; int ref;
  if (e->waiter) { t = e->waiter; ref = e->waiterRef; e->waiterRef = 0; e->on = false; }
  else { t = thread(vm.L, ref); lua_setthreaddata(t, (void *)(uintptr_t)e->script); lua_getref(t, e->function); }
  for (int i = 0; i < count; i++) if (args) pushValue(t, args[i]); else lua_xpush(from, t, first + i);
  bool wasWaiting = e->waiter != nullptr;
  if (immediate()) { if (e->once) e->on = false; run(t, ref, count, wasWaiting ? nullptr : e); }
  else { if (!wasWaiting) e->owners++; later(t, ref, count, wasWaiting ? nullptr : e); }
}
template <class F> void Scripts::deliver(Object &o, F wanted, int count, const Value *args, lua_State *from, int first) {
  if (!vm.L) return;
  NoLimit free(*this);
  List<Ear *> ears;   // a copy, because handlers may connect and disconnect
  Ear **at = (Ear **)&o.listeners;
  while (Ear *e = *at) {
    if (!e->on) { *at = e->next; e->next = nullptr; silence(e); drop(e); continue; }   // clean up what was disconnected
    if (wanted(*e)) { if (ears.add(e)) e->owners++; else world.full(); }
    at = &e->next;
  }
  o.watched = o.listeners != nullptr;
  o.hold();
  for (int i = 0; i < ears.count; i++) { if (ears[i]->on) deliverTo(ears[i], count, args, from, first); drop(ears[i]); }
  o.release();
}
void Scripts::event(Object &o, const Member &e, const Value *args, int n) { deliver(o, [&](Ear &x) { return x.event == &e; }, n, args, nullptr, 0); }
void Scripts::fireFromStack(Object &o, const Member &e, lua_State *L, int first, int n) { if (o.watched) deliver(o, [&](Ear &x) { return x.event == &e; }, n, nullptr, L, first); }
void Scripts::property(Object &o, const Member &m) {
  Held alive(&o);
  deliver(o, [&](Ear &x) { return x.property == &m; }, 0, nullptr, nullptr, 0);
  if (!isA(o.cls, ValueBaseClass)) { Value v = Value::of(m.name); deliver(o, [&](Ear &x) { return x.event == &OBJECT_MEMBERS[M_Changed]; }, 1, &v, nullptr, 0); }
  else if (!strcmp(m.name, "Value")) {
    Value v = o.get(m); Held thing(v.type == Type::OBJECT ? v.object : nullptr); Text words; if (v.type == Type::TEXT) words.set(v.text, v.length);   // the first handler may write a new value, and then nobody else would keep the old one for the second. Cannot fail: there is such a text already
    deliver(o, [&](Ear &x) { return x.event == &OBJECT_MEMBERS[M_Changed]; }, 1, &v, nullptr, 0); }
}
void Scripts::gone(Object &o) {
  Ear *e = (Ear *)o.listeners; o.listeners = nullptr; o.watched = false;
  while (e) { Ear *n = e->next; e->next = nullptr; e->on = false; e->object = nullptr; silence(e); drop(e); e = n; }
}

void Scripts::renderStep(float dt) {
  for (int i = 0; i < renders.count; i++) { int ref; lua_State *t = thread(vm.L, ref); lua_getref(t, renders[i]->function); lua_pushnumber(t, dt); run(t, ref, 1); }
}

// ---- Scripts ----
bool Scripts::load(lua_State *t, BaseScript &s, char *problem, int size) {
  uint32_t a = 2166136261u, b = (uint32_t)s.source.size(); const char *text = s.source.get();
  for (int i = 0; i < (int)s.source.size(); i++) { a = (a ^ (uint8_t)text[i]) * 16777619u; b = b * 31 + (uint8_t)text[i]; }
  int old = 0; while (old < known.count && (known[old].a != a || known[old].b != b)) old++;
  if (old < known.count && known[old].function) { lua_getref(t, known[old].function); lua_clonefunction(t, -1); lua_remove(t, -2); return true; }   // the same code, with the global variables of this script
  char name[100] = "="; s.path(name + 1, sizeof name - 1);
  size_t n; const char *error = nullptr;
  // Code that is shared must not have one script's own 'script' built in. Luau looks up again what the code may change, so
  // this assignment, which never runs, is enough. It stands on the first line, so the line numbers stay right
  static const char CHANGES[] = "if false then script = nil end ";
  const bool shared = old < known.count; const size_t extra = sizeof CHANGES - 1; char *whole = shared ? (char *)hw::slowAlloc(s.source.size() + extra + 1) : nullptr;
  if (whole) { memcpy(whole, CHANGES, extra); memcpy(whole + extra, text, s.source.size()); whole[extra + s.source.size()] = 0; }
  char *code = compiler::compile(whole ? whole : text, s.source.size() + (whole ? extra : 0), &n, &error, true);
  hw::slowFree(whole);
  if (!code) { snprintf(problem, size, "%s: %s", name + 1, error); return false; }
  int bad = luau_load(t, name, code, n, 0);
  compiler::release(code);
  if (bad) snprintf(problem, size, "%s", lua_tostring(t, -1));
  else if (whole) known[old].function = lua_ref(t, -1);   // the second time: there will be more of them
  else known.add({ a, b, 0 });
  return !bad;
}
bool Scripts::start(BaseScript &s) {
  if (s.started || !s.enabled) return true;
  s.started = true;
  char problem[300]; int ref;
  lua_State *t = thread(vm.L, ref);
  lua_setthreaddata(t, (void *)(uintptr_t)s.id);
  luaL_sandboxthread(t);   // every script has its own global variables
  pushObject(t, &s); lua_setglobal(t, "script");
  if (!load(t, s, problem, sizeof problem)) { say(problem, true); lua_unref(vm.L, ref); return false; }
  run(t, ref, 0);
  return true;
}
void Scripts::startUnder(Object &o, bool local) {
  List<BaseScript *> all;   // first collect them: scripts may change the tree
  struct Walk { static void go(Object &o, bool local, List<BaseScript *> &all) {
    if ((local && &o.cls == &LocalScriptClass) || (!local && &o.cls == &ScriptClass)) { if (all.add((BaseScript *)&o)) o.hold(); else o.world.full(); }
    for (int i = 0; i < o.children.n(); i++) go(*o.children[i], local, all); } };
  Walk::go(o, local, all);
  for (int i = 0; i < all.count; i++) { if (!all[i]->destroyed) start(*all[i]); all[i]->release(); }
}
void Scripts::clearOut() { lua_gc(vm.L, LUA_GCCOLLECT, 0); world.cleanUp(); refused = false; }
// Luau searches by itself, but only as fast as scripts use new memory. A removed castle should not wait for that
void Scripts::clean() {
  for (int i = leaving.count - 1; i >= 0; i--) {
    if (leaving[i].due > now) continue;
    Object *s = world.find(leaving[i].script); const uint32_t id = leaving[i].script.id; leaving.removeFast(i);
    if (s && !s->destroyed && world.inGame(*s)) continue;   // it is back
    halt(id); world.litter = 2;
    if (s) ((BaseScript *)s)->started = false;              // should it come back later, it starts anew
  }
  // Luau lets its garbage grow to twice what it needs, and that counts as used. When the engine got nothing because of it,
  // everything must go at once. If that does not help, trying again and again would only cost time
  if (refused && now >= nextClean) {
    const size_t had = memoryUsed() + vm.memoryUsed(); clearOut();
    nextClean = now + (memoryUsed() + vm.memoryUsed() + 64 * 1024 < had ? 0.5 : 5);
  }
  if (world.litter && lua_gc(vm.L, LUA_GCSTEP, 6)) world.litter--;
}
void Scripts::startArrivals() {
  if (!world.arrivals.count) return;
  List<Object *> now; now.swap(world.arrivals);
  for (int i = 0; i < now.count; i++) {
    Object &o = *now[i];
    if (!o.destroyed && o.parent) { if (isA(o.cls, BaseScriptClass)) { if (((BaseScript &)o).enabled) start((BaseScript &)o); } else { startUnder(o, false); startUnder(o, true); } }
    o.release();
  }
}
int Scripts::require(lua_State *L, BaseScript &m) {
  lua_getref(L, modulesRef); lua_rawgeti(L, -1, (int)(m.id & 0x7FFFFFFF));
  if (!lua_isnil(L, -1)) return 1;
  lua_pop(L, 1);
  if (m.started) luaL_error(L, "%s is still loading, or failed to load", m.name());
  m.started = true;
  char problem[300]; int ref;
  lua_State *t = thread(L, ref);
  luaL_sandboxthread(t);
  pushObject(t, &m); lua_setglobal(t, "script");
  bool ok = load(t, m, problem, sizeof problem);
  if (ok) {
    int status = lua_resume(t, L, 0);
    if (status == LUA_YIELD) { snprintf(problem, sizeof problem, "%s: a module cannot wait while it loads", m.name()); ok = false; }
    else if (status != LUA_OK) { snprintf(problem, sizeof problem, "%s", lua_tostring(t, -1) ? lua_tostring(t, -1) : "error in module"); ok = false; }
    else if (lua_gettop(t) != 1) { snprintf(problem, sizeof problem, "%s: a module must return exactly one value", m.name()); ok = false; }
  }
  if (ok) { lua_xpush(t, L, -1); lua_pushvalue(L, -1); lua_rawseti(L, -3, (int)(m.id & 0x7FFFFFFF)); }
  lua_unref(L, ref);
  if (!ok) luaL_error(L, "%s", problem);
  return 1;
}

}
