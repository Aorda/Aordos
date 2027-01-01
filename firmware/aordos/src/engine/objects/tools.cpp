#include "tools.h"
#include <math.h>
#include <string.h>
#include "world.h"

namespace engine {

static const uint8_t NEW = Class::CREATABLE, LOOSE = Class::CREATABLE | Class::LOOSE;

// ==== Tools ====
static void turnGrip(Tool &t, int column, V3 v) { float *r = t.grip.r; r[column] = v.x; r[column + 3] = v.y; r[column + 6] = v.z; }   // the script sets all three directions, one after the other
#define SIDE(name, get, put) WORKED_OUT(name, VECTOR3, [](const Object &o) { return Value::of(((const Tool &)o).grip.get); }, [](Object &o, const Value &v) { Tool &t = (Tool &)o; put; t.regrip(); })
const Member TOOL_MEMBERS[] = { EVENT("Activated"), EVENT("Deactivated"), EVENT("Equipped"), EVENT("Unequipped"), STORED(Tool, enabled, "Enabled", BOOL), STORED(Tool, needsHandle, "RequiresHandle", BOOL), STORED(Tool, canDrop, "CanBeDropped", BOOL),
  STORED(Tool, grip, "Grip", CFRAME),
  SIDE("GripPos", p, t.grip.p = v.v), SIDE("GripRight", right(), turnGrip(t, 0, v.v)), SIDE("GripUp", up(), turnGrip(t, 1, v.v)), SIDE("GripForward", back() * -1, turnGrip(t, 2, v.v * -1)), STORED(Tool, tip, "ToolTip", TEXT), STORED(Tool, texture, "TextureId", TEXT) };
CLASS(ToolClass, "Tool", ModelClass, NEW, TOOL_MEMBERS, Tool);
Tool::Tool(World &w, const Class &c) : Model(w, c), born(++w.born) {}
HopperBin::HopperBin(World &w, const Class &c) : Object(w, c), born(++w.born) {}
void Tool::regrip() {   // old swords turn themselves in the hand by changing their grip
  Object *arm = parent ? parent->findChild("Right Arm") : nullptr, *w = arm ? arm->findChild("RightGrip") : nullptr;
  if (!w || &w->cls != &WeldClass) return;
  JointInstance &j = *(JointInstance *)w; if (!j.c1.set(grip)) world.full();
  if (!j.moves) j.moves = world.jointsChanged = true;
  world.physics.jointsMoved = true;
}
const Member HOPPER_MEMBERS[] = { EVENT("Selected"), EVENT("Deselected"), STORED(HopperBin, kind, "BinType", INT), STORED(HopperBin, texture, "TextureId", TEXT) };
CLASS(HopperBinClass, "HopperBin", ObjectClass, NEW, HOPPER_MEMBERS, HopperBin);
PLAIN(BackpackClass, "Backpack", ObjectClass, 0, Folder);
const Member MOUSE_MEMBERS[] = { EVENT("Button1Down"), EVENT("Button1Up"), EVENT("Move"), EVENT("KeyDown"), EVENT("KeyUp"),
  READABLE("Hit", CFRAME, [](const Object &o) { return Value::of(at(((const MouseObject &)o).hit)); }), READABLE("Origin", CFRAME, [](const Object &o) { return Value::of(at(((const MouseObject &)o).from)); }),
  { Member::PROPERTY, "Target", Type::OBJECT, Member::READ_ONLY | Member::NO_SAVE, (uint16_t)offsetof(MouseObject, target), 0, nullptr, nullptr },
  STORED(MouseObject, x, "X", FLOAT), STORED(MouseObject, y, "Y", FLOAT), STORED(MouseObject, icon, "Icon", TEXT) };
CLASS(MouseClass, "Mouse", ObjectClass, 0, MOUSE_MEMBERS, MouseObject);

void endMouse(World &w, Player &p) { if (Object *m = w.find(p.toolMouse)) { p.toolMouse = Link(); m->destroy(); m->release(); } }
Object *newMouse(World &w, Player &p) {
  endMouse(w, p);
  Object *m = w.create(MouseClass); if (!m) return w.find(p.mouse);
  m->hold(); p.toolMouse = World::link(m);
  if (MouseObject *now = (MouseObject *)w.find(p.mouse)) { MouseObject &n = *(MouseObject *)m; n.hit = now->hit; n.from = now->from; n.target = now->target; n.x = now->x; n.y = now->y; }
  return m;
}

// Puts a tool into the hand, or takes it away, when it came into the character or left it in the meantime
void Players::holdTool(Player &p) {
  Held alive(&p), character(world.find(p.character)), before(world.find(p.held));
  // Roblox's own animation script waits for a StringValue called "toolanim", plays what it says, and removes it
  if (Object *t = world.find(p.held)) if (Object *a = t->findChild("toolanim")) { Object *c = world.find(p.character); Humanoid *h = c ? (Humanoid *)c->findClass(HumanoidClass) : nullptr; if (h && &a->cls == &StringValueClass && !strcmp(((StringValue *)a)->value.get(), "Slash")) h->swing = 1;   // for "Lunge" the arm stays where it is, pointing forward
    a->destroy(); }
  Object *c = world.find(p.character), *old = world.find(p.held);
  if (old && &old->cls == &HopperBinClass) return;   // these have nothing to hold
  Tool *t = c && c->parent ? (Tool *)c->findClass(ToolClass) : nullptr;
  if ((Object *)t == old && (t || !p.held.id)) return;
  Held now(t);
  auto human = [&] { return c && isA(c->cls, ModelClass) ? ((Model *)c)->human : nullptr; };   // asked anew after every event, because its handlers may have removed him
  Object *arm = c ? c->findChild("Right Arm") : nullptr;
  if (arm) if (Object *grip = arm->findChild("RightGrip")) grip->destroy();
  if (Humanoid *h = human()) h->holding = false;
  p.held = World::link(t);
  if (old && !old->destroyed) old->fire(TOOL_MEMBERS[TO_Unequipped]);
  endMouse(world, p);
  if (!t || t->parent != c) { p.held = Link(); return; }   // an event may have changed everything
  arm = c->findChild("Right Arm");
  Object *handle = t->findChild("Handle");
  if (arm && handle && isA(handle->cls, BasePartClass)) if (JointInstance *w = (JointInstance *)world.create(WeldClass)) {
    w->hold(); w->setName("RightGrip", 9); w->part0 = World::link(arm); w->part1 = World::link(handle); w->moves = true;
    if (!w->c0.set(at({ 0, -1, 0 }) * angles(-(float)M_PI / 2, 0, 0)) || !w->c1.set(t->grip) || w->setParent(arm)) world.full();
    w->release();
    if (Humanoid *h = t->parent == c ? human() : nullptr) {
      h->holding = true;
      struct Walk { static void go(Object &o, uint16_t group) { for (int i = 0; i < o.children.n(); i++) { Object *k = o.children[i]; if (isA(k->cls, BasePartClass) && ((BasePart *)k)->body >= 0) { Body &b = o.world.scene[((BasePart *)k)->body]; b.group = group; b.solid = false; } go(*k, group); } } };
      Walk::go(*t, h->walker.group);
    }
  }
  Object *m = newMouse(world, p); Held mouse(m); Value v = Value::of(m); t->fire(TOOL_MEMBERS[TO_Equipped], &v, 1);
}
void Players::equip(Player &p, Object *tool) {
  Object *c = world.find(p.character), *pack = p.findClass(BackpackClass), *now = world.find(p.held);
  if (!c || !pack) return;
  Held alive(&p), character(c), bag(pack), before(now), wanted(tool);
  if (now && &now->cls == &HopperBinClass) { p.held = Link(); now->fire(HOPPER_MEMBERS[HB_Deselected]); endMouse(world, p); }
  for (int i = c->children.n() - 1; i >= 0; i--) if (i < c->children.n() && &c->children[i]->cls == &ToolClass) c->children[i]->setParent(pack);
  if (tool && tool != now && !tool->destroyed) {
    if (&tool->cls == &HopperBinClass) { holdTool(p); p.held = World::link(tool); Object *m = newMouse(world, p); Held mouse(m); Value v = Value::of(m); tool->fire(HOPPER_MEMBERS[HB_Selected], &v, 1); return; }
    tool->setParent(c);
  }
  holdTool(p);
}

// ==== Explosions ====
const Member EXPLOSION_MEMBERS[] = { EVENT("Hit"), STORED(Explosion, position, "Position", VECTOR3), STORED(Explosion, radius, "BlastRadius", FLOAT), STORED(Explosion, pressure, "BlastPressure", FLOAT), STORED(Explosion, breaks, "DestroyJointRadiusPercent", FLOAT), ENUMERATED(Explosion, kind, "ExplosionType", E_ExplosionType) };
CLASS(ExplosionClass, "Explosion", ObjectClass, NEW, EXPLOSION_MEMBERS, Explosion);
void Explosion::entered() { if (world.explosions.add(this)) hold(); else world.full(); }   // it goes off with the next physics step

static bool hasShield(Object *part) { Object *m = part ? part->parent : nullptr; return m && m->findClass(ForceFieldClass); }
void World::explode(V3 where, float radius, float pressure, Object *source, float breaks) {
  radius = clampf(radius, 0, 100);
  List<int> hit; physics.inBall(where, radius, hit);
  List<Object *> parts, torn;
  for (int i = 0; i < hit.count; i++) if (Object *o = (Object *)scene[hit[i]].owner) if (parts.add(o)) o->hold();
  // Scripts hear of it first, so they can still mark whoever is about to die
  if (source) for (int i = 0; i < parts.count; i++) { V3 d = ((BasePart *)parts[i])->where().p - where; Value v[2] = { Value::of(parts[i]), Value::of((double)length(d)) }; source->fire(EXPLOSION_MEMBERS[EX_Hit], v, 2); }
  for (int i = 0; i < parts.count; i++) {   // then everything comes loose, and is thrown about
    BasePart &p = *(BasePart *)parts[i];
    if (p.body < 0 || p.look->anchored || hasShield(&p)) continue;
    if (length(p.where().p - where) <= radius * breaks + scene[p.body].radius) torn.add(&p);
  }
  breakJoints(torn.data, torn.count);
  for (int i = 0; i < humanoids.count; i++) { Held alive(humanoids[i]); humanoids[i]->before(); }   // who lost his neck dies now, so that his parts fly as well
  findJoints();
  // What sleeps does not give way in the first moment, so it would swallow the whole blast
  for (int i = 0; i < physics.movers.count; i++) { Mover &m = *physics.movers[i]; if (m.asleep && length(scene[m.body].cf.p - where) < radius * 2.5f + scene[m.body].radius) physics.wake(m.body); }
  for (int i = 0; i < parts.count; i++) {
    BasePart &p = *(BasePart *)parts[i];
    V3 d = p.where().p - where; float far = length(d);
    if (p.body >= 0 && !hasShield(&p)) if (Mover *m = scene[p.body].mover) {
      float speed = clampf(pressure / 500000, 0, 4) * 62 * (1 - 0.6f * clampf(far / fmaxf(radius, 0.1f), 0, 1)), mass = p.mass(); V3 way = unit(unit(d) + V3{ 0, 0.6f, 0 });
      m->flying = 0.35f;
      const float twist = d.x * 2.4f + d.y * 5.1f + d.z * 3.7f; const V3 size = p.look->size;   // where it is hit, so that it tumbles
      physics.push(p.body, way * (speed * fminf(mass, m->mass)), p.where().p + V3{ sinf(twist) * size.x * 0.22f, cosf(twist * 1.7f) * size.y * 0.22f, cosf(twist) * size.z * 0.22f });
    }
  }
  for (int i = 0; i < parts.count; i++) parts[i]->release();
  int ball = scene.add();   // the fireball
  if (ball < 0) return;
  Body &b = scene[ball]; b.shape = BALL; b.glows = true; b.solid = b.touchable = b.queryable = false; b.anchored = true; b.owner = nullptr; b.color = { 255, 240, 190 };
  scene.place(ball, at(where)); scene.resize(ball, { 1, 1, 1 });
  if (!blasts.add({ ball, 0, radius })) scene.remove(ball);
}

// ==== What pushes parts ====
static const Member MOVER_V[] = { STORED(BodyMover, goal, "Velocity", VECTOR3), STORED(BodyMover, goal, "velocity", VECTOR3), STORED(BodyMover, limit, "MaxForce", VECTOR3), STORED(BodyMover, limit, "maxForce", VECTOR3), STORED(BodyMover, strength, "P", FLOAT) },
  MOVER_F[] = { STORED(BodyMover, goal, "Force", VECTOR3), STORED(BodyMover, goal, "force", VECTOR3) },
  MOVER_P[] = { STORED(BodyMover, goal, "Position", VECTOR3), STORED(BodyMover, goal, "position", VECTOR3), STORED(BodyMover, limit, "MaxForce", VECTOR3), STORED(BodyMover, limit, "maxForce", VECTOR3), STORED(BodyMover, strength, "P", FLOAT), STORED(BodyMover, damping, "D", FLOAT) };
Class BodyMoverClass = { "BodyMover", &ObjectClass, 0, nullptr, 0, nullptr };
Class BodyVelocityClass = { "BodyVelocity", &BodyMoverClass, NEW, MOVER_V, COUNT(MOVER_V), [](World &w) -> Object * { BodyMover *m = new BodyMover(w, BodyVelocityClass); if (m) m->goal = { 0, 2, 0 }; return m; } };
CLASS(BodyForceClass, "BodyForce", BodyMoverClass, NEW, MOVER_F, BodyMover);
Class BodyPositionClass = { "BodyPosition", &BodyMoverClass, NEW, MOVER_P, COUNT(MOVER_P), [](World &w) -> Object * { BodyMover *m = new BodyMover(w, BodyPositionClass); if (m) { m->goal = { 0, 50, 0 }; m->strength = 10000; } return m; } };
void BodyMover::entered() { if (!world.pushers.add(this)) world.full(); }
void BodyMover::left() { int i = world.pushers.find(this); if (i >= 0) world.pushers.removeFast(i); }
void BodyMover::changed(const Member &) { if (inWorkspace && parent && isA(parent->cls, BasePartClass) && ((BasePart *)parent)->body >= 0) world.physics.wake(((BasePart *)parent)->body); }   // what was asleep was content with the old values
// A character walks by itself and is no loose part, but jet boots and sword lunges push it all the same
void BodyMover::pushPlayer(float dt) {
  Humanoid *h = parent->parent && isA(parent->parent->cls, ModelClass) ? ((Model *)parent->parent)->human : nullptr;
  if (!h || h->dead) return;
  Walker &w = h->walker; const float MASS = 9.6f, most = dt / MASS; V3 want;   // the mass of Roblox's old body
  if (&cls == &BodyForceClass) { w.velocity += goal * most; if (goal.y * most > world.physics.gravity * dt) { w.grounded = false; w.sinceGround = 1; } return; }
  if (&cls == &BodyVelocityClass) want = goal - w.velocity; else want = (goal - ((BasePart *)parent)->where().p) * (strength * most) - w.velocity * fminf(damping * most, 1);
  if (!w.grounded) want.y += world.physics.gravity * dt;
  auto cut = [&](float v, float l) { l = fabsf(l) * most; return clampf(v, -l, l); };
  const V3 v = { cut(want.x, limit.x), cut(want.y, limit.y), cut(want.z, limit.z) };
  if (w.grounded && v.y <= world.physics.gravity * dt) { w.velocity.x += v.x; w.velocity.z += v.z; return; }   // too weak to lift him
  w.velocity += v; w.grounded = false; w.sinceGround = 1;
}
void BodyMover::push(float dt) {
  if (!parent || !isA(parent->cls, BasePartClass) || ((BasePart *)parent)->body < 0) return;
  Mover *m = world.scene[((BasePart *)parent)->body].mover;
  if (!m) { pushPlayer(dt); return; }
  if (m->waits) return;   // it does not fall in this step either
  const float most = dt / m->mass;
  if (&cls == &BodyForceClass) { m->velocity += goal * most; if (dot(goal, goal) > 0) m->asleep = false; return; }
  const V3 ask = &cls == &BodyVelocityClass ? goal : goal - ((BasePart *)parent)->where().p; auto asks = [](float a, float l) { return l != 0 && fabsf(a) > 0.02f; };
  const bool moves = asks(ask.x, limit.x) || asks(ask.y, limit.y) || asks(ask.z, limit.z);   // otherwise it is there already, or switched off by a limit of 0, like in parked tanks
  if (m->asleep && !moves) return;
  V3 v = m->velocity, want;   // the change of speed that would be needed, also against gravity
  if (&cls == &BodyVelocityClass) want = goal - v; else want = (goal - ((BasePart *)parent)->where().p) * (strength * most) - v * fminf(damping * most, 1);
  want.y += world.physics.gravity * dt;
  auto cut = [&](float w, float l) { l = fabsf(l) * most; return clampf(w, -l, l); };
  m->velocity += { cut(want.x, limit.x), cut(want.y, limit.y), cut(want.z, limit.z) }; if (moves) { m->asleep = false; m->calm = 0; }
}

// ==== Shields, clicks, messages ====
PLAIN(ForceFieldClass, "ForceField", ObjectClass, LOOSE, Folder);
const Member CLICK_MEMBERS[] = { EVENT("MouseClick"), STORED(ClickDetector, reach, "MaxActivationDistance", FLOAT) };
CLASS(ClickDetectorClass, "ClickDetector", ObjectClass, NEW, CLICK_MEMBERS, ClickDetector);
static const Member MESSAGE_MEMBERS[] = { STORED(Message, text, "Text", TEXT) };
CLASS(MessageClass, "Message", ObjectClass, NEW, MESSAGE_MEMBERS, Message);
PLAIN(HintClass, "Hint", MessageClass, NEW, Message);
void Message::entered() { if (!world.messages.add(this)) world.full(); }
void Message::left() { int i = world.messages.find(this); if (i >= 0) world.messages.removeAt(i); }

// ==== Classes that only remember what scripts write into them ====
Class LooseClass = { "LooseInstance", &ObjectClass, 0, nullptr, 0, nullptr };
#define X(n) PLAIN(n##Class, #n, LooseClass, LOOSE, Folder);
LOOSE_CLASSES(X)
#undef X
#define X(n) PLAIN(n##Class, #n, LooseClass, Class::SERVICE | Class::LOOSE, Service);
LOOSE_SERVICES(X)
#undef X

// ==== The world's part in all this ====
void World::beforeStep(float dt) {
  if (physics.lost && time >= placeAgain && !physics.findPlaces()) { full(); placeAgain = time + 0.2; }
  if (explosions.count) {
    List<Object *> now; now.swap(explosions);
    for (int i = 0; i < now.count; i++) { Explosion &e = *(Explosion *)now[i]; if (e.parent) explode(e.position, e.radius, e.pressure, &e, e.breaks); e.setParent(nullptr); e.release(); }
  }
  if (motors) {   // old motors turn to their angle by themselves
    motors = false;
    for (int i = 0; i < joints.count; i++) {
      MotorInstance &j = *(MotorInstance *)joints[i];
      if (&j.cls != &MotorClass || j.desired == j.current) continue;
      const float most = fabsf(j.fastest) * 30 * dt, way = j.desired - j.current;
      j.current = fabsf(way) <= most ? j.desired : j.current + (way > 0 ? most : -most);
      j.transform = angles(0, 0, j.current); physics.jointsMoved = true; if (most > 0 && j.current != j.desired) motors = true;
    }
  }
  if (pushers.count) { findJoints(); for (int i = 0; i < pushers.count; i++) ((BodyMover *)pushers[i])->push(dt); }
}
void World::afterFrame(float dt) {   // fireballs grow and cool down
  for (int i = blasts.count - 1; i >= 0; i--) {
    Blast &x = blasts[i]; x.time += dt / 0.45f;
    if (x.time >= 1) { scene.remove(x.body); blasts.removeFast(i); continue; }
    Body &b = scene[x.body]; float t = x.time, s = x.size * 1.7f * (1 - (1 - t) * (1 - t) * (1 - t)) + 1;
    scene.resize(x.body, { s, s, s });
    static const V3 HEAT[] = { { 255, 245, 200 }, { 255, 205, 70 }, { 245, 110, 30 }, { 90, 70, 65 } };
    int k = (int)(t * 2.999f); V3 c = lerp(HEAT[k], HEAT[k + 1], t * 2.999f - k); b.color = { (uint8_t)c.x, (uint8_t)c.y, (uint8_t)c.z }; b.transparency = (uint8_t)(40 + t * 190);
  }
}

// Bricks stick together where studs meet inlets, or where one side is made for it
struct Joining { World *w; const Object *under; bool all; void (*tell)(float); int parts, done; };
static int surfaceTowards(const BasePart &p, V3 way) {   // the kind of the side that looks this way
  V3 d = unrotate(p.where(), way); float x = fabsf(d.x), y = fabsf(d.y), z = fabsf(d.z);
  return p.look->surfaces[x > y && x > z ? (d.x > 0 ? 0 : 3) : y > z ? (d.y > 0 ? 1 : 4) : (d.z > 0 ? 2 : 5)];
}
static bool sticks(int a, int b, V3 n, void *data) {
  Joining &j = *(Joining *)data; const Body &x = j.w->scene[a], &y = j.w->scene[b];
  if (!x.owner || !y.owner || x.group || y.group || (x.anchored && y.anchored)) return false;
  if (&((Object *)x.owner)->cls == &TerrainClass || &((Object *)y.owner)->cls == &TerrainClass) return false;   // it has no sides
  if (b < a && ((Object *)y.owner)->isUnder(j.under)) return false;   // it was asked already, from the other side
  int s = surfaceTowards(*(BasePart *)x.owner, n), t = surfaceTowards(*(BasePart *)y.owner, -n);
  auto glue = [](int k) { return k == 1 || k == 2; };
  if (glue(s) || glue(t)) return true;
  if (x.shape == BALL || y.shape == BALL) return false;   // studs need a flat side, but a welded trunk holds the ball of a tree
  return (s == 3 && (t == 4 || t == 5)) || (s == 4 && (t == 3 || t == 5)) || (s == 5 && t >= 3 && t <= 5);
}
bool World::joinSurfaces(Object &under, void (*tell)(float), int parts) {
  Joining j = { this, &under, true, tell, parts, 0 };
  struct Walk { static void go(Object &o, Joining &j) {
    if (isA(o.cls, BasePartClass) && ((BasePart &)o).body >= 0) { j.all &= j.w->physics.bond(((BasePart &)o).body, sticks, &j); if (++j.done % 64 == 0 && j.tell) j.tell(0.3f + 0.6f * fminf((float)j.done / j.parts, 1)); }
    for (int i = 0; i < o.children.n(); i++) go(*o.children[i], j);
  } };
  Walk::go(under, j); jointsChanged = true;
  return j.all;
}

}
