#include "game.h"
#include <stdio.h>
#include <string.h>
#include "../core/shell.h"
#include "../hw/hw.h"
#include "objects/tools.h"
#include "place/place.h"
#include "render/render.h"
#include "script/scripts.h"

namespace engine {
namespace game {

static bool drawing = false;      // has asked the renderer for its memory
static World *world = nullptr; static Scripts *scripts = nullptr;
static char stopped[300];
static float leftover = 0, yaw = 0, pitch = -0.35f, zoom = 14;   // leftover: time not yet used by a physics step
static bool pressing = false;   // the button of the mouse is held down
static float turnX = 0, turnY = 0, seen = 14; static uint32_t followed = 0;   // followed: whom the camera looks at
static Controls shown;
static struct { enum Job : uint8_t { NONE, STICK, JUMP, LOOK } job; int x, y; InputObject *object; float moved; double since; bool holds; } fingers[5];
static bool held[8];              // forward, back, left, right, jump, and the arrow keys
static Numbers count; static uint32_t renderUs = 0;   // for the last picture, or 0 if there was none since
static bool first = false;        // the first picture also holds all the seconds of opening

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

bool open(const char *name, const char *source, size_t size, char *error, int errorSize, place::Source *level, void (*tell)(float)) {
  close();
  first = true; stopped[0] = 0; written = 0; leftover = 0; yaw = 0; pitch = -0.35f; zoom = seen = 14; turnX = turnY = 0; followed = 0; pressing = false;
  memset(fingers, 0, sizeof fingers); memset(held, 0, sizeof held); shown = {}; count = {};
  auto fail = [&](const char *why) { snprintf(error, errorSize, "%s", why); close(); return false; };
  render::begin(); drawing = true;
  world = World::begin();
  if (!world->open()) return fail("There is not enough memory for this game.");
  scripts = make<Scripts>(*world);
  if (!scripts || !scripts->open()) return fail("There is not enough memory for this game.");
  scripts->output = output;
  place::InMemory own(source, size);
  if (!level && place::isPlace((const uint8_t *)source, size)) { level = &own; source = ""; size = 0; }
  if (level) {
    place::Report r; world->workspace->signals = 1;   // old games expect events at once. A place that wants them deferred says so
    if (const char *why = place::load(*world, *level, r, tell)) return fail(why);
    const bool joined = world->joinSurfaces(*world->workspace, tell, r.parts); world->findJoints(); world->physics.settle();
    if (!joined || world->jointsChanged || world->missing) return fail("There is not enough memory for this level");
    shell::log("[game] %d objects, %d parts, %d scripts%s%s", r.objects, r.parts, r.scripts, r.skipped ? " | left out: " : "", r.skippedNames);
  }
  if (tell) tell(0.9f);
  if (!world->prepareServices()) return fail("There is not enough memory for this game.");
  Player *player = world->players->join("Player1");
  BaseScript *main = (BaseScript *)world->create(ScriptClass);
  if (!player || !main || !main->source.set(source, size)) return fail("There is not enough memory for this game.");
  main->hold(); main->setName(name, strlen(name)); const bool ready = !main->setParent(world->service("ServerScriptService")); main->release();
  if (!ready || world->missing) return fail("There is not enough memory for this game.");
  // The same order as in Roblox: the server's scripts build the world, then the player arrives. Each of them may remove him
  Held alive(player); auto there = [&] { return player->parent != nullptr; };
  scripts->startUnder(*world->service("ServerScriptService"), false);
  scripts->startUnder(*world->workspace, false);
  scripts->flush();
  if (tell) tell(0.97f);
  if (there()) world->players->announce(*player);
  scripts->flush();
  if (there() && world->players->autoLoad) world->players->spawn(*player);
  if (there()) { Value v = Value::of((Object *)player); world->players->fire(OBJECT_MEMBERS[M_ChildAdded], &v, 1); }   // leaderboards from the first years wait for this, and then expect the character to be there
  scripts->flush();
  scripts->startUnder(*world->game, true);
  scripts->startArrivals();
  scripts->flush();
  world->cleanUp();
  return true;
}
void close() {
  const bool ran = world || scripts;   // without a game, the memory may belong to a stage
  if (scripts) { scripts->close(); drop(scripts); scripts = nullptr; }
  if (world) { world->cleanUp(); world->~World(); world = nullptr; }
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
// A short tap, or a key: what lies under that place of the screen? Then the tool in the hand is used
static bool aim(float x, float y) {
  Player *p = (Player *)world->find(world->players->local); MouseObject *m = p ? (MouseObject *)world->find(p->mouse) : nullptr; Humanoid *h = human();
  if (!m) return false;
  struct Own { World *w; uint16_t group; } own = { world, (uint16_t)(h ? h->walker.group : 0) };
  auto seen = [](int id, void *d) { Own &o = *(Own *)d; const Body &b = o.w->scene[id]; return b.owner && b.transparency < 250 && !(b.group && b.group == o.group); };
  const View &v = world->scene.view; V3 way = render::ray(v, x, y); Hit hit;
  bool found = world->physics.raycast(v.cf.p, way * 1000, hit, seen, &own);
  m->from = v.cf.p; m->hit = found ? hit.point : v.cf.p + way * 1000; m->target = World::link(found ? (Object *)world->scene[hit.body].owner : nullptr); m->x = x; m->y = y;
  if (h) h->target = m->hit;
  if (MouseObject *theirs = (MouseObject *)world->find(p->toolMouse)) { theirs->hit = m->hit; theirs->from = m->from; theirs->target = m->target; theirs->x = x; theirs->y = y; }   // the one that belongs to the tool
  return true;
}

static void mouse(int event) {   // tells both: the player's own one and the one of the tool
  Player *p = (Player *)world->find(world->players->local);
  if (!p) return;   // a script has removed him
  Object *m = world->find(p->mouse), *theirs = world->find(p->toolMouse); Held alive(theirs);
  if (m) m->fire(MOUSE_MEMBERS[event]);
  if (theirs) theirs->fire(MOUSE_MEMBERS[event]);
}
static void press(float x, float y) {
  if (pressing || !aim(x, y)) return;
  pressing = true;
  Player *p = (Player *)world->find(world->players->local); MouseObject *m = (MouseObject *)world->find(p->mouse); Humanoid *h = human(); const View &v = world->scene.view; Held alive(p);
  if (Object *t = world->find(m->target)) if (Object *c = t->findClass(ClickDetectorClass)) if (length(t->world.find(m->target) ? ((BasePart *)t)->where().p - (h && h->root() ? h->root()->where().p : v.cf.p) : V3{}) <= ((ClickDetector *)c)->reach + 8) { Value w = Value::of((Object *)p); c->fire(CLICK_MEMBERS[CD_MouseClick], &w, 1); }
  mouse(MO_Button1Down);
  Object *held = world->find(p->held);
  if (held && &held->cls == &ToolClass && ((Tool *)held)->enabled) held->fire(TOOL_MEMBERS[TO_Activated]);
  scripts->flush();
}
static void letGo() {
  if (!pressing) return;
  pressing = false;
  Player *p = (Player *)world->find(world->players->local); Object *held = p ? world->find(p->held) : nullptr;
  if (held && &held->cls == &ToolClass) held->fire(TOOL_MEMBERS[TO_Deactivated]);
  mouse(MO_Button1Up);
  scripts->flush();
}
// A finger that rests in one place holds the button, for jet boots and the like
static void holdFingers() {
  Player *p = (Player *)world->find(world->players->local);
  for (auto &f : fingers) if (f.job == f.LOOK && !f.holds && f.moved < 24 && world->time - f.since > 0.3 && p && p->held.id) { f.holds = true; press(f.x, f.y); }
}
// The tools the player has, in the same order all the time: first the one in the hand, if it was the first, and so on
static Object *toolAt(int i) {
  Player *p = world ? (Player *)world->find(world->players->local) : nullptr; Object *pack = p ? p->findClass(BackpackClass) : nullptr, *c = p ? world->find(p->character) : nullptr;
  auto born = [](Object *o) { return &o->cls == &ToolClass ? ((Tool *)o)->born : ((HopperBin *)o)->born; };   // in the order of creation
  uint32_t last = 0;
  for (;; i--) {
    Object *best = nullptr;
    Object *const places[2] = { pack, c };
    for (Object *o : places) if (o) for (int k = 0; k < o->children.n(); k++) { Object *t = o->children[k]; if ((&t->cls == &ToolClass || &t->cls == &HopperBinClass) && born(t) > last && (!best || born(t) < born(best))) best = t; }
    if (!best || i == 0) return best;
    last = born(best);
  }
}
bool tool(int i, char *name, int size, bool &held) {
  Object *t = toolAt(i); Player *p = t ? (Player *)world->find(world->players->local) : nullptr;
  if (!t) return false;
  snprintf(name, size, "%s", t->name()); held = world->find(p->held) == t;
  return true;
}
void equip(int i) { Object *t = world && !stopped[0] ? toolAt(i) : nullptr; if (t) { world->players->equip(*(Player *)world->find(world->players->local), t); scripts->flush(); } }
const char *shownText(bool &small) {   // a Message fills the middle of the screen, a Hint a line at the top
  if (!world || !world->messages.count) return nullptr;
  Message *m = (Message *)world->messages[world->messages.count - 1]; small = &m->cls == &HintClass;
  return m->text.size() ? m->text.get() : nullptr;
}
static void askJump() { Object *uis = world->service("UserInputService"); uis->fire(INPUT_MEMBERS[I_JumpRequest]); if (Humanoid *h = human()) h->jump = true; }

void input(const Event &e) {
  if (!world || stopped[0]) return;
  if (e.kind == Event::KEY_DOWN || e.kind == Event::KEY_UP) {
    bool down = e.kind == Event::KEY_DOWN; int code = keyCode(e.key);
    static const int MOVES[8] = { 'w', 's', 'a', 'd', 32, 273, 274, 0 };
    for (int i = 0; i < 7; i++) if (code == MOVES[i]) held[i] = down;
    if (code == 32 && down) askJump();
    if (down && code >= '1' && code <= '9') equip(code - '1');
    if (code == 13 || code == 'f') { if (down) press(400, 200); else letGo(); }
    if (Player *p = (Player *)world->find(world->players->local)) if (Object *m = world->find(p->mouse)) { char k[2] = { (char)code, 0 }; if (code < 127) { Held alive(p); Value v = Value::of(k); m->fire(MOUSE_MEMBERS[down ? MO_KeyDown : MO_KeyUp], &v, 1); if (Object *own = world->find(p->toolMouse)) own->fire(MOUSE_MEMBERS[down ? MO_KeyDown : MO_KeyUp], &v, 1); } }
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
    f.object = newInput(7, 0, e.x, e.y); f.moved = 0; f.since = world->time; f.holds = false;
    if (f.object) tell(f.object, I_Began, f.job != f.LOOK);
  } else {
    if (f.job == f.STICK) { shown.knobX += dx; shown.knobY += dy; if (e.kind == Event::TOUCH_UP) shown.stick = false; }
    f.moved += fabsf(dx) + fabsf(dy);
    if (f.job == f.LOOK) { turnX += dx; turnY += dy; }
    const bool tapped = e.kind == Event::TOUCH_UP && f.job == f.LOOK && f.moved < 24 && world->time - f.since < 0.45;
    if (f.job == f.JUMP && e.kind == Event::TOUCH_UP) shown.jumping = false;
    if (f.object) {
      f.object->position = { (float)e.x, (float)e.y, 0 }; f.object->delta = { dx, dy, 0 }; f.object->state = e.kind == Event::TOUCH_UP ? 2 : 1;
      tell(f.object, e.kind == Event::TOUCH_UP ? I_Ended : I_Changed, f.job != f.LOOK);
      if (e.kind == Event::TOUCH_UP && f.object) { f.object->release(); f.object = nullptr; }
    }
    if (e.kind == Event::TOUCH_UP) f.job = f.NONE;
    if (e.kind != Event::TOUCH_UP) { if (f.holds && aim(e.x, e.y)) mouse(MO_Move); }
    else if (f.holds) { f.holds = false; letGo(); }
    else if (tapped) { press(e.x, e.y); letGo(); }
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
    if (r && s->id != followed) { followed = s->id; const CF &w = r->where(); yaw = atan2f(w.r[2], w.r[8]); }   // somebody new: begin behind his back
    if (((Humanoid *)s)->dead && s->parent) if (Object *head = s->parent->findChild("Head")) if (isA(head->cls, BasePartClass)) r = (BasePart *)head;   // the root falls through the floor, so look at the head
    if (r && r->body >= 0) { b = &world->scene[r->body]; up = 1.5f; } }
  else if (s && isA(s->cls, BasePartClass) && ((BasePart *)s)->body >= 0) b = &world->scene[((BasePart *)s)->body];
  if (!b) return;
  V3 eye = b->shownAt().p + V3{ 0, up, 0 };
  CF turn = angles(0, yaw, 0) * angles(pitch, 0, 0);
  V3 back = turn.back(); float room = zoom; Hit hit; Own own = { world, b->group };
  auto solid = [](int id, void *d) { Own &o = *(Own *)d; Body &q = o.w->scene[id]; return q.solid && q.transparency < 128 && (!q.group || q.group != o.group); };
  if (world->physics.raycast(eye, back * (zoom + 0.5f), hit, solid, &own)) room = fmaxf(hit.distance - 0.5f, 0.6f);
  seen = room < seen ? room : seen + (room - seen) * fminf(1, dt * 6);   // jumps closer at once, moves away gently
  turn.p = eye + back * seen;
  c->cf = turn; c->focus = at(eye);
}

static void fire(int event, const Value *v, int n) { world->service("RunService")->fire(RUN_MEMBERS[event], v, n); scripts->flush(); }
template <class F> static void humans(F f) { for (int i = 0; i < world->humanoids.count; i++) { Humanoid &h = *world->humanoids[i]; Held alive(&h); f(h); } }   // his own events may remove him
static float smooth(float &v, uint32_t us) { return v += (us / 1000.0f - v) * 0.1f; }

void update(float dt) {
  if (!world || stopped[0]) return;
  World &w = *world; Scripts &s = *scripts;
  uint32_t t0 = hw::micros();
  w.time += dt;
  walk(); holdFingers();
  Value step[2] = { Value::of(w.time), Value::of((double)dt) }, delta = Value::of((double)dt);
  fire(R_PreAnimation, &delta, 1); fire(R_Stepped, step, 2); fire(R_PreSimulation, &delta, 1);
  for (int i = 0; i < s.tweens.count;) { Tween *t = s.tweens[i]; if (t->step(dt)) i++; else { int k = s.tweens.find(t); if (k >= 0) s.tweens.removeAt(k); t->release(); } }
  s.flush();
  uint32_t t1 = hw::micros();
  leftover = fminf(leftover + dt, 4 * Physics::STEP);   // after a long pause, do not try to catch up for ever
  while (leftover >= Physics::STEP) {
    leftover -= Physics::STEP;
    humans([](Humanoid &h) { h.before(); });
    w.beforeStep(Physics::STEP);
    w.findJoints();
    w.physics.step();
    humans([](Humanoid &h) { h.after(Physics::STEP); });
    s.flush();
  }
  uint32_t t2 = hw::micros();
  // When many pieces move, the physics may take a third of the time for a picture. Once is no reason: it may have been
  // something that only happens now and then
  { static int late = 0; float &spare = w.physics.spare; const uint32_t us = t2 - t1; if (us < 13000) late = 0; if (us > 13000 && ++late > 1) spare = fmaxf(spare * 0.85f, 0.05f); else if (us < 10000) spare = fminf(spare * 1.03f, 1); }
  s.clean(); s.startArrivals(); s.wake(w.time); fire(R_Heartbeat, &delta, 1); fire(R_PostSimulation, &delta, 1);
  w.players->step(dt); s.flush();
  humans([&](Humanoid &h) { h.animate(dt); });
  w.findJoints(); w.afterFrame(dt);
  w.physics.drawBetween(leftover / Physics::STEP);
  follow(dt);
  s.renderStep(dt); fire(R_PreRender, &delta, 1); fire(R_RenderStepped, &delta, 1);
  w.cleanUp();
  uint32_t t3 = hw::micros();
  smooth(count.scriptMs, t1 - t0 + t3 - t2); smooth(count.physicsMs, t2 - t1);
  if (s.outOfMemory) snprintf(stopped, sizeof stopped, "The game needs more than its %.2g MB of memory for scripts.", s.room() / 1048576.0);
}

void render() {
  if (!world) return;
  if (Camera *c = (Camera *)world->find(world->workspace->camera)) { world->scene.view.cf = c->cf; world->scene.view.fov = clampf(c->fov, 1, 120); }
  // Seen from inside the character's head, its own body would only be in the way
  Humanoid *h = human(); bool close = seen < 1.5f; Camera *cam = (Camera *)world->find(world->workspace->camera);
  if (h && h->parent) for (int i = 0; i < h->parent->children.n(); i++) { Object *o = h->parent->children[i]; if (isA(o->cls, BasePartClass) && ((BasePart *)o)->body >= 0) world->scene[((BasePart *)o)->body].visible = ((BasePart *)o)->look->transparency < 0.98f && !(close && cam && cam->type == 5); }
  uint32_t t0 = hw::micros();
  render::draw(world->scene);
  renderUs = hw::micros() - t0; smooth(count.renderMs, renderUs);
}
void pictureTook(uint32_t us) { if (world && renderUs && !first) render::restTook(us > renderUs ? us - renderUs : 1); if (renderUs) first = false; renderUs = 0; }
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
  if (i < l->children.n()) {
    Object *o = l->children[i]; snprintf(name, nameSize, "%s", o->name()); value[0] = 0;
    if (&o->cls == classNamed("IntValue")) snprintf(value, valueSize, "%d", ((IntValue *)o)->value);
    else if (&o->cls == classNamed("NumberValue")) snprintf(value, valueSize, "%g", ((NumberValue *)o)->value);
    else if (&o->cls == classNamed("StringValue")) snprintf(value, valueSize, "%s", ((StringValue *)o)->value.get());
  }
  return l->children.n();
}
Numbers numbers() {
  Numbers n = count;
  if (world) { n.parts = world->scene.count(); n.objects = world->objectCount(); n.drawn = render::stats.drawn; n.luauMemory = scripts->vm.memoryUsed(); }
  n.engineMemory = memoryUsed();
  return n;
}
Costs costs() {
  Costs c = { 0, render::stats.sortUs / 1000.0f, render::stats.drawUs / 1000.0f, 0, 0, 0, render::stats.leftOut, 0, 0, 1, "" };
  if (world) {
    const Physics &p = world->physics; c.arranged = p.arranged; c.pieces = p.movers.count; c.spare = p.spare;
    for (int i = 0; i < c.pieces; i++) { const Mover &m = *p.movers[i]; if (m.asleep) continue; c.awake++; if (m.parts.count > c.parts) { c.parts = m.parts.count; c.speed = length(m.velocity); if (Object *o = (Object *)world->scene[m.body].owner) c.name = o->name(); } }
    const uint32_t t = hw::micros(); if (!world->physics.arrange()) world->jointsChanged = true; c.arrange = (hw::micros() - t) / 1000.0f;
  }
  return c;
}

}
}
