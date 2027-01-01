// One running game: its objects, its scene and its physics. Knows nothing about Luau; the script layer
// listens through the Listener.
#pragma once
#include "../physics/physics.h"
#include "../scene/scene.h"
#include "classes.h"
#include "object.h"

namespace engine {

class Listener {
public:
  virtual void event(Object &o, const Member &event, const Value *args, int count) = 0;
  virtual void property(Object &o, const Member &property) = 0;
  virtual void gone(Object &o) = 0;                       // the object is about to be deleted
  virtual void message(const char *text) = 0;             // something the maker of the game should know
  virtual void left(Object &script, bool forGood) = 0;    // a script that runs is no longer part of the game
  virtual void clearOut() = 0;                            // lets go of all garbage at once, because something needs the memory
};

class World : public ContactListener {
public:
  Scene scene;
  Physics physics;
  Listener *listener = nullptr;
  DataModel *game = nullptr;
  Workspace *workspace = nullptr;
  Players *players = nullptr;
  Lighting *lighting = nullptr;
  List<JointInstance *> joints; bool jointsChanged = false;  // set when parts or joints come, go or change
  double waitUntil = 0, placeAgain = 0;                   // there was no memory to work out the joints, or for the grid: not again before this time
  void findJoints();                                      // call before a physics step
  List<Humanoid *> humanoids;                             // all that are in the Workspace
  double time = 0;                                        // seconds since the game started

  World() : physics(scene) { physics.listener = this; }
  ~World();
  static World *begin() { return ::new ((void *)&Object::world) World(); }   // there is only one at a time, always in the same place. End it with ~World
  bool open();                                            // false when there is no memory
  Object *create(const Class &c);                         // nullptr when there is no memory
  Object *service(const char *name);                      // makes it the first time. Cannot fail for those of prepareServices
  bool prepareServices();                                 // the ones that the engine itself needs while the game runs. false when there is no memory
  Object *find(Link l) const;
  static Link link(const Object *o) { return { o ? o->id : 0 }; }
  template <class F> void each(F f) { for (int i = 0; i < slots.count; i++) if (slots[i].object) f(*slots[i].object); }
  int objectCount() const { return alive; }
  void message(const char *format, ...) __attribute__((format(printf, 2, 3)));
  void noEffect(const Object &o, const Member &m);        // says so once per property
  void full();                                            // there was no memory for something that cannot report it. Says so now and then
  int missing = 0;                                        // how often that happened

  // Scripts that came into the world while the game runs, and still have to be started
  List<Object *> arrivals; void arrived(Object &o) { if (arrivals.add(&o)) o.hold(); else full(); }
  bool joinSurfaces(Object &under, void (*tell)(float done) = nullptr, int parts = 0);   // bricks whose studs and inlets touch stick together. false when there is no memory. tell: how far it is, 0.3 to 0.9, if there are so many parts
  void explode(V3 at, float radius, float pressure, Object *source, float breaks = 1);
  List<Object *> messages;                                // Message and Hint objects that are showing
  List<Object *> explosions, pushers;                     // explosions that are due; and what pushes parts: BodyVelocity and its relatives
  struct Blast { int body; float time, size; }; List<Blast> blasts;   // fireballs that are still to be seen
  bool motors = false;                                    // a motor may have to turn
  bool inGame(const Object &o) const;
  void leave(Object &o);                                  // it was taken out of the game: its scripts should stop
  int litter = 0;                                         // rounds of cleaning that Luau still has to do: objects without a parent live until it notices that no script knows them
  uint64_t mentioned = 0;                                      // which classes without effect the log has mentioned
  void beforeStep(float dt);                              // call before every physics step
  void afterFrame(float dt);

  void cleanUp();                                         // deletes what was released for later
  void passOn(Object *o);                                 // takes over one reference of the caller until the next clean-up. For new objects: Luau may stop a function in the middle, and then nobody else would know them
  uint32_t born = 0;                                      // counts tools, for the order of their buttons
  void contact(int bodyA, int bodyB, bool began) override;
  void fell(int body) override;

private:
  friend class Object;
  // Free slots form a queue, so that each rests as long as possible: after 65,536 times an old link would find a wrong object
  struct Slot { Object *object; uint16_t round, next; };
  static const int LAST = 0xFFFF, MAX_SLOTS = 0xFFF0, RESTING = 64;
  List<Slot> slots; int firstFree = LAST, lastFree = LAST, freeSlots = 0;
  List<Object *> released; List<const Member *> told; Object *passed = nullptr;
  int alive = 0; double nextWarning = 0;
  bool closing = false, someLate = false;
  uint32_t enter(Object *o);
  void leave(uint32_t id);
};

const Class *classNamed(const char *name);                // nullptr if Aordos does not have it
void prepareClasses();
int classCount();
const Class &classAt(int i);

}
