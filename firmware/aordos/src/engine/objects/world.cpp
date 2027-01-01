#include "world.h"
#include <stdarg.h>
#include <stdio.h>

namespace engine {

// Every object has a number: its place in the list, and how often that place was used. An old number finds nothing.
uint32_t World::enter(Object *o) {
  int i;
  if (freeSlots.count) i = freeSlots[--freeSlots.count]; else { i = slots.count; if (!slots.add({ nullptr, 1 })) return 0; }
  slots[i].object = o; alive++;
  return (slots[i].round << 16) | (uint32_t)(i + 1);
}
void World::leave(uint32_t id) {
  int i = (int)(id & 0xFFFF) - 1;
  if (i < 0 || closing) return;
  slots[i].object = nullptr; slots[i].round = (slots[i].round + 1) & 0xFFFF; freeSlots.add(i); alive--;
}
Object *World::find(Link l) const {
  int i = (int)(l.id & 0xFFFF) - 1;
  return i >= 0 && i < slots.count && slots[i].round == l.id >> 16 ? slots[i].object : nullptr;
}

Object *World::create(const Class &c) {
  if (!c.create || slots.count >= 0xFFF0) return nullptr;
  Object *o = c.create(*this);
  if (o && !o->id) { delete o; return nullptr; }
  return o;
}
bool World::open() {
  prepareClasses();
  game = (DataModel *)create(DataModelClass);
  if (!game) return false;
  game->hold(); game->setName("game", 4);
  workspace = (Workspace *)service("Workspace"); players = (Players *)service("Players"); lighting = (Lighting *)service("Lighting");
  if (!workspace || !players || !lighting) return false;
  Object *camera = create(CameraClass);
  if (!camera) return false;
  camera->setParent(workspace); workspace->camera = link(camera);
  Object *starter = service("StarterPlayer");
  static const char *const FOLDERS[] = { "StarterPlayerScripts", "StarterCharacterScripts" };
  for (const char *n : FOLDERS) if (Object *o = starter ? create(*classNamed(n)) : nullptr) o->setParent(starter);
  lighting->apply();
  return true;
}
bool World::inGame(const Object &o) const { const Object *p = &o; while (p->parent) p = p->parent; return p == (const Object *)game; }
void World::leave(Object &o) { if (isA(o.cls, BaseScriptClass) && ((BaseScript &)o).started && listener) listener->left(o, false); for (int i = 0; i < o.children.count; i++) leave(*o.children[i]); }
Object *World::service(const char *name) {
  const Class *c = classNamed(name);
  if (!c || !(c->flags & Class::SERVICE)) return nullptr;
  if (Object *o = game->findClass(*c, true)) return o;
  Object *o = create(*c);
  if (!o) return nullptr;
  o->hold(); o->parent = game; game->children.add(o);   // services never move, so this skips setParent
  return o;
}
World::~World() {
  closing = true;   // no object is asked to clean up after others any more
  for (int i = 0; i < slots.count; i++) if (slots[i].object) { Object *o = slots[i].object; slots[i].object = nullptr; delete o; }
}
void World::findJoints() {
  if (!jointsChanged) return;
  jointsChanged = false;
  for (int i = 0; i < joints.count; i++) joints[i]->refresh();
  physics.arrange();
}
// A falling part went below FallenPartsDestroyHeight: it leaves the world, and so do models that are empty now
void World::fell(int body) {
  if (!workspace->falling) return;
  Object *p = (Object *)scene[body].owner;
  if (!p) return;
  p->hold();
  Object *m = p->parent;
  if (m) m->hold();
  p->setParent(nullptr);
  while (m && m != (Object *)workspace && isA(m->cls, ModelClass) && !m->findClass(BasePartClass, false, true)) {
    Object *up = m->parent;
    if (up) up->hold();
    m->setParent(nullptr); m->release();
    m = up;
  }
  if (m) m->release();
  p->release();
}
void World::cleanUp() { while (released.count) { Object *o = released[--released.count]; o->release(); } }

void World::message(const char *format, ...) {
  char s[300]; va_list a; va_start(a, format); vsnprintf(s, sizeof s, format, a); va_end(a);
  if (listener) listener->message(s);
}
void World::noEffect(const Object &o, const Member &m) {
  if (told.find(&m) >= 0) return;
  told.add(&m);
  message("%s.%s has no effect in Aordos yet", o.cls.name, m.name);
}
void World::contact(int a, int b, bool began) {
  Object *p = (Object *)scene[a].owner, *q = (Object *)scene[b].owner;
  if (!p || !q) return;
  p->hold(); q->hold();
  const Member &e = BASEPART_MEMBERS[began ? P_Touched : P_TouchEnded];
  Value v = Value::of(q); p->fire(e, &v, 1);
  v = Value::of(p); q->fire(e, &v, 1);
  if (began && p->parent && isA(p->parent->cls, ModelClass)) if (Humanoid *h = ((Model *)p->parent)->human) { Value w[2] = { Value::of(q), Value::of(p) }; h->fire(HUMANOID_MEMBERS[H_Touched], w, 2); }
  p->release(); q->release();
}

}
