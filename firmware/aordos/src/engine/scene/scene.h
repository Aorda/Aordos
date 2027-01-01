// The world as the renderer and the physics see it: plain arrays, no classes, no scripts.
#pragma once
#include <stdint.h>
#include "../math.h"
#include "../memory.h"

namespace engine {

enum Shape : uint8_t { BOX, BALL, CYLINDER, WEDGE, CORNER_WEDGE, SHAPES };

struct Rgb { uint8_t r, g, b; };

struct Mover;          // see physics.h
struct Mesh;           // see shapes.h
struct Photo;          // see photo.h

struct Motion { CF drawn; V3 velocity, spin; };   // only for what moves: where it is drawn between two physics steps, and studs and radians per second

// A level has thousands of these, so this is packed tightly: 96 bytes, three lines of the processor's cache. Whoever goes
// through all of them to see what is in view only needs the last line
struct Body {
  V3 half;             // half its size
  void *owner;         // for the object layer; the scene never looks at it
  const void *special; // instead of its shape: a Mesh with its own faces, or a Photo. Mostly nullptr
  int root;            // parts that are joined move as one; this is the body that leads them. While the number is free: the next free one
  Mover *mover;        // what makes them fall and roll; nullptr for anchored parts and characters
  CF cf;               // where it is. The position is the end of it, and begins the last line
  float radius;        // of the ball around it
  Motion *motion;      // nullptr for what stands still
  bool used : 1, visible : 1, solid : 1, touchable : 1, queryable : 1, anchored : 1, inGrid : 1, isPhoto : 1;
  bool glows : 1;      // drawn in its own colour, whatever the light
  bool face : 1;       // two eyes and a smile on its front. Only on boxes
  bool tied : 1;       // a joint or a bond holds it, or did when Physics::arrange last looked
  bool fresh : 1;      // it is on the list of Physics::settleFresh
  bool lost : 1;       // it moved, and there was no memory for its new place in the grid. See Physics::findPlaces
  uint16_t group;      // bodies of one character share a group and do not collide with each other; 0 = none
  Rgb color;
  uint8_t transparency; // 0 = solid, 255 = invisible
  Shape shape;
  uint8_t material;    // kept for textures later
  uint8_t bounce, slide; // how much speed is left after a bounce, and how much it rubs: 255 = all of it

  const CF &shownAt() const { return motion ? motion->drawn : cf; }
  const Mesh *mesh() const { return isPhoto ? nullptr : (const Mesh *)special; }
  const Photo *photo() const { return isPhoto ? (const Photo *)special : nullptr; }   // a flat picture on its front. Only in sharp pictures
  void setMesh(const Mesh *m) { special = m; isPhoto = false; }
  void setPhoto(const Photo *p) { special = p; isPhoto = p != nullptr; }
};
static_assert(sizeof(void *) != 4 || (sizeof(Body) == 96 && offsetof(Body, cf) + offsetof(CF, p) == 64), "see above");

struct Light {
  V3 sun = { 0.45f, 0.8f, 0.35f };                       // direction towards it
  V3 ambient = { 0.55f, 0.55f, 0.55f }, bright = { 0.5f, 0.5f, 0.5f };   // red, green, blue
  Rgb skyTop = { 120, 175, 235 }, skyBottom = { 210, 225, 245 };
};
struct View { CF cf = IDENTITY; float fov = 70; };       // vertical, in degrees

class Scene {
public:
  static const int BLOCK = 128, MAX_BLOCKS = 128;        // up to 16384 bodies
  Light light; View view;

  int add();                                             // -1 when full. Physics::rest() may find more
  void remove(int id);                                   // its number rests until the next rested(), so that whoever still has it finds nothing, and not something new
  void rested();                                         // see Physics::rest
  Body &operator[](int id) { return blocks[id / BLOCK][id % BLOCK]; }
  int top() const { return highest; }                    // ids run from 0 to top() - 1; skip those not "used"
  int count() const { return alive; }
  void place(int id, const CF &cf);                      // moves it at once, without in-between pictures
  void draw(int id, const CF &cf) { if (Motion *m = motion(id)) m->drawn = cf; }   // shows it somewhere else than it is. Without memory, it is shown where it is
  V3 speed(int id) const { const Motion *m = body(id).motion; return m ? m->velocity : V3{}; }
  V3 spin(int id) const { const Motion *m = body(id).motion; return m ? m->spin : V3{}; }
  bool setMotion(int id, V3 velocity, V3 spin);          // only remembers it, see Physics::setMotion. false: no memory
  void still(int id);                                    // it does not move any more, and needs no memory for that
  void resize(int id, V3 size);
  void clear();
  ~Scene() { clear(); }

private:
  Body *blocks[MAX_BLOCKS] = {};
  const Body &body(int id) const { return blocks[id / BLOCK][id % BLOCK]; }
  Motion *motion(int id);                                // makes it if there is none. nullptr: no memory
  int highest = 0, alive = 0, firstFree = -1, firstResting = -1, lastResting = -1;
  bool grows();
};

}
