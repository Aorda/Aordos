// Moves things in the scene, in fixed steps, and answers questions such as "what does this ray hit".
#pragma once
#include "../scene/scene.h"

namespace engine {

class ContactListener {
public:
  virtual void contact(int bodyA, int bodyB, bool began) = 0;
  virtual void fell(int body) = 0;              // it is below the bottom of the world
};

struct Hit { int body = -1; V3 point, normal; float distance = 0; };

// Somebody who walks: an upright capsule that floats on its legs. That way steps and slopes need no special care.
struct Walker {
  int body = -1;                  // its middle, 3 studs above the floor
  uint16_t group = 0;             // all its body parts
  V3 velocity = {}, wish = {};    // wish: the walking speed and direction it wants
  bool jump = false, turns = true, frozen = false;
  float jumpSpeed = 50, height = 3;
  // Results
  bool grounded = false; int floor = -1; bool landed = false, jumped = false; float fallSpeed = 0;
  CF before = IDENTITY;           // one step ago, to draw it in between
  float sinceGround = 0;
};

struct Box { float x0, y0, z0, x1, y1, z1; };   // upright, in the world

// Joined parts that fall, roll and bounce as one piece
struct Mover {
  float flying = 0;               // seconds left in which it only collides with anchored parts: just thrown by an explosion, out of the middle of others
  int body = -1;                  // the one that leads
  List<int> parts;                // all of them
  float mass = 1; V3 middle = {}; // its centre of mass, in the space of the leading body
  float ease[9] = {};             // how easily it turns (the inverse of its inertia), in the same space
  float turned[9] = {};           // the same as it lies now, worked out at the beginning of each step
  V3 velocity = {}, spin = {};    // of the centre of mass
  V3 shift = {}, twist = {};      // moves overlapping parts apart in this step only, without giving them speed
  float calm = 0; bool asleep = false, keep = false, squeezed = false;
  bool waits = false, busy = false;   // waits: there is too much going on, and it is not its turn in this step. For all others it stands still. busy: it was close to something when it last moved. What flies freely makes no work, and never waits
  bool changed = false;           // its parts do not lie any more as they did when it was weighed
  int first = 0, links = 0;       // the part of Physics::chain that holds it together
  Box around = {}; bool boxed = false;   // while it sleeps: the box around all its parts, if somebody has asked for it
  static bool stirred;            // one has woken up, or the pieces are not the same any more. Until then, what slept goes on sleeping, and nobody has to look
  void rouse() { if (asleep) { asleep = false; stirred = true; } }
  void sleep(const CF &at) { asleep = true; boxed = false; before = at; }
  bool moves() const { return !asleep && !waits; }
  CF before = IDENTITY;
};

// Two parts that simply stick together as they are, like bricks. Costs 4 bytes, so a castle can have thousands
struct Bond { uint16_t a, b; };

// One bit for every body there can be. Small enough for the stack
struct Marks {
  uint32_t bits[Scene::BLOCK * Scene::MAX_BLOCKS / 32] = {};
  void set(int id) { bits[id >> 5] |= 1u << (id & 31); }
  bool has(int id) const { return id >= 0 && bits[id >> 5] >> (id & 31) & 1; }
};

// Holds body b at a fixed place on body a
class Joint {
public:
  int a = -1, b = -1;
  bool on = true, moves = false;          // moves: that place can be another one in every step, like with motors
  virtual CF between() const = 0;         // how b lies to a
protected:
  ~Joint() {}
};

class Physics {
public:
  static constexpr float STEP = 1 / 60.0f;
  // Studs per second. Old scripts make a ball faster with every touch: the puck in Vacation Sim reached 58 million, and whatever
  // is fast has to look far ahead
  static constexpr float FASTEST = 3000;
  static V3 slowed(V3 v) { const float l = length(v); return l < FASTEST ? v : l < 1e18f ? v * (FASTEST / l) : V3{}; }   // also when it is no number
  Scene &scene;
  ContactListener *listener = nullptr;
  float gravity = 196.2f, bottom = -500;
  void lookBelow() { checkedBottom = NAN; }   // call when what lies below the bottom should go, also if it lies still
  float spare = 1;                // below 1, fewer pieces may move in one step. For whoever knows the clock: see game.cpp
  List<Walker *> walkers; List<Joint *> joints; List<Mover *> movers;

  Physics(Scene &s);
  ~Physics();
  bool open();                    // call it first. false: no memory
  bool added(int body);           // call after any of these changed the scene. false: no memory, and it has no place in the grid
  void moved(int body);
  void carry(int body);           // it leads others and was placed somewhere else: they go there at once. moved() is called for them
  void disturb(int body);         // whatever sleeps next to it must wake up. moved() and removed() do it by themselves
  void removed(int body);
  bool lost = false;              // some bodies that moved are not in the grid everywhere, because there was no memory
  bool findPlaces();              // tries it again for them. false: still not enough
  // A part that nothing holds can come, go, start or stop falling without all others being looked at again
  bool settles(int body);         // call when that happened. false: joints or bonds hold it, so call arrange(). Otherwise settleFresh() does the rest
  bool settleFresh();             // call before a step, unless arrange() is called. false: no memory for some; they hang in the air until the next time
  void rest();                    // numbers of removed bodies may be used again from now on. Each step begins with it
  bool arrange();                 // works out which parts move together; after joints, bonds, anchoring or parts changed. false: no memory. Then nothing loose moves until it is called again
  List<Bond> bonds;
  bool bond(int body, bool (*want)(int a, int b, V3 normal, void *data), void *data);   // sticks it to everything that touches one of its sides, if want agrees. The normal points from a to b. false: no memory
  bool breakBonds(const Marks &of);   // those of many bodies at once. false if they had none
  void inBall(V3 at, float radius, List<int> &out);   // all bodies that reach into it
  int arranged = 0;               // how often arrange() had to work, for tests
  bool isHeld(int body) const { const Body &b = scene[body]; return b.root >= 0 && scene[b.root].anchored; }   // it hangs on something that cannot move
  void wake(int body);
  void settle();                  // a saved level lies still: everything that touches something falls asleep at once
  void push(int body, V3 impulse, V3 at);
  void setMotion(int body, V3 velocity, V3 spin);
  bool jointsMoved = true;        // a joint of anchored parts has to be worked out again

  bool raycast(V3 from, V3 dir, Hit &hit, bool (*want)(int body, void *data) = nullptr, void *data = nullptr);
  int inBox(const CF &cf, V3 half, int *out, int room, bool (*want)(int body, void *data) = nullptr, void *data = nullptr);
  bool overlap(int a, int b, float margin);

  void step();                    // one step of 1/60 second
  void drawBetween(float t);      // where moving things are drawn: 0 = one step ago, 1 = now

private:
  static const int CELL = 16, CELLS = 32;                 // the world is folded onto 32 x 32 columns of 16 studs
  // What stands in a column, with its height in steps of 4 studs, and in which fold of the world: most of it is far above, below
  // or away, and then nothing else of it has to be fetched from the slow memory
  struct Level { uint16_t id; int16_t y0, y1; uint16_t fold; };
  static uint16_t foldOf(int x, int z) { return (uint16_t)((x >> 5 & 255) << 8 | (z >> 5 & 255)); }   // of a cell; >> 5 because of 32 cells
  List<Level> *grid = nullptr; List<int> large;
  uint32_t stamp = 0; List<uint32_t> seen;
  struct Pair { int a, b; bool still, sleeps; uint8_t missed; };
  List<Pair> touching;
  struct Link { Joint *joint; bool back; int from, to, place; };   // back: from b to a. Without a joint, 'place' says where in 'places' it is
  List<CF> places;
  List<Link> chain;                                       // in the order in which the positions follow from each other
  struct Contact { int ia, ib; Mover *a, *b; V3 at, n, ra, rb, t1, t2; float depth, wanted, rub, massN, mass1, mass2, sumN, sum1, sum2, apart, sumA; };
  struct Found { int ia, ib; V3 at, n; float depth; }; List<Found> found;   // all points where something touches, before choosing
  struct Old { int ia, ib; V3 at, rub; float sumN; }; List<Old> old;   // the answers of the last step
  List<Contact> hits; List<Pair> looseTouch;
  float checkedBottom = NAN;                              // what sleeps does not fall, and only has to be looked at when this changes
  List<int> bumped;                                       // asleep until the end of this step, because nobody has looked what they touch
  int atOnce = 1 << 20, whose = 0, pairs = 0;             // how many pieces may move in one step, whose turn it is, and how often two bodies were looked at closely
  List<int> fresh; bool staleBonds = false;               // staleBonds: some belong to bodies that are gone
  bool put(int body); void takeOut(int body); bool freeze(); bool alone(int body); void dropMover(int body); void tidyBonds();
  List<Box> boxes;   // the upright box around every body, in one small table: looking at the bodies themselves takes ten times as long
  Box boxOf(int id) const, wholeOf(const Mover &m) const;
  static uint32_t both(int a, int b) { return a < b ? (uint32_t)a << 16 | b : (uint32_t)b << 16 | a; }   // one number for two bodies, whichever comes first
  List<Box> disturbed; void disturb(const Box &b);        // where something has changed since the last step
  CF along(const Link &link, const CF &from) const { if (!link.joint) return from * places[link.place]; const CF own = link.joint->between(); return from * (link.back ? inverse(own) : own); }   // where it puts the second body
  struct Cells { int x0, z0, x1, z1; bool large; }; static Cells cellsOf(const Box &b);   // where it is in the grid follows from its box
  template <class F> void near(float x0, float z0, float x1, float z1, F f, float y0 = -1e9f, float y1 = 1e9f);
  // A step of somebody who walks asks six times and more for the same few studs. So they are fetched once, and near() looks there
  struct Around { Box in; int count; bool on; uint16_t id[240]; Box box[240]; } *around = nullptr; void gather(const Box &in);
  void walk(Walker &w); void collide(Walker &w, V3 &p); void contacts();
  void moveLoose(); void wakeDisturbed(); void remember(); void takeTurns(); void findHits(int part, int other); void choose(); void solve(); void weigh(Mover &m);
  void holdJoints(bool drawn);
};

inline int heightOf(float y) { return (int)floorf(clampf(y, -130000, 130000) / 4); }
inline int cellOf(float v, int size) { return (int)floorf(clampf(v, -500000, 500000) / size); }
// Calls f for every body whose box reaches into this one. f must not ask for others in the meantime
template <class F> void Physics::near(float ax, float az, float bx, float bz, F f, float ay, float by) {
  if (around->on && ax >= around->in.x0 && bx <= around->in.x1 && ay >= around->in.y0 && by <= around->in.y1 && az >= around->in.z0 && bz <= around->in.z1) {
    for (int i = 0; i < around->count; i++) { const Box &b = around->box[i]; if (b.x0 <= bx && b.x1 >= ax && b.z0 <= bz && b.z1 >= az && b.y0 <= by && b.y1 >= ay) f(around->id[i]); }
    return;
  }
  stamp++;
  const int low = heightOf(ay), high = heightOf(by);
  auto inside = [&](int id) { const Box &b = boxes[id]; return b.x0 <= bx && b.x1 >= ax && b.z0 <= bz && b.z1 >= az && b.y0 <= by && b.y1 >= ay; };
  for (int i = 0; i < large.count; i++) if (inside(large[i])) f(large[i]);
  int x0 = cellOf(ax, CELL), x1 = cellOf(bx, CELL), z0 = cellOf(az, CELL), z1 = cellOf(bz, CELL);
  const bool every = x1 - x0 >= CELLS || z1 - z0 >= CELLS;   // wider than one fold: then all of them count
  if (x1 - x0 >= CELLS) x1 = x0 + CELLS - 1;
  if (z1 - z0 >= CELLS) z1 = z0 + CELLS - 1;
  for (int x = x0; x <= x1; x++) for (int z = z0; z <= z1; z++) {
    const List<Level> &l = grid[(x & (CELLS - 1)) * CELLS + (z & (CELLS - 1))];
    const uint16_t fold = foldOf(x, z);
    for (int i = 0; i < l.count; i++) { const Level e = l[i]; if ((e.fold == fold || every) && e.y0 <= high && e.y1 >= low && inside(e.id) && seen[e.id] != stamp) { seen[e.id] = stamp; f(e.id); } }
  }
}

}
