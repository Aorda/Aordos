#include "world.h"
#include <stdarg.h>
#include <stdio.h>
#include "shared.h"

namespace engine {

alignas(World) static uint8_t room[sizeof(World)];
World &Object::world = *(World *)room;

// Every object has a number: its place in the list, and how often that place was used. An old number finds nothing.
uint32_t World::enter(Object *o) {
  int i = slots.count;
  if (freeSlots < RESTING && i < MAX_SLOTS && slots.add({ nullptr, 1, LAST })) {}
  else if (freeSlots) { i = firstFree; firstFree = slots[i].next; if (--freeSlots == 0) lastFree = LAST; }
  else return 0;
  slots[i].object = o; alive++;
  return (uint32_t)slots[i].round << 16 | (uint32_t)(i + 1);
}
void World::leave(uint32_t id) {
  int i = (int)(id & 0xFFFF) - 1;
  if (i < 0 || closing) return;
  slots[i].object = nullptr; slots[i].round++; slots[i].next = LAST; alive--;
  if (freeSlots++) slots[lastFree].next = (uint16_t)i; else firstFree = i;
  lastFree = i;
}
Object *World::find(Link l) const {
  int i = (int)(l.id & 0xFFFF) - 1;
  return i >= 0 && i < slots.count && slots[i].round == l.id >> 16 ? slots[i].object : nullptr;
}

Object *World::create(const Class &c) {
  if (!c.create) return nullptr;
  Object *o = c.create(*this);
  if (o && !o->id) { delete o; return nullptr; }
  return o;
}
bool World::open() {
  prepareClasses();
  if (!openTables() || !physics.open()) return false;
  game = (DataModel *)create(DataModelClass);
  if (!game) return false;
  game->hold(); game->setName("game", 4);
  workspace = (Workspace *)service("Workspace"); players = (Players *)service("Players"); lighting = (Lighting *)service("Lighting");
  if (!workspace || !players || !lighting) return false;
  Object *camera = create(CameraClass);
  if (!camera) return false;
  camera->hold(); const bool there = !camera->setParent(workspace); camera->release();
  Object *starter = service("StarterPlayer");
  if (!there || !starter) return false;
  workspace->camera = link(camera);
  static const char *const FOLDERS[] = { "StarterPlayerScripts", "StarterCharacterScripts" };
  for (const char *n : FOLDERS) { Object *o = create(*classNamed(n)); Held alive(o); if (!o || o->setParent(starter)) return false; }
  lighting->apply();
  return true;
}
bool World::inGame(const Object &o) const { const Object *p = &o; while (p->parent) p = p->parent; return p == (const Object *)game; }
void World::leave(Object &o) { if (isA(o.cls, BaseScriptClass) && ((BaseScript &)o).started && listener) listener->left(o, false); for (int i = 0; i < o.children.n(); i++) leave(*o.children[i]); }
Object *World::service(const char *name) {
  const Class *c = classNamed(name);
  if (!c || !(c->flags & Class::SERVICE)) return nullptr;
  if (Object *o = game->findClass(*c, true)) return o;
  Object *o = create(*c);
  if (!o) return nullptr;
  if (!game->children.add(o)) { o->hold(); o->release(); return nullptr; }
  o->hold(); o->parent = game;   // services never move, so this skips setParent
  return o;
}
bool World::prepareServices() {
  static const char *const NEEDED[] = { "ServerScriptService", "RunService", "UserInputService", "Teams", "StarterPack" };
  for (const char *n : NEEDED) if (!service(n)) return false;
  return true;
}
World::~World() {
  closing = true;   // no object is asked to clean up after others any more
  for (int i = 0; i < slots.count; i++) if (slots[i].object) { Object *o = slots[i].object; slots[i].object = nullptr; delete o; }
  closeTables();
}
void World::findJoints() {
  if (!jointsChanged) { if (!physics.settleFresh()) full(); return; }
  if (time < waitUntil) return;
  for (int i = 0; i < physics.movers.count; i++) { const Mover &m = *physics.movers[i]; Object *o = (Object *)scene[m.body].owner; if (o && m.parts.count == 1) o->jointed = false; }   // what has come loose. Joints that still name it say so again
  for (int i = 0; i < joints.count; i++) joints[i]->refresh();
  jointsChanged = !physics.arrange();
  if (jointsChanged) { full(); waitUntil = time + 0.2; }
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
void World::cleanUp() {
  passOn(nullptr);
  while (released.count) { Object *o = released[--released.count]; o->release(); }
  if (!someLate) return;
  someLate = false;
  for (int i = 0; i < slots.count; i++) if (Object *o = slots[i].object) if (o->late) { o->late = false; o->release(); }
}
void World::passOn(Object *o) { Object *old = passed; passed = o; if (old) old->release(); }

void World::message(const char *format, ...) {
  char s[300]; va_list a; va_start(a, format); vsnprintf(s, sizeof s, format, a); va_end(a);
  if (listener) listener->message(s);
}
void World::full() {
  missing++;
  if (time < nextWarning) return;
  nextWarning = time + 10;
  message("There is not enough memory for everything in this game. Something may be missing");
}
void World::noEffect(const Object &o, const Member &m) {
  if (told.find(&m) >= 0 || !told.add(&m)) return;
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
