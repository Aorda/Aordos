// What many objects have in common is kept once, and a counter says how many use it. Nothing may keep a pointer to one of
// these while a script can run, unless it is one of the users.
#pragma once
#include "value.h"

namespace engine {

bool openTables(); void closeTables();   // what finds them again. They must be there before the first object, and until after the last one. false when there is no memory

// Everything about a part but its place. A new property of parts belongs in here, and in the class table
struct Look {
  V3 size = { 4, 1, 2 }, color = { 0.6392157f, 0.6352941f, 0.6470588f };
  float transparency = 0, reflectance = 0, elasticity = 0.5f, friction = 0.3f;
  int material = 256, form = 0, surfaces[6] = {}, kind = 1;   // surfaces: right, top, back, left, bottom, front, like NormalId. kind: the Shape of a Part
  V3 velocity = {}, spin = {};                                // only until it comes into the Workspace
  bool anchored = false, canCollide = true, canTouch = true, canQuery = true, castShadow = true, massless = false, locked = false, spare = false;
  // What is above is compared as plain bytes, so there must be no gaps in it. 'spare' fills one
  uint32_t hash = 0; int users = 0; Look *next = nullptr;
};
static_assert(offsetof(Look, hash) == 108, "there is a gap in Look");
struct Turn { float r[9]; uint32_t hash; int users; Turn *next; };   // a rotation, exact to the last bit
extern const Look PLAIN_LOOK; extern const Turn PLAIN_TURN;   // what new parts have. These two are not counted

// 'mine' points to what somebody uses, and from now on to one that is like 'wanted'. false: no memory, and nothing has changed.
// That cannot happen to who is the only one that uses his, because then it is changed itself
bool become(const Look *&mine, const Look &wanted); bool become(const Turn *&mine, const float *wanted);
void share(const Look *&mine, const Look *other);             // the same one. Cannot fail
void letGo(const Look *l); void letGo(const Turn *t);

// A CFrame that shares its rotation: 16 bytes
struct Frame {
  V3 p = {}; const Turn *turn = &PLAIN_TURN;
  Frame() {}
  Frame(const Frame &) = delete;
  ~Frame() { letGo(turn); }
  bool set(const CF &c) { if (!become(turn, c.r)) return false; p = c.p; return true; }
  CF get() const { CF c; memcpy(c.r, turn->r, sizeof c.r); c.p = p; return c; }
};

// T has: uint32_t hash, T *next
template <class T, int PLACES> class Table {
  T **first = nullptr;
public:
  int count = 0;
  bool open() { first = (T **)take(PLACES * sizeof(T *)); return first; }
  void close() { giveBack(first, PLACES * sizeof(T *)); first = nullptr; count = 0; }
  template <class F> T *find(uint32_t hash, F same) const { T *x = first[hash % PLACES]; while (x && (x->hash != hash || !same(*x))) x = x->next; return x; }
  void add(T *x, uint32_t hash) { T *&at = first[hash % PLACES]; x->hash = hash; x->next = at; at = x; count++; }
  void remove(T *x) { T **at = &first[x->hash % PLACES]; while (*at != x) at = &(*at)->next; *at = x->next; count--; }
};

}
