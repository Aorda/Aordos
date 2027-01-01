#include "game.h"
#include <stdio.h>
#include <string.h>
#include "../core/shell.h"
#include "../hw/hw.h"
#include "render/render.h"
#include "script/scripts.h"

namespace engine {
namespace game {

static bool drawing = false;      // has asked the renderer for its memory
static World *world = nullptr; static Scripts *scripts = nullptr;
static char stopped[300];
static float leftover = 0, yaw = 0, pitch = -0.35f, zoom = 14;   // leftover: time not yet used by a physics step
static float turnX = 0, turnY = 0, seen = 14;
static Controls shown;
static struct { enum Job : uint8_t { NONE, STICK, JUMP, LOOK } job; int x, y; InputObject *object; } fingers[5];
static bool held[8];              // forward, back, left, right, jump, and the arrow keys
static Numbers count;

// ---- Messages, for the app and for "aordos.ps1 log" ----
static const int KEPT = 12;
static struct { char text[160]; bool error; } lines[KEPT]; static int written = 0;
static void output(const char *text, bool error) {
  snprintf(lines[written % KEPT].text, 160, "%s", text); lines[written % KEPT].error = error; written++;
  shell::log("[game%s] %s", error ? " error" : "", text);
}
int messages() { return written; }
const char *message(int n, bool &error) { if (n < 0 || n >= written || n < written - KEPT) return nullptr; error = lines[n % KEPT].error; return lines[n % KEPT].text; }

bool running() { return world != nullptr; }
const char *failure() { return stopped[0] ? stopped : nullptr; }
const Controls &controls() { return shown; }
static Humanoid *human() {
  Player *p = world ? (Player *)world->find(world->players->local) : nullptr; Object *c = p ? world->find(p->character) : nullptr;
  return c && isA(c->cls, ModelClass) ? ((Model *)c)->human : nullptr;
}

bool open(const char *name, const char *source, size_t size, char *error, int errorSize) {
  close();
  stopped[0] = 0; written = 0; leftover = 0; yaw = 0; pitch = -0.35f; zoom = seen = 14; turnX = turnY = 0;
  memset(fingers, 0, sizeof fingers); memset(held, 0, sizeof held); shown = {}; count = {};
  auto fail = [&](const char *why) { snprintf(error, errorSize, "%s", why); close(); return false; };
  render::begin(); drawing = true;
  world = make<World>();
  if (!world || !world->open()) return fail("There is not enough memory for this game.");
  scripts = make<Scripts>(*world);
  if (!scripts || !scripts->open()) return fail("There is not enough memory for this game.");
  scripts->output = output;
  Player *player = world->players->join("Player1");
  BaseScript *main = (BaseScript *)world->create(ScriptClass);
  if (!player || !main || !main->source.set(source, size)) return fail("There is not enough memory for this game.");
  main->hold(); main->setName(name, strlen(name)); main->setParent(world->service("ServerScriptService")); main->release();
  // The same order as in Roblox: the server's scripts build the world, then the player arrives
  scripts->startUnder(*world->service("ServerScriptService"), false);
  scripts->startUnder(*world->workspace, false);
  scripts->flush();
  world->players->announce(*player);
  scripts->flush();
  if (world->players->autoLoad) world->players->spawn(*player);
  scripts->flush();
  scripts->startUnder(*world->game, true);
  scripts->flush();
  world->cleanUp();
  if (Humanoid *h = human()) if (BasePart *r = h->root()) { float x, z; toAngles(r->where(), x, yaw, z); }
  return true;
}
void close() {
  const bool ran = world || scripts;   // without a game, the memory may belong to a stage
  if (scripts) { scripts->close(); drop(scripts); scripts = nullptr; }
  if (world) { world->cleanUp(); drop(world); world = nullptr; }
  forgetNames();
  if (drawing) { render::end(); drawing = false; }
  if (ran && memoryUsed()) shell::log("the engine left %u bytes behind", (unsigned)memoryUsed());
}

// ---- Touch and keys ----
static int keyCode(const char *k) {
  if (k[0] && !k[1]) return (unsigned char)(k[0] >= 'A' && k[0] <= 'Z' ? k[0] + 32 : k[0]);   // letters and digits have their own codes in Roblox too
  static const struct { const char *name; int code; } K[] = { { "space", 32 }, { "enter", 13 }, { "backspace", 8 }, { "tab", 9 }, { "up", 273 }, { "down", 274 }, { "right", 275 }, { "left", 276 }, { "shift", 304 }, { "ctrl", 306 }, { "alt", 308 } };
  for (auto &e : K) if (!strcmp(e.name, k)) return e.code;
  return 0;
}
static void tell(InputObject *o, int event, bool processed) {
  Object *uis = world->service("UserInputService");
  Value v[2] = { Value::of((Object *)o), Value::of(processed) };
  uis->fire(INPUT_MEMBERS[event], v, 2);
  scripts->flush();
}
static InputObject *newInput(int kind, int key, float x, float y) {
  InputObject *o = (InputObject *)world->create(InputObjectClass);
  if (o) { o->hold(); o->input = kind; o->key = key; o->state = 0; o->position = { x, y, 0 }; }
  return o;
}
static void askJump() { Object *uis = world->service("UserInputService"); uis->fire(INPUT_MEMBERS[I_JumpRequest]); if (Humanoid *h = human()) h->jump = true; }

void input(const Event &e) {
  if (!world || stopped[0]) return;
  if (e.kind == Event::KEY_DOWN || e.kind == Event::KEY_UP) {
    bool down = e.kind == Event::KEY_DOWN; int code = keyCode(e.key);
    static const int MOVES[8] = { 'w', 's', 'a', 'd', 32, 273, 274, 0 };
    for (int i = 0; i < 7; i++) if (code == MOVES[i]) held[i] = down;
    if (code == 32 && down) askJump();
    if (InputObject *o = newInput(8, code, 0, 0)) { scripts->keys(code, down); o->state = down ? 0 : 2; tell(o, down ? I_Began : I_Ended, false); o->release(); }
    return;
  }
  auto &f = fingers[e.finger];
  float dx = e.x - f.x, dy = e.y - f.y;
  if (e.kind == Event::TOUCH_DOWN) {
    float jx = e.x - JUMP_X, jy = e.y - JUMP_Y;
    bool stickFree = true; for (auto &o : fingers) if (o.job == o.STICK) stickFree = false;
    f.job = jx * jx + jy * jy < (JUMP_SIZE + 14) * (JUMP_SIZE + 14) ? f.JUMP : stickFree && e.x < 340 && e.y > 170 ? f.STICK : f.LOOK;
    if (f.job == f.JUMP) { shown.jumping = true; askJump(); }
    if (f.job == f.STICK) { shown.stick = true; shown.stickX = shown.knobX = e.x; shown.stickY = shown.knobY = e.y; }
    f.object = newInput(7, 0, e.x, e.y);
    if (f.object) tell(f.object, I_Began, f.job != f.LOOK);
  } else {
    if (f.job == f.STICK) { shown.knobX += dx; shown.knobY += dy; if (e.kind == Event::TOUCH_UP) shown.stick = false; }
    if (f.job == f.LOOK) { turnX += dx; turnY += dy; }
    if (f.job == f.JUMP && e.kind == Event::TOUCH_UP) shown.jumping = false;
    if (f.object) {
      f.object->position = { (float)e.x, (float)e.y, 0 }; f.object->delta = { dx, dy, 0 }; f.object->state = e.kind == Event::TOUCH_UP ? 2 : 1;
      tell(f.object, e.kind == Event::TOUCH_UP ? I_Ended : I_Changed, f.job != f.LOOK);
      if (e.kind == Event::TOUCH_UP && f.object) { f.object->release(); f.object = nullptr; }
    }
    if (e.kind == Event::TOUCH_UP) f.job = f.NONE;
  }
  f.x = e.x; f.y = e.y;
}

// Turns the controls into walking, as Roblox's own control scripts do
static void walk() {
  Humanoid *h = human();
  if (!h) return;
  static bool wasMoving = false;
  float x = held[3] - held[2], z = held[1] + held[6] - held[0] - held[5];
  if (shown.stick) { x = (shown.knobX - shown.stickX) / STICK_SIZE; z = (shown.knobY - shown.stickY) / STICK_SIZE; }
  float l = sqrtf(x * x + z * z);
  if (l < 0.12f) x = z = 0; else if (l > 1) { x /= l; z /= l; }
  bool moving = x || z;
  if (moving) { float s = sinf(yaw), c = cosf(yaw); h->moveDirection = { x * c + z * s, 0, z * c - x * s }; } else if (wasMoving) h->moveDirection = {};
  wasMoving = moving;   // a script's own Humanoid:Move stays when the player does nothing
  if (shown.jumping || held[4]) h->jump = true;
}

// The usual camera: behind the character, turned by dragging, and never inside a wall
struct Own { World *w; uint16_t group; };
static void follow(float dt) {
  Camera *c = (Camera *)world->find(world->workspace->camera);
  if (!c) return;
  yaw -= turnX * 0.0065f; pitch = clampf(pitch - turnY * 0.005f, -1.35f, 1.2f); turnX = turnY = 0;
  if (c->type != 5) return;
  Object *s = world->find(c->subject); Body *b = nullptr; float up = 0;
  if (s && isA(s->cls, HumanoidClass)) {
    BasePart *r = ((Humanoid *)s)->root();
    if (((Humanoid *)s)->dead && s->parent) if (Object *head = s->parent->findChild("Head")) if (isA(head->cls, BasePartClass)) r = (BasePart *)head;   // the root falls through the floor, so look at the head
    if (r && r->body >= 0) { b = &world->scene[r->body]; up = 1.5f; } }
  else if (s && isA(s->cls, BasePartClass) && ((BasePart *)s)->body >= 0) b = &world->scene[((BasePart *)s)->body];
  if (!b) return;
  V3 eye = b->drawn.p + V3{ 0, up, 0 };
  CF turn = angles(0, yaw, 0) * angles(pitch, 0, 0);
  V3 back = turn.back(); float room = zoom; Hit hit; Own own = { world, b->group };
  auto solid = [](int id, void *d) { Own &o = *(Own *)d; Body &q = o.w->scene[id]; return q.solid && q.transparency < 128 && (!q.group || q.group != o.group); };
  if (world->physics.raycast(eye, back * (zoom + 0.5f), hit, solid, &own)) room = fmaxf(hit.distance - 0.5f, 0.6f);
  seen = room < seen ? room : seen + (room - seen) * fminf(1, dt * 6);   // jumps closer at once, moves away gently
  turn.p = eye + back * seen;
  c->cf = turn; c->focus = at(eye);
}

static void fire(int event, const Value *v, int n) { world->service("RunService")->fire(RUN_MEMBERS[event], v, n); scripts->flush(); }
template <class F> static void humans(F f) { for (int i = 0; i < world->humanoids.count; i++) f(*world->humanoids[i]); }
static float smooth(float &v, uint32_t us) { return v += (us / 1000.0f - v) * 0.1f; }

void update(float dt) {
  if (!world || stopped[0]) return;
  World &w = *world; Scripts &s = *scripts;
  uint32_t t0 = hw::micros();
  w.time += dt;
  walk();
  Value step[2] = { Value::of(w.time), Value::of((double)dt) }, delta = Value::of((double)dt);
  fire(R_PreAnimation, &delta, 1); fire(R_Stepped, step, 2); fire(R_PreSimulation, &delta, 1);
  for (int i = 0; i < s.tweens.count;) { Tween *t = s.tweens[i]; if (t->step(dt)) i++; else { int k = s.tweens.find(t); if (k >= 0) s.tweens.removeAt(k); t->release(); } }
  s.flush();
  uint32_t t1 = hw::micros();
  leftover = fminf(leftover + dt, 4 * Physics::STEP);   // after a long pause, do not try to catch up for ever
  while (leftover >= Physics::STEP) {
    leftover -= Physics::STEP;
    humans([](Humanoid &h) { h.before(); });
    w.findJoints();
    w.physics.step();
    humans([](Humanoid &h) { h.after(Physics::STEP); });
    s.flush();
  }
  uint32_t t2 = hw::micros();
  s.wake(w.time); fire(R_Heartbeat, &delta, 1); fire(R_PostSimulation, &delta, 1);
  w.players->step(dt); s.flush();
  humans([&](Humanoid &h) { h.animate(dt); });
  w.findJoints();
  w.physics.drawBetween(leftover / Physics::STEP);
  follow(dt);
  s.renderStep(dt); fire(R_PreRender, &delta, 1); fire(R_RenderStepped, &delta, 1);
  w.cleanUp();
  uint32_t t3 = hw::micros();
  smooth(count.scriptMs, t1 - t0 + t3 - t2); smooth(count.physicsMs, t2 - t1);
  if (s.outOfMemory) snprintf(stopped, sizeof stopped, "The game needs more than its %u MB of memory for scripts.", (unsigned)(Scripts::MEMORY_LIMIT >> 20));
}

void render() {
  if (!world) return;
  if (Camera *c = (Camera *)world->find(world->workspace->camera)) { world->scene.view.cf = c->cf; world->scene.view.fov = clampf(c->fov, 1, 120); }
  // Seen from inside the character's head, its own body would only be in the way
  Humanoid *h = human(); bool close = seen < 1.5f; Camera *cam = (Camera *)world->find(world->workspace->camera);
  if (h && h->parent) for (int i = 0; i < h->parent->children.count; i++) { Object *o = h->parent->children[i]; if (isA(o->cls, BasePartClass) && ((BasePart *)o)->body >= 0) world->scene[((BasePart *)o)->body].visible = ((BasePart *)o)->transparency < 0.98f && !(close && cam && cam->type == 5); }
  uint32_t t0 = hw::micros();
  render::draw(world->scene);
  smooth(count.renderMs, hw::micros() - t0);
}
void show() {
  if (!world) return;
  hw::frame();   // waits until it is free, which is not part of the copy
  uint32_t t = hw::micros();
  hw::show3d();
  smooth(count.copyMs, hw::micros() - t);
}

// ---- For the app ----
float health(float &most) { Humanoid *h = human(); if (!h) return -1; most = h->maxHealth; return h->health; }
int stats(int i, char *name, int nameSize, char *value, int valueSize) {
  Object *p = world ? world->find(world->players->local) : nullptr, *l = p ? p->findChild("leaderstats") : nullptr;
  if (!l) return 0;
  if (i < l->children.count) {
    Object *o = l->children[i]; snprintf(name, nameSize, "%s", o->name()); value[0] = 0;
    if (&o->cls == classNamed("IntValue")) snprintf(value, valueSize, "%d", ((IntValue *)o)->value);
    else if (&o->cls == classNamed("NumberValue")) snprintf(value, valueSize, "%g", ((NumberValue *)o)->value);
    else if (&o->cls == classNamed("StringValue")) snprintf(value, valueSize, "%s", ((StringValue *)o)->value.get());
  }
  return l->children.count;
}
Numbers numbers() {
  Numbers n = count;
  if (world) { n.parts = world->scene.count(); n.objects = world->objectCount(); n.drawn = render::stats.drawn; n.luauMemory = scripts->vm.memoryUsed(); }
  n.engineMemory = memoryUsed();
  return n;
}

}
}
