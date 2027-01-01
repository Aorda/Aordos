// The script layer: runs a game's Luau and connects it to the objects. See docs/engine.md.
#pragma once
#include "../../core/vm.h"
#include "../objects/world.h"

struct lua_State;

namespace engine {

class Scripts : public Listener {
public:
  static size_t memoryLimit, memoryTogether;               // for Luau; and for Luau and the engine together. The tests on the PC change them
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
  void halt(uint32_t script);                              // ends its connections and everything in it that waits
  void startArrivals();                                    // scripts that came into the world since the last time
  void wake(double now);                                   // continues what waited with task.wait
  void flush();                                            // delivers deferred events
  void renderStep(float dt);                               // BindToRenderStep
  void keys(int key, bool down) { if (key >= 0 && key < 512) pressed[key] = down; }
  bool outOfMemory = false;                                // the game cannot go on
  size_t room() const;                                     // how much Luau may have now
  bool isDown(int key) const { return key >= 0 && key < 512 && pressed[key]; }

  void event(Object &o, const Member &event, const Value *args, int count) override;
  void property(Object &o, const Member &property) override;
  void gone(Object &o) override;
  void message(const char *text) override { say(text, false); }
  void left(Object &script, bool forGood) override { if (!leaving.add({ World::link(&script), now + (forGood ? 0 : 5) })) world.full(); }   // it may come back soon

  void clearOut() override;

  // ---- For the functions that Luau calls (bind.cpp, library.cpp) ----
  struct Ear { Object *object; uint32_t script; int place; const Member *event, *property; int function; lua_State *waiter; int waiterRef; bool once, on; int owners; Ear *next; };
  struct Job { lua_State *thread; int ref; int args; Ear *ear; int depth; };
  struct Sleeper { lua_State *thread; int ref; int args; double due, since; bool tellTime; Link child; Text *name; };
  struct Render { Text name; int priority; int function; };
  static Scripts &of(lua_State *L);
  void say(const char *text, bool isError);
  Ear *listen(lua_State *L, Object &o, const Member *event, const Member *property, int functionIndex, bool once);   // functionIndex 0: the running thread waits
  void drop(Ear *e);
  void forget(Ear *e);                                     // takes it off the list
  void silence(Ear *e);                                    // lets go of its function; for events that are disconnected
  void fireFromStack(Object &o, const Member &event, lua_State *L, int first, int count);
  lua_State *thread(lua_State *L, int &ref);               // a new thread; the function to run goes on top of it
  void run(lua_State *thread, int ref, int args, Ear *ear = nullptr);
  void later(lua_State *thread, int ref, int args, Ear *ear);
  bool sleep(const Sleeper &s);                            // false when there is no memory; then everything in s was let go
  bool cancel(lua_State *thread);
  int require(lua_State *L, BaseScript &module);
  List<Render *> renders; List<Tween *> tweens;
  double now = 0;
  int owed = 0;                                            // bytes of lists of objects for which Luau has not cleaned up yet
  uint64_t seed = 0;                                       // for Random.new() without a number

private:
  List<Job> jobs; List<Sleeper> sleepers;
  List<Ear *> ears;                                        // all connections, to find those of one script
  struct Known { uint32_t a, b; int function; }; List<Known> known;   // scripts with the same text, like those in rockets, are compiled once and share the result. a and b stand for the text
  bool load(lua_State *t, BaseScript &s, char *problem, int size);
  struct Leaving { Link script; double due; }; List<Leaving> leaving;
  int depth = 0, eventDepth = 0; double nextClean = 0;     // see clean()
  bool pressed[512] = {};
  int modulesRef = 0;
  bool immediate() const { return world.workspace->signals == 1 || world.workspace->signals == 0; }
  // The memory limit counts only while scripts run. The engine's own work must never fail halfway, because a
  // Luau error would jump over C++ code that has to finish.
  struct NoLimit { Scripts &s; const bool had; NoLimit(Scripts &x) : s(x), had(x.vm.memoryLimit()) { s.vm.limitMemory(0); } ~NoLimit() { if (had) s.vm.limitMemory(s.room()); } };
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
bool prepareNames(); void forgetNames();

}
