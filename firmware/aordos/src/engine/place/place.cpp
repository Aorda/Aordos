#include "place.h"
#include <stdio.h>
#include <string.h>
#include "unpack.h"

namespace engine {
namespace place {

static const uint8_t MAGIC[16] = { '<', 'r', 'o', 'b', 'l', 'o', 'x', '!', 0x89, 0xFF, 0x0D, 0x0A, 0x1A, 0x0A, 0, 0 };
bool isPlace(const uint8_t *f, size_t n) { return n > 32 && !memcmp(f, MAGIC, 14); }
static uint32_t whole(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// Goes through one unpacked piece of the file. Reading too far is noticed and gives zeros.
struct Reader {
  const uint8_t *at, *end; bool bad = false;
  bool has(size_t n) { if (n > (size_t)(end - at)) { bad = true; return false; } return true; }
  uint8_t byte() { return has(1) ? *at++ : 0; }
  uint32_t number() { if (!has(4)) return 0; uint32_t v = whole(at); at += 4; return v; }
  const char *text(uint32_t &n) { n = number(); if (!has(n)) { n = 0; return ""; } const char *s = (const char *)at; at += n; return s; }
  // Lists of numbers are stored sorted by bytes: first the highest byte of all, then the next one, and so on
  const uint8_t *list(int n, int width = 4) { if (!has((size_t)n * width)) return nullptr; const uint8_t *p = at; at += n * width; return p; }
};
static inline uint32_t fromList(const uint8_t *p, int n, int i) { return (uint32_t)p[i] << 24 | p[i + n] << 16 | p[i + 2 * n] << 8 | p[i + 3 * n]; }
static inline int32_t signedFrom(uint32_t v) { return (int32_t)(v >> 1) ^ -(int32_t)(v & 1); }          // the sign is in the last bit
static inline float floatFrom(uint32_t v) { v = v >> 1 | v << 31; float f; memcpy(&f, &v, 4); return f; }

// The kinds of values in the file
enum Kind : uint8_t { TEXT = 1, BOOL, INT, FLOAT, NUMBER, BRICK = 0x0B, COLOR, VECTOR2, VECTOR3, CFRAME = 0x10, ENUM = 0x12, REF, COLOR8 = 0x1A };

// Classes of which Aordos can use a simpler relative
static const char *const RELATIVES[][2] = { { "Seat", "Part" }, { "VehicleSeat", "Part" }, { "SkateboardPlatform", "Part" }, { "TrussPart", "Part" }, { "FlagStand", "Part" }, { "Platform", "Part" }, { "MeshPart", "Part" }, { "Instance", "Folder" }, { "Actor", "Model" }, { "WorldModel", "Model" }, { "UnionOperation", "Part" },
  { "Motor", "Motor6D" }, { "Snap", "Weld" }, { "ManualWeld", "Weld" }, { "Glue", "Weld" }, { "ManualGlue", "Weld" } };
// Names that properties have only in files
static const char *const FILE_NAMES[][2] = { { "size", "Size" }, { "shape", "Shape" }, { "Color3uint8", "Color" }, { "BrickColor", "Color" }, { "Health_XML", "Health" }, { "CoordinateFrame", "CFrame" } };

const char *relative(const char *name) { for (auto &x : RELATIVES) if (!strcmp(x[0], name)) return x[1]; return name; }

struct Group { const Class *cls; int count; Object **objects; bool parts, hasColor; };   // all objects of one class
struct Named { int32_t id; Object *object; };

struct Loader {
  World &world; Report &report;
  List<Group> groups; List<Named> byId; bool sorted = false;
  const char *problem = nullptr;
  Loader(World &w, Report &r) : world(w), report(r) {}
  ~Loader() { for (int i = 0; i < byId.count; i++) if (byId[i].object) byId[i].object->release(); for (int i = 0; i < groups.count; i++) giveBack(groups[i].objects, groups[i].count * sizeof(Object *)); }

  const char *fail(const char *why) { problem = why; return why; }
  Object *find(int32_t id) {
    int a = 0, b = byId.count - 1;
    while (a <= b) { int m = (a + b) / 2; if (byId[m].id == id) return byId[m].object; if (byId[m].id < id) a = m + 1; else b = m - 1; }
    return nullptr;
  }
  void sort() {   // most files are in order already
    if (sorted) return;
    sorted = true;
    for (int gap = byId.count / 2; gap > 0; gap /= 2) for (int i = gap; i < byId.count; i++) { Named x = byId[i]; int j = i; for (; j >= gap && byId[j - gap].id > x.id; j -= gap) byId[j] = byId[j - gap]; byId[j] = x; }
  }

  // INST: all objects of one class
  void objects(Reader &r) {
    uint32_t group = r.number(), n; const char *s = r.text(n); char name[40]; snprintf(name, sizeof name, "%.*s", (int)(n < 39 ? n : 39), s);
    r.byte();
    int count = (int)r.number(); const uint8_t *ids = count >= 0 && count < 65536 ? r.list(count) : nullptr;
    if (r.bad || !ids || group > 4000) { fail("The file is damaged"); return; }
    while (groups.count <= (int)group) if (!groups.add(Group())) { fail("There is not enough memory for this level"); return; }
    if (groups[group].objects) { fail("The file is damaged"); return; }
    Group g = {}; g.cls = classNamed(relative(name)); g.objects = count ? (Object **)take(count * sizeof(Object *)) : nullptr;
    if (count && !g.objects) { fail("There is not enough memory for this level"); return; }
    g.count = count; groups[group] = g;
    if (g.cls && !g.cls->create) groups[group].cls = g.cls = nullptr;   // not a class of real objects
    if (g.cls && isA(*g.cls, CameraClass)) groups[group].cls = g.cls = nullptr;   // the player brings a camera
    else if (!g.cls) { report.skipped += count; size_t k = strlen(report.skippedNames); if (k + strlen(name) + 3 < sizeof report.skippedNames) snprintf(report.skippedNames + k, sizeof report.skippedNames - k, "%s%s", k ? ", " : "", name); }
    groups[group].parts = g.cls && isA(*g.cls, BasePartClass);
    int32_t id = 0;
    for (int i = 0; i < count; i++) {
      id += signedFrom(fromList(ids, count, i));
      Object *o = nullptr;
      if (g.cls) {
        o = g.cls->flags & Class::SERVICE ? world.service(g.cls->name) : world.create(*g.cls);
        if (!o) { fail("There is not enough memory for this level"); return; }
        o->hold(); report.objects++;
        if (groups[group].parts) report.parts++;
        if (isA(*g.cls, BaseScriptClass)) report.scripts++;
      }
      g.objects[i] = o;
      if (!byId.add({ id, o })) { if (o) o->release(); fail("There is not enough memory for this level"); return; }
    }
  }

  static const Member *member(const Class &c, const char *name) {
    for (const Class *k = &c; k; k = k->base) for (int i = 0; i < k->memberCount; i++) if (k->members[i].kind == Member::PROPERTY && !strcmp(k->members[i].name, name)) return &k->members[i];
    return nullptr;
  }

  // PROP: one property of all objects of one class
  void property(Reader &r) {
    sort();
    uint32_t group = r.number(), n; const char *s = r.text(n); char name[40]; snprintf(name, sizeof name, "%.*s", (int)(n < 39 ? n : 39), s);
    Kind kind = (Kind)r.byte();
    if (r.bad || group >= (uint32_t)groups.count) { fail("The file is damaged"); return; }
    Group &g = groups[group];
    if (!g.cls || !g.count) return;
    if (g.parts && kind == BRICK && g.hasColor) return;   // the exact colour was there already
    for (auto &x : FILE_NAMES) if (!strcmp(x[0], name)) snprintf(name, sizeof name, "%s", x[1]);
    const Member *m = member(*g.cls, name);
    if (!m || m->flags & Member::READ_ONLY || !strcmp(name, "Parent")) return;
    if (g.parts && (kind == COLOR8 || kind == COLOR)) g.hasColor = true;
    const int c = g.count;
    const uint8_t *a = nullptr, *b = nullptr, *d = nullptr;
    switch (kind) {
      case TEXT: case CFRAME: break;
      case BOOL: a = r.list(c, 1); break;
      case NUMBER: a = r.list(c, 8); break;
      case INT: case FLOAT: case BRICK: case ENUM: case REF: a = r.list(c); break;
      case VECTOR2: a = r.list(c); b = r.list(c); break;
      case COLOR: case VECTOR3: a = r.list(c); b = r.list(c); d = r.list(c); break;
      case COLOR8: a = r.list(c, 1); b = r.list(c, 1); d = r.list(c, 1); break;
      default: return;   // a kind that no property of Aordos has
    }
    if (r.bad) { fail("The file is damaged"); return; }
    if (kind == CFRAME) { frames(r, g, *m); return; }
    int32_t id = 0;
    for (int i = 0; i < c && !r.bad; i++) {
      if (!g.objects[i]) { if (kind == REF) id += signedFrom(fromList(a, c, i)); continue; }
      Object &o = *g.objects[i]; Value v;
      switch (kind) {
        case TEXT: { uint32_t l; const char *t = r.text(l); v = Value::of(""); v.text = t; v.length = l; break; }
        case BOOL: v = Value::of(a[i] != 0); break;
        case INT: v = Value::of((double)signedFrom(fromList(a, c, i))); break;
        case FLOAT: v = Value::of((double)floatFrom(fromList(a, c, i))); break;
        case NUMBER: { double x; memcpy(&x, a + i * 8, 8); v = Value::of(x); break; }
        case ENUM: v = Value::of(findItem(ENUMS[m->enumId], (int)fromList(a, c, i))); break;
        case REF: id += signedFrom(fromList(a, c, i)); v = Value::of(find(id)); if (!v.object) continue; break;   // it points to nothing, or to something that was left out, like the camera. New objects point to nothing anyway
        case VECTOR2: v = Value::of(V3{ floatFrom(fromList(a, c, i)), floatFrom(fromList(b, c, i)), 0 }); v.type = Type::VECTOR2; break;
        case VECTOR3: v = Value::of(V3{ floatFrom(fromList(a, c, i)), floatFrom(fromList(b, c, i)), floatFrom(fromList(d, c, i)) }); break;
        case COLOR: v = Value::color({ floatFrom(fromList(a, c, i)), floatFrom(fromList(b, c, i)), floatFrom(fromList(d, c, i)) }); break;
        case COLOR8: v = Value::color(colorFrom(a[i], b[i], d[i])); break;
        case BRICK: { const BrickColor *k = brickColor((int)fromList(a, c, i)); if (!k) continue; v = Value::color(colorFrom(k->color.r, k->color.g, k->color.b)); break; }
        default: break;
      }
      give(o, *m, v);
    }
    if (r.bad) fail("The file is damaged");
  }
  void give(Object &o, const Member &m, Value &v) {
    bool number = m.type == Type::INT || m.type == Type::FLOAT || m.type == Type::NUMBER;
    if (number ? v.type == Type::NUMBER : v.type == m.type && !(m.type == Type::ENUM && !v.item)) { if (!(m.flags & Member::NO_EFFECT)) if (const char *why = o.set(m, v)) if (m.type != Type::OBJECT) fail(why); }   // a reference to something unfit is simply left out
  }

  // CFrames: a turn for each (most are one of 24 simple ones), then all positions
  void frames(Reader &r, Group &g, const Member &m) {
    const int c = g.count; CF *all = (CF *)take(c * sizeof(CF));
    if (!all) { fail("There is not enough memory for this level"); return; }
    for (int i = 0; i < c; i++) {
      int turn = r.byte(); CF &f = all[i]; f = IDENTITY;
      if (!turn) { if (r.has(36)) { memcpy(f.r, r.at, 36); r.at += 36; } }
      else {
        static const V3 WAYS[6] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 } };
        V3 x = WAYS[(turn - 1) / 6 % 6], y = WAYS[(turn - 1) % 6]; f = fromAxes(x, y, cross(x, y), {});
      }
    }
    const uint8_t *x = r.list(c), *y = r.list(c), *z = r.list(c);
    if (r.bad) fail("The file is damaged");
    else for (int i = 0; i < c; i++) { all[i].p = { floatFrom(fromList(x, c, i)), floatFrom(fromList(y, c, i)), floatFrom(fromList(z, c, i)) }; Value v = Value::of(all[i]); if (g.objects[i]) give(*g.objects[i], m, v); }
    giveBack(all, c * sizeof(CF));
  }

  // PRNT: who belongs to whom
  void parents(Reader &r) {
    sort(); r.byte();
    int n = (int)r.number(); const uint8_t *a = n >= 0 && n < 65536 ? r.list(n) : nullptr, *b = a ? r.list(n) : nullptr;
    if (r.bad || !b) { fail("The file is damaged"); return; }
    int32_t child = 0, parent = 0;
    for (int i = 0; i < n; i++) {
      child += signedFrom(fromList(a, n, i)); parent += signedFrom(fromList(b, n, i));
      Object *o = find(child), *p = parent == -1 ? nullptr : find(parent);
      if (o && p && !(o->cls.flags & Class::SERVICE)) if (const char *why = o->setParent(p)) fail(why);
      if (o && parent == -1 && !(o->cls.flags & Class::SERVICE) && &o->cls != &DataModelClass) if (const char *why = o->setParent(world.workspace)) fail(why);   // a model file: show it
    }
  }
};

const char *load(World &world, const uint8_t *file, size_t size, Report &report) {
  world.jointsChanged = true;   // everything is looked at together in the end, not part by part
  if (!isPlace(file, size)) return size > 8 && !memcmp(file, "<roblox ", 8) ? "It is a place file in the old text format. Save it as a normal .rbxl first" : "It is not a Roblox place file";
  Loader l(world, report);
  for (size_t at = 32; !l.problem;) {
    if (at + 16 > size) return "The file is cut off";
    char name[5] = {}; memcpy(name, file + at, 4);
    uint32_t packed = whole(file + at + 4), full = whole(file + at + 8), stored = packed ? packed : full; at += 16;
    if (stored > size - at || full > 16 * 1024 * 1024) return "The file is cut off";
    if (!strcmp(name, "END")) break;
    void (Loader::*use)(Reader &) = !strcmp(name, "INST") ? &Loader::objects : !strcmp(name, "PROP") ? &Loader::property : !strcmp(name, "PRNT") ? &Loader::parents : nullptr;
    if (use) {
      const uint8_t *data = file + at; uint8_t *room = nullptr;
      if (packed) {
        room = (uint8_t *)take(full ? full : 1);
        if (!room) return "There is not enough memory for this level";
        if (!(isZstd(data, packed) ? unpackZstd : unpackLz4)(data, packed, room, full)) { giveBack(room, full ? full : 1); return "The file is damaged"; }
        data = room;
      }
      Reader r = { data, data + full };
      (l.*use)(r);
      giveBack(room, full ? full : 1);
    }
    at += stored;
  }
  return l.problem;
}

}
}
