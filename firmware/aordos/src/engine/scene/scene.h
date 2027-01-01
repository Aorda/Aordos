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

struct Body {
  CF cf;               // where it is
  CF drawn;            // where it is drawn: between two physics steps for things that move
  V3 half;             // half its size
  float radius;        // of the ball around it
  Shape shape;
  Rgb color;
  uint8_t transparency; // 0 = solid, 255 = invisible
  bool used, visible, solid, touchable, queryable, anchored;
  bool glows;          // drawn in its own colour, whatever the light
  bool face;           // two eyes and a smile on its front. Only on boxes
  const Mesh *mesh;    // its own faces instead of the ones of its shape, or nullptr
  const Photo *photo;  // a flat picture on its front instead of a shape, or nullptr. Only in sharp pictures
  uint8_t material;    // kept for textures later
  uint8_t bounce, slide; // how much speed is left after a bounce, and how much it rubs: 255 = all of it
  uint16_t group;      // bodies of one character share a group and do not collide with each other; 0 = none
  void *owner;         // for the object layer; the scene never looks at it
  V3 velocity, spin;   // studs and radians per second
  int root;            // parts that are joined move as one; this is the body that leads them. While the number is free: the next free one
  Mover *mover;        // what makes them fall and roll; nullptr for anchored parts and characters
  int16_t cell[4];     // cells of the collision grid: x0, z0, x1, z1
  bool inGrid, isLarge;
};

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

  int add();                                             // -1 when full
  void remove(int id);                                   // its number rests until the next rested(), so that whoever still has it finds nothing, and not something new
  void rested();                                         // the physics calls this before each step
  Body &operator[](int id) { return blocks[id / BLOCK][id % BLOCK]; }
  int top() const { return highest; }                    // ids run from 0 to top() - 1; skip those not "used"
  int count() const { return alive; }
  void place(int id, const CF &cf);                      // moves it at once, without in-between pictures
  void resize(int id, V3 size);
  void clear();
  ~Scene() { clear(); }

private:
  Body *blocks[MAX_BLOCKS] = {};
  int highest = 0, alive = 0, firstFree = -1, firstResting = -1, lastResting = -1;
  bool grows();
};

}
