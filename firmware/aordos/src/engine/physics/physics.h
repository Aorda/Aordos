// Moves things in the scene, in fixed steps, and answers questions such as "what does this ray hit".
#pragma once
#include "../scene/scene.h"

namespace engine {

class ContactListener { public: virtual void contact(int bodyA, int bodyB, bool began) = 0; };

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

// Holds body B at a fixed place on body A
struct Joint { int a = -1, b = -1; CF c0 = IDENTITY, c1 = IDENTITY, transform = IDENTITY; bool on = true; };

class Physics {
public:
  static constexpr float STEP = 1 / 60.0f;
  Scene &scene;
  ContactListener *listener = nullptr;
  float gravity = 196.2f;
  List<Walker *> walkers; List<Joint *> joints;

  Physics(Scene &s) : scene(s) {}
  ~Physics();
  void added(int body);           // call after any of these changed the scene
  void moved(int body);
  void removed(int body);

  bool raycast(V3 from, V3 dir, Hit &hit, bool (*want)(int body, void *data) = nullptr, void *data = nullptr);
  int inBox(const CF &cf, V3 half, int *out, int room, bool (*want)(int body, void *data) = nullptr, void *data = nullptr);
  bool overlap(int a, int b, float margin);

  void step();                    // one step of 1/60 second
  void drawBetween(float t);      // where moving things are drawn: 0 = one step ago, 1 = now

private:
  static const int CELL = 16, CELLS = 32;                 // the world is folded onto 32 x 32 columns of 16 studs
  List<int> grid[CELLS * CELLS], large;
  uint32_t stamp = 0; List<uint32_t> seen;
  struct Pair { int a, b; bool still; };
  List<Pair> touching;
  void put(int body); void takeOut(int body);
  template <class F> void near(float x0, float z0, float x1, float z1, F f);
  void walk(Walker &w); void collide(Walker &w, V3 &p); void contacts();
  void holdJoints(bool drawn);
};

}
