#include <stdio.h>
#include "world.h"

namespace engine {

#include "enums_data.h"
#include "brickcolors_data.h"
const BrickColor *brickColorAt(int i) { return i >= 0 && i < COUNT(BRICK_COLORS) ? &BRICK_COLORS[i] : nullptr; }
const BrickColor *brickColor(int n) { int a = 0, b = COUNT(BRICK_COLORS) - 1; while (a <= b) { int m = (a + b) / 2; if (BRICK_COLORS[m].number == n) return &BRICK_COLORS[m]; if (BRICK_COLORS[m].number < n) a = m + 1; else b = m - 1; } return nullptr; }
const BrickColor *brickColor(const char *name) { for (auto &c : BRICK_COLORS) if (!strcmp(c.name, name)) return &c; return nullptr; }
const BrickColor *nearestBrickColor(V3 v) {
  const BrickColor *best = nullptr; float least = 1e9f;
  for (auto &c : BRICK_COLORS) { V3 d = colorFrom(c.color.r, c.color.g, c.color.b) - v; float far = dot(d, d) + (c.palette < 0 ? 1e-5f : 0); if (far < least) { least = far; best = &c; } }
  return best;
}
const EnumItem *findItem(const EnumType &t, int value) { for (int i = 0; i < t.count; i++) if (t.items[i].value == value) return &t.items[i]; return nullptr; }
const EnumItem *findItem(const EnumType &t, const char *name) { for (int i = 0; i < t.count; i++) if (!strcmp(t.items[i].name, name)) return &t.items[i]; return nullptr; }

const Member OBJECT_MEMBERS[] = {
  READABLE("ClassName", TEXT, [](const Object &o) { return Value::of(o.cls.name); }),
  WORKED_OUT("Name", TEXT, [](const Object &o) { return Value::of(o.name()); }, [](Object &o, const Value &v) { o.setName(v.text, v.length); }),
  { Member::PROPERTY, "Parent", Type::OBJECT, Member::NO_SAVE, 0, 0, [](const Object &o) { return Value::of(o.parent); }, nullptr },   // set() treats it separately
  STORED(Object, archivable, "Archivable", BOOL),
  EVENT("Changed"), EVENT("ChildAdded"), EVENT("ChildRemoved"), EVENT("DescendantAdded"), EVENT("DescendantRemoving"), EVENT("AncestryChanged"), EVENT("Destroying") };
Class ObjectClass = { "Instance", nullptr, 0, OBJECT_MEMBERS, COUNT(OBJECT_MEMBERS), nullptr };

Object::Object(World &w, const Class &c) : cls(c), id(w.enter(this)), destroyed(false), watched(false), late(false), inWorkspace(false), jointed(false) {}
Object::~Object() { for (int i = 0; i < attributes.n(); i++) drop(attributes[i]); world.leave(id); }

bool Object::setName(const char *s, int n) { if (ownName.set(s, n)) return true; world.full(); return false; }
bool Object::stays() const { return cls.flags & Class::SERVICE || this == (const Object *)world.game; }

bool Object::setAttribute(const char *n, const Value &v) {
  int i = 0; while (i < attributes.n() && strcmp(attributes[i]->name.get(), n)) i++;
  if (v.type == Type::NIL) { if (i < attributes.n()) { drop(attributes[i]); attributes.removeAt(i); } return true; }
  if (i == attributes.n()) { Attribute *a = make<Attribute>(); if (!a) return false; if (!a->name.set(n, strlen(n)) || (v.type == Type::TEXT && !a->text.set(v.text, v.length)) || !attributes.add(a)) { drop(a); return false; } }
  Attribute &a = *attributes[i];
  if (v.type == Type::TEXT && !a.text.set(v.text, v.length)) return false;
  a.value = v;
  if (v.type == Type::OBJECT) a.link = World::link(v.object);
  return true;
}
Value Object::getAttribute(const Attribute &a) const {
  Value v = a.value;
  if (v.type == Type::TEXT) { v.text = a.text.get(); v.length = a.text.size(); }
  if (v.type == Type::OBJECT) v.object = world.find(a.link);
  return v;
}

void Object::path(char *out, int size) const {
  const Object *chain[32]; int n = 0;
  for (const Object *o = this; o && n < 32 && o != (const Object *)world.game; o = o->parent) chain[n++] = o;
  int k = 0; out[0] = 0;
  while (n-- && k < size) k += snprintf(out + k, size - k, "%s%s", k ? "." : "", chain[n]->name());
}

// ---- Life and death ----
void Object::release() {
  if (--owners > 0 || world.closing) return;
  owners = 1 << 20;   // nothing may release it again while it goes
  finish();
}
void Object::finish() {
  if (world.listener) world.listener->gone(*this);
  while (children.n()) { Object *c = children.pop(); c->parent = nullptr; c->release(); }
  delete this;
}
void Object::releaseLater() {
  if (world.closing) return;
  if (owners > 1) { owners--; return; }   // somebody else still has it
  if (!world.released.add(this)) late = world.someLate = true;   // no memory for the list: then it is found by going through all objects
}

// ---- The tree ----
bool Object::isUnder(const Object *a) const { for (const Object *o = parent; o; o = o->parent) if (o == a) return true; return false; }

void Object::tell(bool nowIn) {
  if (nowIn != inWorkspace) { inWorkspace = nowIn; if (nowIn) entered(); else left(); }
  for (int i = 0; i < children.n(); i++) children[i]->tell(nowIn);
}

const char *Object::setParent(Object *p) {
  if (p == parent) return nullptr;
  if (destroyed) return "The Parent property is locked, because the object was destroyed";
  if (stays()) return "The Parent property of a service cannot be changed";
  if (p == this || (p && p->isUnder(this))) return "An object cannot be its own ancestor";
  return move(p);
}
// An event for an object and everything above it. Its handlers may take the tree apart
static void tellUpwards(Object *a, const Member &event, Object *about) {
  while (a) {
    a->hold();
    if (a->watched) { Value v = Value::of(about); a->fire(event, &v, 1); }
    Object *up = a->parent; a->release(); a = up;
  }
}
const char *Object::move(Object *p) {
  if (p && !p->children.reserve(p->children.n() + 1)) return "There is not enough memory";   // nothing has changed yet
  Held self(this), to(p), from(parent); Object *const old = parent;   // all three stay alive while it moves
  if (old) {
    tellUpwards(old, OBJECT_MEMBERS[M_DescendantRemoving], this);
    if (parent != old) return nullptr;   // one of the handlers has moved it itself. That came later, so it counts
    int i = old->children.find(this);
    if (i >= 0) old->children.removeAt(i);
    parent = nullptr;
    old->childRemoved(this);
    Value v = Value::of(this); old->fire(OBJECT_MEMBERS[M_ChildRemoved], &v, 1);
    if (parent) { release(); return nullptr; }   // the same. The old parent no longer owns it
  }
  if (!p) { world.litter = 2; if (old && !destroyed) for (int i = 0; i < children.n(); i++) world.leave(*children[i]); }   // a script that takes only itself out goes on, as in Roblox
  const char *problem = nullptr;
  if (p) {
    if (p->children.add(this)) { parent = p; hold(); } else problem = "There is not enough memory";   // only if a handler has used up the place
  }
  tell(parent && (parent == (Object *)world.workspace || parent->inWorkspace));
  if (parent) {
    p->childAdded(this);
    Value v = Value::of(this); p->fire(OBJECT_MEMBERS[M_ChildAdded], &v, 1);
    tellUpwards(p, OBJECT_MEMBERS[M_DescendantAdded], this);
  }
  changedProperty(OBJECT_MEMBERS[M_Parent]);
  if (watched) { Value v[2] = { Value::of(this), Value::of(parent) }; fire(OBJECT_MEMBERS[M_AncestryChanged], v, 2); }
  if (old) release();   // the old parent no longer owns it
  return problem;
}

void Object::destroy() {
  if (destroyed || stays()) return;
  hold();
  fire(OBJECT_MEMBERS[M_Destroying]);
  destroyed = true;   // from here on no handler can put it anywhere
  if (parent) move(nullptr);
  while (children.n()) {
    Object *c = children[children.n() - 1]; Held alive(c);
    c->destroy();
    if (c->parent == this) c->move(nullptr);   // it is being destroyed already, further up in the calls
  }
  if (world.listener && isA(cls, BaseScriptClass) && ((BaseScript *)this)->started) world.listener->left(*this, true);
  if (world.listener) world.listener->gone(*this);   // disconnects its events
  release();
}
void Object::clearChildren() {
  for (int i = children.n() - 1; i >= 0; i--) if (i < children.n() && !children[i]->stays()) children[i]->destroy();
}

Object *Object::findChild(const char *n, bool deep) const {
  for (int i = 0; i < children.n(); i++) if (!strcmp(children[i]->name(), n)) return children[i];
  if (deep) for (int i = 0; i < children.n(); i++) if (Object *o = children[i]->findChild(n, true)) return o;
  return nullptr;
}
Object *Object::findClass(const Class &c, bool exact, bool deep) const {
  for (int i = 0; i < children.n(); i++) if (exact ? &children[i]->cls == &c : isA(children[i]->cls, c)) return children[i];
  if (deep) for (int i = 0; i < children.n(); i++) if (Object *o = children[i]->findClass(c, exact, true)) return o;
  return nullptr;
}

// ---- Properties, all through the class table ----
Value Object::get(const Member &m) const {
  if (m.get) return m.get(*this);
  const char *at = (m.flags & Member::SHARED ? (const char *)((const BasePart *)this)->look : (const char *)this) + m.offset;
  Value v; v.type = m.type;
  switch (m.type) {
    case Type::BOOL: v.b = *(const bool *)at; break;
    case Type::INT: v.n = *(const int *)at; break;
    case Type::FLOAT: v.n = *(const float *)at; break;
    case Type::NUMBER: v.n = *(const double *)at; break;
    case Type::TEXT: v.text = ((const Text *)at)->get(); v.length = ((const Text *)at)->size(); break;
    case Type::VECTOR3: case Type::COLOR: case Type::VECTOR2: v.v = *(const V3 *)at; break;
    case Type::CFRAME: v.cf = m.flags & Member::FRAME ? ((const Frame *)at)->get() : *(const CF *)at; break;
    case Type::ENUM: v.item = findItem(ENUMS[m.enumId], *(const int *)at); break;
    case Type::OBJECT: v.object = world.find(*(const Link *)at); break;
    case Type::NIL: case Type::BRICK: break;
  }
  return v;
}

static const char FULL[] = "there is not enough memory";
// Writes a value where the table says. same: it was there already
static const char *store(char *at, const Member &m, const Value &v, bool &same) {
  auto put = [&](auto &to, auto x) { if (to == x) same = true; else to = x; };
  switch (m.type) {
    case Type::BOOL: put(*(bool *)at, v.b); break;
    case Type::INT: put(*(int *)at, (int)clampf(v.n, -2.147e9f, 2.147e9f)); break;
    case Type::FLOAT: put(*(float *)at, (float)v.n); break;
    case Type::NUMBER: put(*(double *)at, v.n); break;
    case Type::TEXT: { Text &t = *(Text *)at; if (t.size() == v.length && !memcmp(t.get(), v.text, v.length)) same = true; else if (!t.set(v.text, v.length)) return FULL; break; }
    case Type::VECTOR3: case Type::COLOR: case Type::VECTOR2: { V3 &o = *(V3 *)at; if (o.x == v.v.x && o.y == v.v.y && o.z == v.v.z) same = true; else o = v.v; break; }
    case Type::CFRAME: if (!(m.flags & Member::FRAME)) *(CF *)at = v.cf; else if (!((Frame *)at)->set(v.cf)) return FULL; break;
    case Type::ENUM: put(*(int *)at, v.item->value); break;
    case Type::OBJECT:
      if (v.type != Type::NIL && v.object && m.enumId) { const Class *const NEED[] = { nullptr, &BasePartClass, &ModelClass, &CameraClass }; if (!isA(v.object->cls, *NEED[m.enumId])) return "it cannot hold an object of this class"; }
      *(Link *)at = World::link(v.type == Type::NIL ? nullptr : v.object); break;
    case Type::NIL: case Type::BRICK: break;
  }
  return nullptr;
}
const char *Object::set(const Member &m, const Value &v) {
  if (&m == &OBJECT_MEMBERS[M_Parent]) return setParent(v.type == Type::NIL ? nullptr : v.object);
  if (m.flags & Member::READ_ONLY) return "it can only be read";
  if (m.flags & Member::NO_EFFECT) world.noEffect(*this, m);
  if (m.set) { m.set(*this, v); changedProperty(m); return nullptr; }
  bool same = false; const char *problem;
  if (m.flags & Member::SHARED) {
    BasePart &p = *(BasePart *)this; Look own = *p.look;
    problem = store((char *)&own + m.offset, m, v, same);
    if (!problem && !same && !p.wear(own)) problem = FULL;
  } else problem = store((char *)this + m.offset, m, v, same);
  if (problem || same) return problem;
  changed(m);
  changedProperty(m);
  return nullptr;
}

void Object::changedProperty(const Member &m) { if (watched && world.listener) world.listener->property(*this, m); }
void Object::fire(const Member &e, const Value *args, int n) { if (watched && world.listener) world.listener->event(*this, e, args, n); }

// ---- Copies ----
static Object *copyTree(const Object &from, List<Object *> &olds, List<Object *> &news, bool &full) {   // full: the memory ran out
  if (!from.canBeCopied() || full) return nullptr;
  Object *to = from.world.create(from.cls);
  if (!to) { full = full || from.cls.create; return nullptr; }   // some classes cannot be made
  to->hold();
  if (!olds.add(const_cast<Object *>(&from)) || !news.add(to)) { if (olds.count > news.count) olds.count--; full = true; return to; }
  if (isA(from.cls, BasePartClass)) share(((BasePart *)to)->look, ((const BasePart &)from).look);
  for (const Class *c = &from.cls; c; c = c->base)
    for (int i = 0; i < c->memberCount; i++) {
      const Member &m = c->members[i];
      if (m.kind == Member::PROPERTY && !(m.flags & (Member::NO_SAVE | Member::READ_ONLY | Member::NO_EFFECT | Member::SHARED)) && m.type != Type::OBJECT && to->set(m, from.get(m))) full = true;
    }
  if (!to->setName(from.name(), strcmp(from.name(), from.cls.name) ? strlen(from.name()) : 0)) full = true;
  for (int i = 0; i < from.attributes.n(); i++) if (!to->setAttribute(from.attributes[i]->name.get(), from.getAttribute(*from.attributes[i]))) full = true;
  for (int i = 0; i < from.children.n(); i++)
    if (Object *c = copyTree(*from.children[i], olds, news, full)) { if (c->setParent(to)) full = true; c->release(); }
  return to;
}
Object *Object::clone() {
  List<Object *> olds, news;
  bool full = false; Object *to = copyTree(*this, olds, news, full);
  if (full) { if (to) { to->clearChildren(); to->release(); } return nullptr; }   // rather nothing than half of it
  // Links to objects inside the copy point to the copies, all others stay as they are
  for (int i = 0; i < olds.count; i++)
    for (const Class *c = &olds[i]->cls; c; c = c->base)
      for (int k = 0; k < c->memberCount; k++) {
        const Member &m = c->members[k];
        if (m.kind != Member::PROPERTY || m.type != Type::OBJECT || m.flags & Member::NO_SAVE) continue;
        Value v = olds[i]->get(m);
        int inside = v.object ? olds.find(v.object) : -1;
        if (inside >= 0) v.object = news[inside];
        news[i]->set(m, v);
      }
  return to;
}

}
