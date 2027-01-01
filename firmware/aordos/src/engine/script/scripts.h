// The script layer: runs a game's Luau and connects it to the objects. See docs/engine.md.
#pragma once
#include "../../core/vm.h"
#include "../objects/world.h"

struct lua_State;

namespace engine {

class Scripts : public Listener {
public:
  static const size_t MEMORY_LIMIT = 2 * 1024 * 1024;
  static const uint32_t TIME_LIMIT = 2000;                 // milliseconds for one piece of script without waiting
  World &world;
  Vm vm;
  void (*output)(const char *text, bool isError) = nullptr;

  Scripts(World &w) : world(w) {}
  ~Scripts() { close(); }
  bool open();
  void close();

  bool start(BaseScript &s);                               // compiles it and runs it until it waits
  void startUnder(Object &o, bool local);                  // all scripts below an object; local: LocalScripts instead of Scripts
  void clean();                                            // a small piece of the search for objects that nobody knows any more
  void startArrivals();                                    // scripts that came into the world since the last time
  void wake(double now);                                   // continues what waited with task.wait
  void flush();                                            // delivers deferred events
  void renderStep(float dt);                               // BindToRenderStep
  void keys(int key, bool down) { if (key >= 0 && key < 512) pressed[key] = down; }
  bool outOfMemory = false;                                // the game cannot go on
  bool isDown(int key) const { return key >= 0 && key < 512 && pressed[key]; }

  void event(Object &o, const Member &event, const Value *args, int count) override;
  void property(Object &o, const Member &property) override;
  void gone(Object &o) override;
  void message(const char *text) override { say(text, false); }

  // ---- For the functions that Luau calls (bind.cpp, library.cpp) ----
  struct Ear { Object *object; const Member *event, *property; int function; lua_State *waiter; int waiterRef; bool once, on; int owners; Ear *next; };
  struct Job { lua_State *thread; int ref; int args; Ear *ear; int depth; };
  struct Sleeper { lua_State *thread; int ref; int args; double due, since; bool tellTime; Link child; Text *name; };
  struct Render { Text name; int priority; int function; };
  static Scripts &of(lua_State *L);
  void say(const char *text, bool isError);
  Ear *listen(lua_State *L, Object &o, const Member *event, const Member *property, int functionIndex, bool once);   // functionIndex 0: the running thread waits
  void drop(Ear *e);
  void silence(Ear *e);                                    // lets go of its function; for events that are disconnected
  void fireFromStack(Object &o, const Member &event, lua_State *L, int first, int count);
  lua_State *thread(lua_State *L, int &ref);               // a new thread; the function to run goes on top of it
  void run(lua_State *thread, int ref, int args, Ear *ear = nullptr);
  void later(lua_State *thread, int ref, int args, Ear *ear);
  void sleep(const Sleeper &s);
  bool cancel(lua_State *thread);
  int require(lua_State *L, BaseScript &module);
  List<Render *> renders; List<Tween *> tweens;
  double now = 0;

private:
  List<Job> jobs; List<Sleeper> sleepers;
  int depth = 0, eventDepth = 0;
  bool pressed[512] = {};
  int modulesRef = 0;
  bool immediate() const { return world.workspace->signals == 1 || world.workspace->signals == 0; }
  // The memory limit counts only while scripts run. The engine's own work must never fail halfway, because a
  // Luau error would jump over C++ code that has to finish.
  struct NoLimit { Vm &vm; size_t old; NoLimit(Vm &v) : vm(v), old(v.memoryLimit()) { v.limitMemory(0); } ~NoLimit() { vm.limitMemory(old); } };
  template <class F> void deliver(Object &o, F wanted, int count, const Value *args, lua_State *from, int first);
  void deliverTo(Ear *e, int count, const Value *args, lua_State *from, int first);
};

// bind.cpp
void bindObjects(lua_State *L);
void pushObject(lua_State *L, Object *o);
void pushValue(lua_State *L, const Value &v);
void pushItem(lua_State *L, const EnumItem *item);
void pushCFrame(lua_State *L, const CF &c);
void pushVector2(lua_State *L, float x, float y);
Object *toObject(lua_State *L, int arg);                   // raises an error if it is not an Instance
Object *toClass(lua_State *L, int arg, const Class &c);
V3 toVector3(lua_State *L, int arg);
CF toCFrame(lua_State *L, int arg);
const EnumItem *toItem(lua_State *L, int arg, int enumId);
bool readValue(lua_State *L, int arg, Type type, int enumId, Value &v);   // false when it is another type
struct Method { const Class *cls; const char *name; int (*f)(lua_State *); };
extern const Method METHODS[]; extern const int METHOD_COUNT;             // library.cpp
void bindLibrary(lua_State *L);
void prepareNames(); void forgetNames();

}
