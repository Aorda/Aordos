#include "place.h"
#include <stdio.h>
#include <string.h>
#include "unpack.h"

namespace engine {
namespace place {

struct Group { const Class *cls; int count; Object **objects; bool own, seen, parts, hasColor; };   // all objects of one class. own: 'objects' is not a part of Loader::all
struct Named { int32_t id; Object *object; };

struct Loader {
  World &world; Report &report; const char *problem = nullptr;
  List<Group> groups;
  // All objects by their numbers. In most files these go from 0 to the last one: then a number is the place in 'all'. Whatever
  // does not fit in there comes into 'others'. Each object is held once by the list that has it
  Object **all = nullptr; int room = 0; List<Named> others; bool sorted = true;

  Loader(World &w, Report &r) : world(w), report(r) {}
  ~Loader() {
    for (int i = 0; i < groups.count; i++) if (groups[i].own) giveBack(groups[i].objects, groups[i].count * sizeof(Object *));
    for (int i = 0; i < room; i++) if (all[i]) all[i]->release();
    for (int i = 0; i < others.count; i++) others[i].object->release();
    giveBack(all, room * sizeof(Object *));
  }
  void fail(const char *why) { problem = why; }
  bool begin(uint32_t objects) {   // how many there should be
    const int n = objects < 65536 ? objects : 0;
    if (n && !(all = (Object **)take(n * sizeof(Object *)))) { fail(NO_MEMORY); return false; }
    room = n; return true;
  }
  bool add(int32_t id, Object *o) {
    if ((uint32_t)id >= (uint32_t)room) { sorted = false; if (others.add({ id, o })) return true; fail(NO_MEMORY); return false; }
    if (all[id]) { fail(DAMAGED); return false; }   // the same number twice
    all[id] = o; return true;
  }
  Object *find(int32_t id) {
    if ((uint32_t)id < (uint32_t)room) return all[id];
    if (!sorted) sort();
    int a = 0, b = others.count - 1;
    while (a <= b) { int m = (a + b) / 2; if (others[m].id == id) return others[m].object; if (others[m].id < id) a = m + 1; else b = m - 1; }
    return nullptr;
  }
  void sort() {   // most files are in order already
    sorted = true;
    for (int gap = others.count / 2; gap > 0; gap /= 2) for (int i = gap; i < others.count; i++) { Named x = others[i]; int j = i; for (; j >= gap && others[j - gap].id > x.id; j -= gap) others[j] = others[j - gap]; others[j] = x; }
  }

  void objects(Objects p) {
    if (p.bad) return fail(DAMAGED);
    while (groups.count <= (int)p.group) if (!groups.add(Group())) return fail(NO_MEMORY);
    Group &g = groups[p.group];
    if (g.seen) return fail(DAMAGED);
    g.seen = true; g.count = p.count; g.cls = classFor(p.name);
    if (!g.cls) {
      if (strcmp(p.name, "Camera")) { report.skipped += p.count; size_t k = strlen(report.skippedNames); if (k + strlen(p.name) + 3 < sizeof report.skippedNames) snprintf(report.skippedNames + k, sizeof report.skippedNames - k, "%s%s", k ? ", " : "", p.name); }
      return;
    }
    if (!p.count) return;
    int32_t first;
    if (p.inOrder(first) && first >= 0 && first < room && p.count <= room - first) g.objects = all + first;
    else { g.objects = (Object **)take(p.count * sizeof(Object *)); g.own = g.objects; if (!g.own) return fail(NO_MEMORY); }
    g.parts = isA(*g.cls, BasePartClass);
    for (int i = 0; i < p.count; i++) {
      Object *o = g.cls->flags & Class::SERVICE ? world.service(g.cls->name) : world.create(*g.cls);
      if (!o) return fail(NO_MEMORY);
      o->hold();
      if (!add(p.next(), o)) { o->release(); return; }
      g.objects[i] = o;
      report.objects++; report.parts += g.parts; report.scripts += isA(*g.cls, BaseScriptClass);
    }
  }

  void property(Property p) {
    if (p.bad || p.group >= (uint32_t)groups.count) return fail(DAMAGED);
    Group &g = groups[p.group];
    if (!g.cls || !g.count) return;
    if (g.parts && p.kind == Property::BRICK && g.hasColor) return;   // the exact colour was there already
    const Member *m = propertyFor(*g.cls, p.name);
    if (!m) return;
    if (g.parts && (p.kind == Property::COLOR8 || p.kind == Property::COLOR)) g.hasColor = true;
    if (!p.begin(g.count)) { if (p.bad) fail(DAMAGED); return; }
    for (int i = 0; i < g.count; i++) {   // each value goes straight into its object
      Value v = p.next();
      if (p.bad) return fail(DAMAGED);
      if (!g.objects[i]) continue;
      if (p.kind == Property::REF) { Object *o = find(p.number); if (!o) continue; v = Value::of(o); }   // it points to nothing, or to something that was left out, like the camera. New objects point to nothing anyway
      if (!fits(*m, p, v)) continue;
      if (const char *why = g.objects[i]->set(*m, v)) if (m->type != Type::OBJECT) fail(why);   // a reference to something unfit is simply left out
    }
  }

  void parents(Parents p) {
    if (p.bad) return fail(DAMAGED);
    world.jointsChanged = true;   // so that no part is settled for itself: in the end everything is looked at together
    for (int i = 0; i < p.count; i++) {
      int32_t child, parent; p.next(child, parent);
      Object *o = find(child), *to = parent == -1 ? nullptr : find(parent);
      if (!o || o->cls.flags & Class::SERVICE) continue;
      if (parent == -1 && &o->cls != &DataModelClass) to = world.workspace;   // a model file: show it
      if (to) if (const char *why = o->setParent(to)) fail(why);
    }
  }
};

const char *load(World &world, Source &from, Report &report, void (*tell)(float)) {
  world.jointsChanged = true;   // also before joints get their parts, see JointInstance::refresh
  Pieces file(from); Loader l(world, report);
  if (!file.start() || !l.begin(file.objects)) return file.problem ? file.problem : l.problem;
  while (!l.problem && file.next()) {
    if (tell) tell(file.done() * 0.3f);
    if (file.kind == Pieces::OBJECTS) l.objects(Objects(file.piece)); else if (file.kind == Pieces::PROPERTY) l.property(Property(file.piece)); else l.parents(Parents(file.piece));
  }
  return l.problem ? l.problem : file.problem;
}

}
}
