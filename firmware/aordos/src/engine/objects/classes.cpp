#include "classes.h"
#include "tools.h"
#include <initializer_list>
#include <stdio.h>
#include "world.h"

namespace engine {

static_assert(sizeof(void *) != 4 || (sizeof(Part) <= 64 && sizeof(JointInstance) <= 100), "levels have thousands of these. Is that new field needed in every single one?");
static const uint8_t NEW = Class::CREATABLE, SERVICE = Class::SERVICE;
static BasePart &part(Object &o) { return (BasePart &)o; }
static const BasePart &part(const Object &o) { return (const BasePart &)o; }

// ==== Parts ====
static const float DEGREES = 180 / (float)M_PI;
static Humanoid *humanOf(const Object &o);
static Value speedOf(const Object &o) { const BasePart &p = part(o); return Value::of(p.body >= 0 ? o.world.scene.speed(p.body) : p.look->velocity); }
static Value spinOf(const Object &o) { const BasePart &p = part(o); return Value::of(p.body >= 0 ? o.world.scene.spin(p.body) : p.look->spin); }
static void setSpeed(Object &o, const Value &v) { BasePart &p = part(o); o.world.findJoints();   // it may just have come loose
  if (p.body < 0) { if (!p.restyle([&](Look &l) { l.velocity = v.v; })) o.world.full(); } else { Physics &y = o.world.physics; y.setMotion(p.body, v.v, o.world.scene.spin(p.body)); if (Humanoid *h = humanOf(o)) h->walker.velocity = v.v; } }
static void setSpin(Object &o, const Value &v) { BasePart &p = part(o); o.world.findJoints(); if (p.body >= 0) o.world.physics.setMotion(p.body, o.world.scene.speed(p.body), v.v); else if (!p.restyle([&](Look &l) { l.spin = v.v; })) o.world.full(); }
const Member BASEPART_MEMBERS[] = {
  { Member::PROPERTY, "CFrame", Type::CFRAME, 0, 0, 0, [](const Object &o) { return Value::of(part(o).where()); }, [](Object &o, const Value &v) { part(o).place(v.cf, false); o.changedProperty(BASEPART_MEMBERS[P_Position]); } },
  WORKED_OUT("Position", VECTOR3, [](const Object &o) { return Value::of(part(o).where().p); }, [](Object &o, const Value &v) { CF c = part(o).where(); c.p = v.v; part(o).place(c, false); o.changedProperty(BASEPART_MEMBERS[P_CFrame]); }),
  EVENT("Touched"), EVENT("TouchEnded"),
  LOOKS(size, "Size", VECTOR3), LOOKS(color, "Color", COLOR), LOOKS(transparency, "Transparency", FLOAT),
  LOOKS(anchored, "Anchored", BOOL), LOOKS(canCollide, "CanCollide", BOOL), LOOKS(canTouch, "CanTouch", BOOL), LOOKS(canQuery, "CanQuery", BOOL),
  LOOKE(material, "Material", E_Material),
  WORKED_OUT("BrickColor", BRICK, [](const Object &o) { return Value::of(nearestBrickColor(part(o).look->color)); }, [](Object &o, const Value &v) { o.set(BASEPART_MEMBERS[P_Color], Value::color(colorFrom(v.brick->color.r, v.brick->color.g, v.brick->color.b))); }),
  WORKED_OUT("Orientation", VECTOR3, [](const Object &o) { const CF c = part(o).where(); const float *r = c.r; return Value::of(V3{ asinf(clampf(-r[5], -1, 1)) * DEGREES, atan2f(r[2], r[8]) * DEGREES, atan2f(r[3], r[4]) * DEGREES }); },
    [](Object &o, const Value &v) { CF c = angles(0, v.v.y / DEGREES, 0) * angles(v.v.x / DEGREES, 0, 0) * angles(0, 0, v.v.z / DEGREES); c.p = part(o).where().p; part(o).place(c); }),
  WORKED_OUT("Rotation", VECTOR3, [](const Object &o) { V3 a; toAngles(part(o).where(), a.x, a.y, a.z); return Value::of(a * DEGREES); },
    [](Object &o, const Value &v) { CF c = angles(v.v.x / DEGREES, v.v.y / DEGREES, v.v.z / DEGREES); c.p = part(o).where().p; part(o).place(c); }),
  WORKED_OUT("AssemblyLinearVelocity", VECTOR3, speedOf, setSpeed), WORKED_OUT("Velocity", VECTOR3, speedOf, setSpeed), WORKED_OUT("AssemblyAngularVelocity", VECTOR3, spinOf, setSpin), WORKED_OUT("RotVelocity", VECTOR3, spinOf, setSpin),
  READABLE("AssemblyMass", FLOAT, [](const Object &o) { const BasePart &p = part(o); o.world.findJoints(); Mover *m = p.body >= 0 ? o.world.scene[p.body].mover : nullptr; Value v = Value::of((double)(m ? m->mass : p.mass())); return v; }),
  READABLE("AssemblyRootPart", OBJECT, [](const Object &o) { const BasePart &p = part(o); o.world.findJoints(); return Value::of(p.body >= 0 ? (Object *)o.world.scene[o.world.scene[p.body].root].owner : const_cast<Object *>(&o)); }),
  LOOKU(reflectance, "Reflectance", FLOAT), LOOKU(castShadow, "CastShadow", BOOL), LOOKU(massless, "Massless", BOOL), LOOKS(locked, "Locked", BOOL), LOOKS(elasticity, "Elasticity", FLOAT), LOOKS(friction, "Friction", FLOAT),
  LOOKE(surfaces[0], "RightSurface", E_SurfaceType), LOOKE(surfaces[1], "TopSurface", E_SurfaceType), LOOKE(surfaces[2], "BackSurface", E_SurfaceType),
  LOOKE(surfaces[3], "LeftSurface", E_SurfaceType), LOOKE(surfaces[4], "BottomSurface", E_SurfaceType), LOOKE(surfaces[5], "FrontSurface", E_SurfaceType), LOOKE(form, "FormFactor", E_FormFactor) };
Class PVInstanceClass = { "PVInstance", &ObjectClass, 0, nullptr, 0, nullptr };
Class BasePartClass = { "BasePart", &PVInstanceClass, 0, BASEPART_MEMBERS, COUNT(BASEPART_MEMBERS), nullptr };
static const Member PART_MEMBERS[] = { LOOKE(kind, "Shape", E_PartType) };
CLASS(PartClass, "Part", BasePartClass, NEW, PART_MEMBERS, Part);
PLAIN(WedgePartClass, "WedgePart", BasePartClass, NEW, WedgePart);
PLAIN(CornerWedgeClass, "CornerWedgePart", BasePartClass, NEW, CornerWedgePart);
static const Member SPAWN_MEMBERS[] = { STORED(SpawnLocation, enabled, "Enabled", BOOL), STORED(SpawnLocation, neutral, "Neutral", BOOL), UNUSED(SpawnLocation, changes, "AllowTeamChangeOnTouch", BOOL),
  COPIED("TeamColor", BRICK, [](const Object &o) { return Value::of(brickColor(((const SpawnLocation &)o).team)); }, [](Object &o, const Value &v) { ((SpawnLocation &)o).team = v.brick->number; }), UNUSED(SpawnLocation, duration, "Duration", INT) };
template <class F> static Object *styled(BasePart *p, F f) { if (!p || p->restyle(f)) return p; delete p; return nullptr; }
Class SpawnClass = { "SpawnLocation", &PartClass, NEW, SPAWN_MEMBERS, COUNT(SPAWN_MEMBERS), [](World &w) { return styled(new SpawnLocation(w, SpawnClass), [](Look &l) { l.size = { 12, 1, 12 }; }); } };
// Aordos cannot show Roblox's voxel terrain. But houses are welded to it, and it must hold them. See also BasePart::show
Class TerrainClass = { "Terrain", &BasePartClass, 0, nullptr, 0, [](World &w) { return styled(new BasePart(w, TerrainClass), [](Look &l) { l.anchored = true; l.transparency = 1; l.canCollide = l.canTouch = l.canQuery = false; }); } };

static Humanoid *humanOf(const Object &o) { return o.parent && isA(o.parent->cls, ModelClass) ? ((Model *)o.parent)->human : nullptr; }
Shape Part::shape() const { static const Shape S[] = { BALL, BOX, CYLINDER, WEDGE, CORNER_WEDGE }; return S[look->kind]; }

void BasePart::show() {
  if (body < 0) return;
  Body &b = world.scene[body]; const Look &l = *look;
  b.shape = shape();
  V3 s = l.size;
  if (b.shape == BALL) s.x = s.y = s.z = fminf(s.x, fminf(s.y, s.z));   // balls and cylinders stay round
  if (b.shape == CYLINDER) s.y = s.z = fminf(s.y, s.z);
  world.scene.resize(body, s);
  auto c = [](float v) { return (uint8_t)(clampf(v, 0, 1) * 255 + 0.5f); };
  b.color = { c(l.color.x), c(l.color.y), c(l.color.z) }; b.transparency = c(l.transparency);
  b.visible = l.transparency < 0.98f; b.solid = l.canCollide; b.touchable = l.canTouch; b.queryable = l.canQuery || l.canCollide; b.anchored = l.anchored; b.material = l.material >> 4; b.bounce = (uint8_t)(255 * (l.elasticity < 0.5f ? fmaxf(l.elasticity, 0) * 0.6f : 0.3f + (fminf(l.elasticity, 1) - 0.5f) * 1.2f)); b.slide = (uint8_t)(255 * clampf(l.friction * 1.5f, 0, 1)); b.glows = l.material == 288;   // Neon
  const Object *decal = children.n() ? findChild("face") : nullptr; b.face = decal && &decal->cls == &DecalClass;
  if (&cls == &TerrainClass) { b.visible = b.solid = b.touchable = b.queryable = false; b.anchored = true; world.scene.resize(body, { 1, 1, 1 }); }   // whatever a file says: there it is 2,044 studs wide
}
void BasePart::around(Object *c) { if (body < 0) return; show(); if (isA(c->cls, BodyMoverClass)) world.physics.wake(body); }
CF BasePart::where() const { if (body >= 0) return world.scene[body].cf; CF c; memcpy(c.r, turn->r, sizeof c.r); c.p = spot; return c; }
bool BasePart::keep(const CF &c) { spot = c.p; return become(turn, c.r); }
void BasePart::place(const CF &c, bool tell) {
  if (body < 0) { if (!keep(c)) world.full(); }
  else {
    Scene &s = world.scene;
    if (s[body].mover) world.physics.disturb(body);   // what lies on it would hang in the air
    const int root = leader();
    if (root >= 0 && root != body) {   // it hangs on something that can move: everything goes along
      if (world.physics.jointsMoved) world.physics.carry(root);   // it was joined only now, and is not where its joint holds it yet
      BasePart *lead = (BasePart *)s[root].owner; CF to = c * inverse(s[body].cf) * s[root].cf;
      s.place(body, c);
      if (lead) lead->place(to, false);
    }
    world.scene.place(body, c); world.physics.moved(body); world.physics.wake(body); world.physics.carry(body);
    if (Mover *m = s[body].mover) if (m->body == body) m->before = c;
    if (Humanoid *h = humanOf(*this)) if (h->walker.body == body) h->walker.before = c;   // a teleport is not drawn in between
  }
  if (tell) tellPlace();
}
void BasePart::tellPlace() { changedProperty(BASEPART_MEMBERS[P_CFrame]); changedProperty(BASEPART_MEMBERS[P_Position]); }
int BasePart::leader() {
  if (body < 0) return -1;
  const Body &b = world.scene[body];
  if (b.root != body || ((jointed || b.tied) && world.jointsChanged)) world.findJoints();   // it may just have been joined to something, or come loose
  const Body &r = world.scene[b.root]; return r.used && !r.anchored ? b.root : -1;
}
void BasePart::changed(const Member &m) {
  if (body < 0) return;
  const Body &b = world.scene[body];
  const bool other = b.anchored != look->anchored || (b.mover && (!strcmp(m.name, "Size") || !strcmp(m.name, "Shape")));   // it may start or stop falling, or weigh something else
  show();
  if (other && (jointed || !world.physics.settles(body))) world.jointsChanged = true;
  static const char *const MATTERS[] = { "Size", "Shape", "Anchored", "CanCollide" };   // a new colour moves nothing: once, lightning in a level woke up all its furniture
  for (const char *n : MATTERS) if (!strcmp(m.name, n)) { world.physics.disturb(body); world.physics.moved(body); world.physics.wake(body); break; }
}
void BasePart::entered() {
  const CF c = where();
  body = world.scene.add(); if (body < 0) { world.physics.rest(); body = world.scene.add(); }
  if (body >= 0) { world.scene[body].owner = this; show(); world.scene.place(body, c); if (!world.physics.added(body)) { world.scene.remove(body); body = -1; } }
  if (body < 0) { world.full(); return; }
  if (dot(look->velocity, look->velocity) + dot(look->spin, look->spin) > 0 &&   // from now on the body has it
    (!world.scene.setMotion(body, look->velocity, look->spin) || !restyle([](Look &l) { l.velocity = l.spin = {}; }))) world.full();
  if (Humanoid *h = humanOf(*this)) world.scene[body].group = h->walker.group;
  const Body &b = world.scene[body];
  if (jointed || (!b.anchored && !b.group && !world.jointsChanged && !world.physics.settles(body))) world.jointsChanged = true;
}
void BasePart::left() {
  if (body < 0) return;
  if (!keep(world.scene[body].cf)) world.full();
  const Body &b = world.scene[body]; if (jointed || b.tied || b.group) world.jointsChanged = true;
  world.physics.removed(body); world.scene.remove(body); body = -1;
}

// ==== Models ====
static const Member MODEL_MEMBERS[] = { REFERENCE(Model, primary, "PrimaryPart", NEEDS_PART), WORKED_OUT("WorldPivot", CFRAME, [](const Object &o) { return Value::of(((const Model &)o).pivot()); }, [](Object &o, const Value &v) { if (!((Model &)o).worldPivot.set(v.cf)) o.world.full(); }) };
CLASS(ModelClass, "Model", PVInstanceClass, NEW, MODEL_MEMBERS, Model);
template <class F> static void eachPart(const Object &o, F f) { for (int i = 0; i < o.children.n(); i++) { Object *c = o.children[i]; if (isA(c->cls, BasePartClass)) f(*(BasePart *)c); eachPart(*c, f); } }
void Model::childAdded(Object *c) { if (&c->cls == &HumanoidClass) human = (Humanoid *)c; }
void Model::childRemoved(Object *c) { if ((Object *)human == c) human = (Humanoid *)findClass(HumanoidClass); }
bool Model::bounds(CF &cf, V3 &size) const {
  V3 lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f }; bool any = false;
  eachPart(*this, [&](BasePart &p) {
    const CF c = p.where(); const float *r = c.r; V3 h = p.look->size * 0.5f;
    V3 e = { fabsf(r[0]) * h.x + fabsf(r[1]) * h.y + fabsf(r[2]) * h.z, fabsf(r[3]) * h.x + fabsf(r[4]) * h.y + fabsf(r[5]) * h.z, fabsf(r[6]) * h.x + fabsf(r[7]) * h.y + fabsf(r[8]) * h.z }, a = c.p - e, b = c.p + e;
    lo = { fminf(lo.x, a.x), fminf(lo.y, a.y), fminf(lo.z, a.z) }; hi = { fmaxf(hi.x, b.x), fmaxf(hi.y, b.y), fmaxf(hi.z, b.z) }; any = true;
  });
  if (any) { cf = at((lo + hi) * 0.5f); size = hi - lo; }
  return any;
}
CF Model::pivot() const {
  if (Object *p = world.find(primary)) return ((BasePart *)p)->where();
  CF c; V3 s;
  return bounds(c, s) ? c : worldPivot.get();
}
bool Model::pivotTo(const CF &to) {
  CF move = to * inverse(pivot());
  struct Goal { BasePart *part; CF cf; }; List<Goal> goals; bool all = true;   // first work out all places: moving one part may take joined ones along
  eachPart(*this, [&](BasePart &p) { if (goals.add({ &p, move * p.where() })) p.hold(); else all = false; });
  Marks placed;   // what is joined goes along with the first of its parts
  for (int i = 0; i < goals.count; i++) {
    BasePart &p = *goals[i].part;
    if (all && !p.destroyed) { const int lead = p.leader(); if (placed.has(lead)) p.tellPlace(); else { if (lead >= 0) placed.set(lead); p.place(goals[i].cf); } }   // the events may destroy others
    p.release();
  }
  if (all && !worldPivot.set(to)) world.full();
  return all;
}

// ==== Joints ====
static const Member JOINT_MEMBERS[] = { REFERENCE(JointInstance, part0, "Part0", NEEDS_PART), REFERENCE(JointInstance, part1, "Part1", NEEDS_PART), FRAMED(JointInstance, c0, "C0"), FRAMED(JointInstance, c1, "C1"), STORED(JointInstance, on, "Enabled", BOOL) };
static const Member MOTOR_MEMBERS[] = { STORED(MotorInstance, transform, "Transform", CFRAME), STORED(MotorInstance, desired, "DesiredAngle", FLOAT), STORED(MotorInstance, fastest, "MaxVelocity", FLOAT), STORED(MotorInstance, current, "CurrentAngle", FLOAT) };
static const Member CONSTRAINT_MEMBERS[] = { REFERENCE(JointInstance, part0, "Part0", NEEDS_PART), REFERENCE(JointInstance, part1, "Part1", NEEDS_PART), STORED(JointInstance, on, "Enabled", BOOL) };
Class JointClass = { "JointInstance", &ObjectClass, 0, JOINT_MEMBERS, COUNT(JOINT_MEMBERS), nullptr };
PLAIN(WeldClass, "Weld", JointClass, NEW, JointInstance);
CLASS(MotorClass, "Motor6D", JointClass, NEW, MOTOR_MEMBERS, MotorInstance);
CLASS(WeldConstraintClass, "WeldConstraint", ObjectClass, NEW, CONSTRAINT_MEMBERS, JointInstance);
void JointInstance::name() { Object *p = world.find(part0), *q = world.find(part1); if (p) p->jointed = true; if (q) q->jointed = true; }
void JointInstance::refresh() {
  const BasePart *p = (BasePart *)world.find(part0), *q = (BasePart *)world.find(part1);
  a = p ? p->body : -1; b = q ? q->body : -1; name();
  if (&cls != &WeldConstraintClass || !p || !q || measured) return;
  measured = c0.set(inverse(p->where()) * q->where());   // keeps them as they were when they were joined
  if (!measured) { a = b = -1; world.full(); }
}
void JointInstance::changed(const Member &m) {
  measured = false;
  if (!inWorkspace) return;
  if (m.flags & Member::FRAME) {   // a new C0 or C1 only moves what is joined already. A script that turns a door does that again and again, so from now on the joint counts as one that moves
    if (b >= 0) { world.physics.wake(b); if (Mover *p = world.scene[b].mover) p->changed = true; }
    if (moves) { world.physics.jointsMoved = true; return; }
    moves = !world.jointsChanged;
  }
  name(); world.jointsChanged = true;
}
void MotorInstance::changed(const Member &m) { if (&m == &MOTOR_MEMBERS[0]) world.physics.jointsMoved = true; else if (&m > &MOTOR_MEMBERS[0] && &m < MOTOR_MEMBERS + COUNT(MOTOR_MEMBERS)) world.motors = true; else JointInstance::changed(m); }
void JointInstance::entered() { a = b = -1; name(); if (!world.physics.joints.add(this) || !world.joints.add(this)) world.full(); world.jointsChanged = true; }
void JointInstance::left() { world.jointsChanged = true; int i = world.physics.joints.find(this); if (i >= 0) world.physics.joints.removeAt(i); i = world.joints.find(this); if (i >= 0) world.joints.removeAt(i); }

// ==== Humanoid ====
void breakJoints(Object *const *of, int n) {
  World &w = Object::world; Marks torn; bool parts = false, outside = false;   // outside: some are not in the Workspace, and have no number
  auto mark = [&](const BasePart &p) { if (p.body >= 0) { torn.set(p.body); parts = true; } else outside = true; };
  for (int i = 0; i < n; i++) if (isA(of[i]->cls, BasePartClass)) mark(*(BasePart *)of[i]); else eachPart(*of[i], mark);
  if (parts && w.physics.breakBonds(torn)) w.jointsChanged = true;
  auto under = [&](const Object &j) {
    for (const Object *o = j.parent; o; o = o->parent) if (isA(o->cls, BasePartClass) ? torn.has(((const BasePart *)o)->body) : n == 1 && o == of[0]) return true;
    return false;
  };
  auto named = [&](Link l) {
    const BasePart *p = parts || outside ? (const BasePart *)w.find(l) : nullptr;
    if (p && p->body < 0 && outside) for (int i = 0; i < n; i++) if (p == of[i] || p->isUnder(of[i])) return true;
    return p && torn.has(p->body);
  };
  for (int i = 0, left = w.joints.count; left > 0 && i < w.joints.count; left--) {
    JointInstance *j = w.joints[i];
    if (!named(j->part0) && !named(j->part1) && !under(*j)) { i++; continue; }
    Held alive(j); j->setParent(nullptr);   // takes it off the list. A handler may remove others, but no number of a body is used again so soon
  }
}
static Humanoid &human(Object &o) { return (Humanoid &)o; }
const Member HUMANOID_MEMBERS[] = {
  { Member::PROPERTY, "Health", Type::FLOAT, 0, 0, 0, [](const Object &o) { return Value::of((double)((const Humanoid &)o).health); }, [](Object &o, const Value &v) { human(o).setHealth(v.n); } },
  EVENT("Died"), EVENT("HealthChanged"), EVENT("StateChanged"), EVENT("Running"), EVENT("Jumping"), EVENT("FreeFalling"), EVENT("MoveToFinished"), EVENT("Touched"),
  EVENT("Climbing"), EVENT("Seated"), EVENT("Swimming"), EVENT("GettingUp"), EVENT("FallingDown"), EVENT("Ragdoll"), EVENT("PlatformStanding"), EVENT("Strafing"),
  READABLE("Torso", OBJECT, [](const Object &o) { Object *t = o.parent ? o.parent->findChild("Torso") : nullptr; return Value::of(t ? t : (Object *)((const Humanoid &)o).root()); }),
  STORED(Humanoid, maxHealth, "MaxHealth", FLOAT), STORED(Humanoid, walkSpeed, "WalkSpeed", FLOAT), STORED(Humanoid, jumpPower, "JumpPower", FLOAT), STORED(Humanoid, jumpHeight, "JumpHeight", FLOAT), STORED(Humanoid, useJumpPower, "UseJumpPower", BOOL),
  STORED(Humanoid, hipHeight, "HipHeight", FLOAT), STORED(Humanoid, autoRotate, "AutoRotate", BOOL), STORED(Humanoid, jump, "Jump", BOOL), STORED(Humanoid, platformStand, "PlatformStand", BOOL), STORED(Humanoid, breaks, "BreakJointsOnDeath", BOOL), STORED(Humanoid, needsNeck, "RequiresNeck", BOOL), UNUSED(Humanoid, sit, "Sit", BOOL), STORED(Humanoid, target, "TargetPoint", VECTOR3),
  READABLE("MoveDirection", VECTOR3, [](const Object &o) { return Value::of(((const Humanoid &)o).moveDirection); }),
  READABLE("RootPart", OBJECT, [](const Object &o) { return Value::of((Object *)((const Humanoid &)o).root()); }),
  { Member::PROPERTY, "FloorMaterial", Type::ENUM, Member::READ_ONLY | Member::NO_SAVE, 0, E_Material, [](const Object &o) {
      const Humanoid &h = (const Humanoid &)o; const EnumItem *air = findItem(ENUMS[E_Material], "Air");
      if (!h.walker.grounded || h.walker.floor < 0) return Value::of(air);
      BasePart *p = (BasePart *)o.world.scene[h.walker.floor].owner; return Value::of(p ? findItem(ENUMS[E_Material], p->look->material) : air); }, nullptr } };
CLASS(HumanoidClass, "Humanoid", ObjectClass, NEW, HUMANOID_MEMBERS, Humanoid);

Humanoid::~Humanoid() { detach(); }
BasePart *Humanoid::root() const { Object *r = parent ? parent->findChild("HumanoidRootPart") : nullptr; if (!r && parent) r = parent->findChild("Torso"); return r && isA(r->cls, BasePartClass) ? (BasePart *)r : nullptr; }
bool Humanoid::attach() {
  BasePart *r = root();
  if (!r || r->body < 0) return false;
  static uint16_t next = 1;
  if (!walker.group) { walker.group = next++; if (!next) next = 1; }
  walker.body = r->body; walker.before = r->where(); world.jointsChanged = true;
  for (int i = 0; i < parent->children.n(); i++) if (isA(parent->children[i]->cls, BasePartClass)) { int b = ((BasePart *)parent->children[i])->body; if (b >= 0) world.scene[b].group = walker.group; }
  static const char *const JOINTS[4] = { "Right Shoulder", "Left Shoulder", "Right Hip", "Left Hip" };
  auto joint = [&](const char *name, const Class &c) { Object *o = parent->findChild(name, true); return World::link(o && isA(o->cls, c) ? o : nullptr); };   // other things may have the same names
  for (int i = 0; i < 4; i++) limbs[i] = joint(JOINTS[i], MotorClass);
  neck = joint("Neck", JointClass);
  if (!attached) attached = world.physics.walkers.add(&walker);
  return attached;
}
void Humanoid::detach() {
  if (attached) { int i = world.physics.walkers.find(&walker); if (i >= 0) world.physics.walkers.removeAt(i); }
  attached = false; walker.body = -1;
}
void Humanoid::entered() { if (!world.humanoids.add(this)) world.full(); }
void Humanoid::left() { detach(); int i = world.humanoids.find(this); if (i >= 0) world.humanoids.removeAt(i); }
void Humanoid::changed(const Member &) {}
void Humanoid::setState(int s) {
  if (s == state) return;
  Value v[2] = { Value::of(findItem(ENUMS[E_HumanoidStateType], state)), Value::of(findItem(ENUMS[E_HumanoidStateType], s)) };
  state = s;
  fire(HUMANOID_MEMBERS[H_StateChanged], v, 2);
}
void Humanoid::setHealth(float h) {
  h = clampf(h, 0, maxHealth);
  if (h == health || dead) return;
  health = h;
  Value v = Value::of((double)h); fire(HUMANOID_MEMBERS[H_HealthChanged], &v, 1);
  if (h > 0) return;
  dead = true; moveDirection = {}; setState(15);
  if (breaks) fallApart();
  fire(HUMANOID_MEMBERS[H_Died]);
}
// Dying takes the joints away. From then on every body part is a loose part of its own
void Humanoid::fallApart() {
  if (!parent) return;
  Object *const model = parent; Held alive(model);
  BasePart *r = root(); V3 middle = r ? r->where().p : V3{}, speed = walker.velocity;
  detach();
  breakJoints(&model, 1);
  int n = 0;
  for (int i = 0; i < model->children.n(); i++) {
    if (!isA(model->children[i]->cls, BasePartClass)) continue;
    BasePart &p = *(BasePart *)model->children[i];
    if (p.body < 0) continue;
    Body &b = world.scene[p.body]; b.group = 0;
    if (&p != r && !p.look->canCollide) { if (!p.restyle([](Look &l) { l.canCollide = true; })) world.full(); b.solid = true; }   // only a living humanoid keeps its arms and legs from bumping into things
    V3 out = unit(p.where().p - middle); float turn = n++ * 2.4f;             // a push in another direction for each, so that nobody dies standing upright
    world.scene.setMotion(p.body, speed + out * 3 + V3{ sinf(turn) * 6, 9, cosf(turn) * 6 }, { cosf(turn) * 7, sinf(turn * 2) * 4, -sinf(turn) * 7 });
  }
  world.jointsChanged = true;
}
void Humanoid::before() {
  if (dead) return;
  BasePart *r = root();
  if (!attached || !r || walker.body != r->body) { detach(); if (!attach()) return; r = root(); }
  if (needsNeck && neck.id) {
    JointInstance *k = (JointInstance *)world.find(neck); BasePart *a = k ? (BasePart *)world.find(k->part0) : nullptr, *b = k ? (BasePart *)world.find(k->part1) : nullptr;
    if (!k || !k->parent || !k->on || !a || !b || a->body < 0 || b->body < 0) { setHealth(0); return; }
  }   // off with his head
  walker.height = 3 + hipHeight;
  walker.frozen = r->look->anchored || platformStand || dead; walker.turns = autoRotate;
  walker.jumpSpeed = useJumpPower ? jumpPower : sqrtf(2 * world.physics.gravity * fmaxf(jumpHeight, 0));
  V3 d = moveDirection;
  if (hasGoal) {
    V3 to = goal - r->where().p; to.y = 0; goalTime += Physics::STEP;
    bool there = length(to) < 1;
    if (there || goalTime > 8) { hasGoal = false; Value v = Value::of(there); fire(HUMANOID_MEMBERS[H_MoveToFinished], &v, 1); } else if (length(d) < 0.01f) d = unit(to); else hasGoal = false;
  }
  float l = length(d);
  walker.wish = d * (walkSpeed / fmaxf(l, 1));
  walker.jump = jump;
}
void Humanoid::after(float dt) {
  if (!attached) return;
  BasePart *r = root();
  if (!r || r->body < 0) return;
  world.scene.setMotion(r->body, walker.velocity, world.scene.spin(r->body)); const bool fell = r->where().p.y < world.workspace->bottom;   // the events below may take the body away
  if (walker.jumped) { jump = false; setState(3); Value v = Value::of(true); fire(HUMANOID_MEMBERS[H_Jumping], &v, 1); }
  if (walker.landed) { jump = false; Value v = Value::of(false); fire(HUMANOID_MEMBERS[H_FreeFalling], &v, 1); setState(7); }
  else if (walker.grounded) setState(8);
  const float pace = walker.grounded ? sqrtf(walker.velocity.x * walker.velocity.x + walker.velocity.z * walker.velocity.z) : 0;
  if (fabsf(pace - toldPace) > 2 || (pace < 0.5f && toldPace > 0.5f)) { toldPace = pace < 0.5f ? 0 : pace; Value v = Value::of((double)toldPace); fire(HUMANOID_MEMBERS[H_Running], &v, 1); }
  else if (walker.velocity.y < -1) { if (state != 5) { setState(5); Value v = Value::of(true); fire(HUMANOID_MEMBERS[H_FreeFalling], &v, 1); } }
  if (fell && world.workspace->falling && !dead) setHealth(0);
}
void Humanoid::animate(float dt) {
  if (!attached || dead) return;
  float speed = sqrtf(walker.velocity.x * walker.velocity.x + walker.velocity.z * walker.velocity.z);
  bool walking = walker.grounded && speed > 0.5f;
  stride += dt * speed * 0.62f;
  amount += ((walking ? fminf(1, speed / 14) : 0) - amount) * fminf(1, dt * 12);
  float s = sinf(stride) * 0.95f * amount, air = walker.grounded ? 0 : 1;
  float turn[4] = { s + air * 2.8f, s - air * 2.8f, -s, -s };   // the joints on the left are mirrored
  if (holding) {   // the arm with the tool points forward. For a blow it comes down to the side, as in Roblox, so that a sword that stood upright sweeps forward
    swing = fmaxf(swing - dt / 0.5f, 0);
    const float t = 1 - swing; turn[0] = (float)M_PI / 2 * (t < 0.3f ? 1 - t / 0.3f : t < 0.65f ? 0 : (t - 0.65f) / 0.35f);
  }
  for (int i = 0; i < 4; i++) if (MotorInstance *j = (MotorInstance *)world.find(limbs[i])) j->transform = angles(0, 0, turn[i]);
}

// ==== Players and their characters ====
const Member PLAYERS_MEMBERS[] = { EVENT("PlayerAdded"), EVENT("PlayerRemoving"), { Member::PROPERTY, "LocalPlayer", Type::OBJECT, Member::READ_ONLY | Member::NO_SAVE, (uint16_t)offsetof(Players, local), 0, nullptr, nullptr }, STORED(Players, autoLoad, "CharacterAutoLoads", BOOL), STORED(Players, respawnTime, "RespawnTime", FLOAT),
  READABLE("NumPlayers", INT, [](const Object &o) { double n = 0; for (int i = 0; i < o.children.n(); i++) n += &o.children[i]->cls == &PlayerClass; return Value::of(n); }) };
CLASS(PlayersClass, "Players", ObjectClass, SERVICE, PLAYERS_MEMBERS, Players);
const Member PLAYER_MEMBERS[] = { EVENT("CharacterAdded"), EVENT("CharacterRemoving"), REFERENCE(Player, character, "Character", NEEDS_MODEL), STORED(Player, userId, "UserId", NUMBER), STORED(Player, neutral, "Neutral", BOOL),
  WORKED_OUT("TeamColor", BRICK, [](const Object &o) { return Value::of(brickColor(((const Player &)o).side)); }, [](Object &o, const Value &v) { ((Player &)o).side = v.brick->number; }), READABLE("DisplayName", TEXT, [](const Object &o) { return Value::of(o.name()); }),
  EVENT("Chatted") };   // nobody can chat here, but old scripts listen for it
CLASS(PlayerClass, "Player", ObjectClass, 0, PLAYER_MEMBERS, Player);
Player *Players::join(const char *n) {
  Player *p = (Player *)world.create(PlayerClass);
  if (!p) return nullptr;
  Held alive(p); p->setName(n, strlen(n));
  if (p->setParent(this)) return nullptr;
  local = World::link(p);
  Object *gui = world.create(*classNamed("PlayerGui")), *scripts = world.create(*classNamed("PlayerScripts")), *pack = world.create(BackpackClass), *mouse = world.create(MouseClass);
  if (mouse) { mouse->hold(); p->mouse = World::link(mouse); }   // it has no parent, as in Roblox
  bool all = mouse;
  for (Object *o : { pack, gui, scripts }) { Held it(o); if (!o || o->setParent(p)) all = false; }
  return all ? p : nullptr;
}
void Players::announce(Player &p) {
  Object *teams = world.service("Teams");   // the first team that takes new players
  for (int i = 0; teams && i < teams->children.n(); i++) if (&teams->children[i]->cls == &TeamClass && ((Team *)teams->children[i])->assigns) { p.side = ((Team *)teams->children[i])->color; p.neutral = false; break; }
  Value v = Value::of((Object *)&p); fire(PLAYERS_MEMBERS[PS_PlayerAdded], &v, 1); }
void Players::spawn(Player &p) {
  Held alive(&p);
  if (Object *old = world.find(p.character)) { Held it(old); Value v = Value::of(old); p.fire(PLAYER_MEMBERS[PL_CharacterRemoving], &v, 1); if (world.workspace->signals == 1) old->setParent(nullptr); else old->destroy(); }   // old scripts may still look at the old one
  // Where: a random SpawnLocation, or above the middle of the world
  List<SpawnLocation *> places;
  eachPart(*world.workspace, [&](BasePart &b) { if (&b.cls == &SpawnClass && ((SpawnLocation &)b).enabled && (p.neutral || ((SpawnLocation &)b).neutral || ((SpawnLocation &)b).team == p.side)) places.add((SpawnLocation *)&b); });
  if (!p.neutral) { bool own = false; for (int i = 0; i < places.count; i++) own = own || !places[i]->neutral; for (int i = places.count - 1; own && i >= 0; i--) if (places[i]->neutral) places.removeFast(i); }   // his team's own places come first
  if (!places.count) eachPart(*world.workspace, [&](BasePart &b) { if (&b.cls == &SpawnClass && ((SpawnLocation &)b).enabled) places.add((SpawnLocation *)&b); });   // better that of another team than none
  CF where = at({ 0, 10, 0 });
  if (places.count) { static uint32_t pick = 7; pick = pick * 1103515245 + 12345; SpawnLocation *s = places[(pick >> 16) % places.count]; where = s->where() * at({ 0, s->look->size.y / 2 + 3.1f, 0 }); }

  // Half a character is of no use. Without memory there is none, and a second later the next try
  Object *model = world.create(ModelClass); Held body(model); bool all = model && model->setName(p.name(), strlen(p.name()));
  auto put = [&](Object *o, const char *name, Object *into) { Held it(o); if (!o || (name && !o->setName(name, strlen(name))) || o->setParent(into)) all = false; };
  auto later = [&] { p.respawn = 1; world.full(); };
  if (!all) { later(); return; }
  struct { const char *name; V3 size, at, color; bool solid; float clear; } const BODY[] = {
    { "HumanoidRootPart", { 2, 2, 1 }, { 0, 0, 0 }, { 0.6f, 0.6f, 0.6f }, false, 1 }, { "Torso", { 2, 2, 1 }, { 0, 0, 0 }, { 0.14f, 0.28f, 0.85f }, true, 0 }, { "Head", { 1.2f, 1.2f, 1.2f }, { 0, 1.6f, 0 }, { 0.96f, 0.8f, 0.19f }, true, 0 },
    { "Right Arm", { 1, 2, 1 }, { 1.5f, 0, 0 }, { 0.96f, 0.8f, 0.19f }, false, 0 }, { "Left Arm", { 1, 2, 1 }, { -1.5f, 0, 0 }, { 0.96f, 0.8f, 0.19f }, false, 0 },
    { "Right Leg", { 1, 2, 1 }, { 0.5f, -2, 0 }, { 0.16f, 0.5f, 0.28f }, false, 0 }, { "Left Leg", { 1, 2, 1 }, { -0.5f, -2, 0 }, { 0.16f, 0.5f, 0.28f }, false, 0 } };
  BasePart *parts[7] = {};
  for (int i = 0; i < 7; i++) {
    BasePart *b = parts[i] = (BasePart *)world.create(PartClass);
    if (!b) { later(); return; }
    if (!b->restyle([&](Look &l) { l.size = BODY[i].size; l.color = BODY[i].color; l.transparency = BODY[i].clear; l.canCollide = BODY[i].solid; }) || !b->keep(where * at(BODY[i].at))) all = false;
    put(b, BODY[i].name, model); if (!all) { later(); return; }
  }
  ((Model *)model)->primary = World::link(parts[world.workspace->signals == 1 ? 2 : 0]);   // it used to be the head
  struct { const char *name; int a, b; CF c0, c1; } const JOINTS[] = {   // the same places and turns as Roblox's R6 body
    { "RootJoint", 0, 1, IDENTITY, IDENTITY }, { "Neck", 1, 2, at({ 0, 1, 0 }), at({ 0, -0.6f, 0 }) },
    { "Right Shoulder", 1, 3, at({ 1, 0.5f, 0 }) * angles(0, (float)M_PI / 2, 0), at({ -0.5f, 0.5f, 0 }) * angles(0, (float)M_PI / 2, 0) }, { "Left Shoulder", 1, 4, at({ -1, 0.5f, 0 }) * angles(0, -(float)M_PI / 2, 0), at({ 0.5f, 0.5f, 0 }) * angles(0, -(float)M_PI / 2, 0) },
    { "Right Hip", 1, 5, at({ 1, -1, 0 }) * angles(0, (float)M_PI / 2, 0), at({ 0.5f, 1, 0 }) * angles(0, (float)M_PI / 2, 0) }, { "Left Hip", 1, 6, at({ -1, -1, 0 }) * angles(0, -(float)M_PI / 2, 0), at({ -0.5f, 1, 0 }) * angles(0, -(float)M_PI / 2, 0) } };
  for (auto &j : JOINTS) {
    JointInstance *m = (JointInstance *)world.create(MotorClass);
    if (m) { m->part0 = World::link(parts[j.a]); m->part1 = World::link(parts[j.b]); if (!m->c0.set(j.c0) || !m->c1.set(j.c1)) all = false; }
    put(m, j.name, parts[j.a]);
  }
  put(world.create(DecalClass), "face", parts[2]);
  put(world.create(HumanoidClass), nullptr, model);
  if (!all || model->setParent(world.workspace)) { later(); return; }
  // From here on, handlers may have taken apart or removed anything
  if (!model->isUnder(world.workspace)) { p.respawn = respawnTime; return; }   // old scripts send people away like that
  bool room = true; eachPart(*model, [&](BasePart &b) { room &= b.body >= 0; });
  if (!room) { model->destroy(); later(); return; }   // there was none for it in the scene
  p.respawn = -1;
  // Everybody starts with copies of what is in StarterPack
  Object *pack = p.findClass(BackpackClass), *starter = world.service("StarterPack"); Held bag(pack);
  if (pack && starter) { pack->clearChildren(); for (int i = 0; i < starter->children.n() && !pack->destroyed; i++) if (Object *c = starter->children[i]->clone()) { if (c->setParent(pack)) world.full(); else world.arrived(*c); c->release(); } else if (starter->children[i]->canBeCopied()) world.full(); }
  p.held = Link(); endMouse(world, p);
  p.set(PLAYER_MEMBERS[PL_Character], Value::of(model));
  if (Object *c = world.find(world.workspace->camera)) ((Camera *)c)->subject = World::link(model->findClass(HumanoidClass));
  Value v = Value::of(model); p.fire(PLAYER_MEMBERS[PL_CharacterAdded], &v, 1);
}
void Players::step(float dt) {
  Player *p = (Player *)world.find(local);
  if (!p || !p->parent) return;   // a script has removed him, but still knows him
  Held alive(p); holdTool(*p);
  Object *c = world.find(p->character); Humanoid *h = c ? (Humanoid *)c->findClass(HumanoidClass) : nullptr;
  if (p->respawn < 0 && autoLoad && (!c || !c->parent || !h || h->dead)) p->respawn = c ? respawnTime : 0;
  if (p->respawn >= 0 && (p->respawn -= dt) < 0) { p->respawn = -1; if (!autoLoad) return; if (refused && world.listener) world.listener->clearOut(); spawn(*p); }   // for somebody new there should be room, whatever the scripts have left lying about
}

// ==== World settings ====
static const Member WORKSPACE_MEMBERS[] = { REFERENCE(Workspace, camera, "CurrentCamera", NEEDS_CAMERA), STORED(Workspace, gravity, "Gravity", FLOAT), STORED(Workspace, bottom, "FallenPartsDestroyHeight", FLOAT), STORED(Workspace, falling, "FallHeightEnabled", BOOL), ENUMERATED(Workspace, signals, "SignalBehavior", E_SignalBehavior), READABLE("DistributedGameTime", NUMBER, [](const Object &o) { return Value::of(o.world.time); }) };
CLASS(WorkspaceClass, "Workspace", ModelClass, SERVICE, WORKSPACE_MEMBERS, Workspace);
void Workspace::changed(const Member &) {
  if (world.physics.gravity != gravity) for (int i = 0; i < world.physics.movers.count; i++) world.physics.wake(world.physics.movers[i]->body);
  bottom = clampf(bottom, -50000, 50000);
  world.physics.gravity = gravity; world.physics.bottom = bottom; if (falling) world.physics.lookBelow();
}
static const Member CAMERA_MEMBERS[] = { STORED(Camera, cf, "CFrame", CFRAME), STORED(Camera, cf, "CoordinateFrame", CFRAME), STORED(Camera, focus, "Focus", CFRAME), STORED(Camera, fov, "FieldOfView", FLOAT), ENUMERATED(Camera, type, "CameraType", E_CameraType), STORED(Camera, subject, "CameraSubject", OBJECT), READABLE("ViewportSize", VECTOR2, [](const Object &) { Value v = Value::of(V3{ 800, 480, 0 }); v.type = Type::VECTOR2; return v; }) };
CLASS(CameraClass, "Camera", PVInstanceClass, NEW, CAMERA_MEMBERS, Camera);
// "18:30:00"
static Value timeText(const Object &o) { static char s[12]; int t = (int)(((const Lighting &)o).clock * 3600 + 0.5f) % 86400; snprintf(s, sizeof s, "%02d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); return Value::of(s); }
static void setTimeText(Object &o, const Value &v) {
  int h = 0, m = 0, s = 0; char t[20] = {};
  if (v.length < 1 || v.length > 19) return;
  memcpy(t, v.text, v.length);
  if (sscanf(t, "%d:%d:%d", &h, &m, &s) >= 1) { ((Lighting &)o).clock = clampf(h + m / 60.0f + s / 3600.0f, 0, 24); ((Lighting &)o).apply(); }
}
static const Member LIGHTING_MEMBERS[] = { STORED(Lighting, clock, "ClockTime", FLOAT),
  WORKED_OUT("TimeOfDay", TEXT, timeText, setTimeText), STORED(Lighting, brightness, "Brightness", FLOAT), STORED(Lighting, ambient, "Ambient", COLOR), STORED(Lighting, outdoor, "OutdoorAmbient", COLOR), STORED(Lighting, latitude, "GeographicLatitude", FLOAT),
  UNUSED(Lighting, fogStart, "FogStart", FLOAT), UNUSED(Lighting, fogEnd, "FogEnd", FLOAT), UNUSED(Lighting, fog, "FogColor", COLOR), UNUSED(Lighting, shadows, "GlobalShadows", BOOL) };
CLASS(LightingClass, "Lighting", ObjectClass, SERVICE, LIGHTING_MEMBERS, Lighting);
void Lighting::apply() {
  Light &l = world.scene.light;
  float a = (clock - 6) / 12 * (float)M_PI, day = clampf(sinf(a) * 3 + 0.3f, 0.12f, 1);   // the sun rises at 6 and sets at 18
  l.sun = unit({ cosf(a) * 0.9f + 0.25f, fmaxf(fabsf(sinf(a)), 0.15f), 0.35f });
  V3 base = { fmaxf(ambient.x, outdoor.x), fmaxf(ambient.y, outdoor.y), fmaxf(ambient.z, outdoor.z) };
  l.ambient = base * (0.55f + 0.5f * day); float s = 0.25f * brightness * day; l.bright = { s, s, s };
  auto shade = [&](Rgb d, Rgb n) { return Rgb{ (uint8_t)(n.r + (d.r - n.r) * day), (uint8_t)(n.g + (d.g - n.g) * day), (uint8_t)(n.b + (d.b - n.b) * day) }; };
  l.skyTop = shade({ 96, 158, 232 }, { 8, 10, 28 }); l.skyBottom = shade({ 206, 226, 246 }, { 26, 30, 58 });
}
static const Member GAME_MEMBERS[] = { EVENT("ServiceAdded"), EVENT("ItemChanged"), EVENT("Loaded"), EVENT("Close"), READABLE("PlaceId", NUMBER, [](const Object &) { return Value::of(0.0); }), READABLE("GameId", NUMBER, [](const Object &) { return Value::of(0.0); }), READABLE("JobId", TEXT, [](const Object &) { return Value::of(""); }) };
CLASS(DataModelClass, "DataModel", ObjectClass, 0, GAME_MEMBERS, DataModel);
static const Member TEAM_MEMBERS[] = { COPIED("TeamColor", BRICK, [](const Object &o) { return Value::of(brickColor(((const Team &)o).color)); }, [](Object &o, const Value &v) { ((Team &)o).color = v.brick->number; }), STORED(Team, assigns, "AutoAssignable", BOOL), STORED(Team, colors, "AutoColorCharacters", BOOL), STORED(Team, score, "Score", INT) };
CLASS(TeamClass, "Team", ObjectClass, NEW, TEAM_MEMBERS, Team);

// ==== Services ====
const Member RUN_MEMBERS[] = { EVENT("Heartbeat"), EVENT("Stepped"), EVENT("RenderStepped"), EVENT("PreSimulation"), EVENT("PostSimulation"), EVENT("PreRender"), EVENT("PreAnimation") };
CLASS(RunServiceClass, "RunService", ObjectClass, SERVICE, RUN_MEMBERS, Service);
const Member INPUT_MEMBERS[] = { EVENT("InputBegan"), EVENT("InputChanged"), EVENT("InputEnded"), EVENT("JumpRequest"),
  READABLE("TouchEnabled", BOOL, [](const Object &) { return Value::of(true); }), READABLE("KeyboardEnabled", BOOL, [](const Object &) { return Value::of(true); }), READABLE("MouseEnabled", BOOL, [](const Object &) { return Value::of(false); }), READABLE("GamepadEnabled", BOOL, [](const Object &) { return Value::of(false); }) };
CLASS(UserInputServiceClass, "UserInputService", ObjectClass, SERVICE, INPUT_MEMBERS, Service);
static const Member INPUT_OBJECT[] = { ENUMERATED(InputObject, key, "KeyCode", E_KeyCode), ENUMERATED(InputObject, input, "UserInputType", E_UserInputType), ENUMERATED(InputObject, state, "UserInputState", E_UserInputState), STORED(InputObject, position, "Position", VECTOR3), STORED(InputObject, delta, "Delta", VECTOR3) };
CLASS(InputObjectClass, "InputObject", ObjectClass, 0, INPUT_OBJECT, InputObject);
#define SERVICES(X) X(ReplicatedStorage) X(ReplicatedFirst) X(ServerStorage) X(ServerScriptService) X(StarterPlayer) X(StarterGui) X(StarterPack) X(TweenService) X(Debris) X(CollectionService) X(HttpService) X(SoundService) X(Teams)
#define X(n) PLAIN(n##Class, #n, ObjectClass, SERVICE, Service);
SERVICES(X)
#undef X
PLAIN(FolderClass, "Folder", ObjectClass, NEW, Folder);
PLAIN(ConfigurationClass, "Configuration", ObjectClass, NEW, Folder);
PLAIN(PlayerGuiClass, "PlayerGui", ObjectClass, 0, Folder);
PLAIN(PlayerScriptsClass, "PlayerScripts", ObjectClass, 0, Folder);
PLAIN(StarterPlayerScriptsClass, "StarterPlayerScripts", ObjectClass, 0, Folder);
PLAIN(StarterCharacterScriptsClass, "StarterCharacterScripts", ObjectClass, 0, Folder);

// ==== Values. Their Changed event gives the new value ====
Class ValueBaseClass = { "ValueBase", &ObjectClass, 0, nullptr, 0, nullptr };
#define VALUE(T, type) static const Member T##_MEMBERS[] = { STORED(T, value, "Value", type) }; CLASS(T##Class, #T, ValueBaseClass, NEW, T##_MEMBERS, T);
VALUE(BoolValue, BOOL) VALUE(IntValue, INT) VALUE(NumberValue, NUMBER) VALUE(StringValue, TEXT) VALUE(ObjectValue, OBJECT) VALUE(Vector3Value, VECTOR3) VALUE(CFrameValue, CFRAME) VALUE(Color3Value, COLOR)

// ==== Scripts ====
Class LuaSourceClass = { "LuaSourceContainer", &ObjectClass, 0, nullptr, 0, nullptr };
static const Member SOURCE_MEMBERS[] = { STORED(BaseScript, source, "Source", TEXT) }, SCRIPT_MEMBERS[] = { STORED(BaseScript, enabled, "Enabled", BOOL), STORED(BaseScript, source, "Source", TEXT),
  WORKED_OUT("Disabled", BOOL, [](const Object &o) { return Value::of(!((const BaseScript &)o).enabled); }, [](Object &o, const Value &v) { BaseScript &s = (BaseScript &)o; s.enabled = !v.b; if (s.enabled && !s.started && s.isUnder(o.world.workspace)) o.world.arrived(s); }) };
Class BaseScriptClass = { "BaseScript", &LuaSourceClass, 0, SCRIPT_MEMBERS, COUNT(SCRIPT_MEMBERS), nullptr };
void BaseScript::entered() { world.arrived(*this); }
void BaseScript::changed(const Member &) { if (enabled && !started && isUnder(world.workspace)) world.arrived(*this); }
PLAIN(ScriptClass, "Script", BaseScriptClass, NEW, BaseScript);
PLAIN(LocalScriptClass, "LocalScript", ScriptClass, NEW, BaseScript);
CLASS(ModuleScriptClass, "ModuleScript", LuaSourceClass, NEW, SOURCE_MEMBERS, BaseScript);

// ==== Messages between scripts ====
const Member BINDABLE_MEMBERS[] = { EVENT("Event") }, REMOTE_MEMBERS[] = { EVENT("OnServerEvent"), EVENT("OnClientEvent") };
CLASS(BindableEventClass, "BindableEvent", ObjectClass, NEW, BINDABLE_MEMBERS, Bindable);
CLASS(RemoteEventClass, "RemoteEvent", ObjectClass, NEW, REMOTE_MEMBERS, Bindable);

// ==== Tweens: any property that the table knows can be animated ====
const Member TWEEN_MEMBERS[] = { EVENT("Completed"), { Member::PROPERTY, "PlaybackState", Type::ENUM, Member::READ_ONLY, (uint16_t)offsetof(Tween, state), E_PlaybackState, nullptr, nullptr }, { Member::PROPERTY, "Instance", Type::OBJECT, Member::READ_ONLY, (uint16_t)offsetof(Tween, target), 0, nullptr, nullptr } };
CLASS(TweenClass, "Tween", ObjectClass, 0, TWEEN_MEMBERS, Tween);
static float easeIn(int style, float t) {
  switch (style) {
    case 0: return t;
    case 1: return 1 - cosf(t * (float)M_PI / 2);
    case 2: return t * t * (2.70158f * t - 1.70158f);
    case 3: return t * t;
    case 4: return t * t * t * t;
    case 5: return t * t * t * t * t;
    case 6: { t = 1 - t; const float k = 7.5625f, o[4] = { 0, 1.5f, 2.25f, 2.625f }, up[4] = { 0, 0.75f, 0.9375f, 0.984375f }; int i = t < 1 / 2.75f ? 0 : t < 2 / 2.75f ? 1 : t < 2.5f / 2.75f ? 2 : 3; t -= o[i] / 2.75f; return 1 - (k * t * t + up[i]); }
    case 7: return t <= 0 ? 0 : t >= 1 ? 1 : -powf(2, 10 * t - 10) * sinf((t * 10 - 10.75f) * 2 * (float)M_PI / 3);
    case 8: return t <= 0 ? 0 : powf(2, 10 * t - 10);
    case 9: return 1 - sqrtf(fmaxf(0, 1 - t * t));
    default: return t * t * t;
  }
}
float ease(int style, int direction, float t) {
  if (direction == 0) return easeIn(style, t);
  if (direction == 1) return 1 - easeIn(style, 1 - t);
  return t < 0.5f ? easeIn(style, t * 2) / 2 : 1 - easeIn(style, 2 - t * 2) / 2;
}
void Tween::play() {
  Object *o = world.find(target);
  if (!o || state == 2) return;
  if (state != 3) { time = 0; for (int i = 0; i < tracks.count; i++) tracks[i].from = o->get(*tracks[i].property); }
  state = 2;
}
void Tween::stop(bool cancel) {
  if (state != 2 && state != 3) return;
  state = cancel ? 5 : 3;
  if (cancel) { Value v = Value::of(findItem(ENUMS[E_PlaybackState], 5)); fire(TWEEN_MEMBERS[T_Completed], &v, 1); }
}
bool Tween::step(float dt) {
  if (state != 2) return state == 3;
  Object *o = world.find(target);
  if (!o) { state = 5; return false; }
  Held alive(o); time += dt;
  float round = length * (reverses ? 2 : 1), t = time - delay;
  if (t < 0) return true;
  bool done = repeats >= 0 && t >= round * (repeats + 1);
  float in = done ? round : round > 0 ? fmodf(t, round) : 0, part = length > 0 ? in / length : 1;
  if (part > 1) part = 2 - part;
  if (done) part = reverses ? 0 : 1;
  float e = ease(style, direction, part);
  for (int i = 0; i < tracks.count; i++) {
    Track &k = tracks[i]; Value v = k.to;
    switch (v.type) {
      case Type::VECTOR3: case Type::COLOR: case Type::VECTOR2: v.v = lerp(k.from.v, k.to.v, e); break;
      case Type::CFRAME: v.cf = mix(k.from.cf, k.to.cf, e); if (e < 0 || e > 1) v.cf.p = lerp(k.from.cf.p, k.to.cf.p, e); break;
      case Type::BOOL: v.b = part >= 0.5f ? k.to.b : k.from.b; break;
      default: v.n = k.from.n + (k.to.n - k.from.n) * e;
    }
    o->set(*k.property, v);
  }
  if (!done) return true;
  state = 4;
  Value v = Value::of(findItem(ENUMS[E_PlaybackState], 4)); fire(TWEEN_MEMBERS[T_Completed], &v, 1);
  return false;
}

// ==== The list of all classes ====
static Class *const ALL[] = { &ObjectClass, &PVInstanceClass, &BasePartClass, &PartClass, &WedgePartClass, &CornerWedgeClass, &SpawnClass, &TerrainClass, &ModelClass, &WorkspaceClass, &JointClass, &WeldClass, &MotorClass, &WeldConstraintClass, &HumanoidClass, &CameraClass, &PlayerClass, &PlayersClass, &LightingClass,
  &DataModelClass, &RunServiceClass, &UserInputServiceClass, &InputObjectClass, &FolderClass, &ConfigurationClass, &PlayerGuiClass, &PlayerScriptsClass, &StarterPlayerScriptsClass, &StarterCharacterScriptsClass, &ValueBaseClass, &BoolValueClass, &IntValueClass, &NumberValueClass, &StringValueClass, &ObjectValueClass, &Vector3ValueClass, &CFrameValueClass, &Color3ValueClass,
  &LuaSourceClass, &BaseScriptClass, &ScriptClass, &LocalScriptClass, &ModuleScriptClass, &BindableEventClass, &RemoteEventClass, &TweenClass, &TeamClass,
  &ToolClass, &HopperBinClass, &BackpackClass, &MouseClass, &ExplosionClass, &BodyMoverClass, &BodyVelocityClass, &BodyForceClass, &BodyPositionClass, &ForceFieldClass, &ClickDetectorClass, &MessageClass, &HintClass, &LooseClass,
#define X(n) &n##Class,
  LOOSE_CLASSES(X) LOOSE_SERVICES(X)
#undef X
#define X(n) &n##Class,
  SERVICES(X)
#undef X
};
int classCount() { return COUNT(ALL); }
const Class &classAt(int i) { return *ALL[i]; }
const Class *classNamed(const char *name) { for (Class *c : ALL) if (!strcmp(c->name, name)) return c; return nullptr; }
static int number(Class *c, int n) { c->first = n++; for (Class *d : ALL) if (d->base == c) n = number(d, n); c->last = n - 1; return n; }
void prepareClasses() { if (!ObjectClass.last) number(&ObjectClass, 0); }

}
