#include "source.h"
#include <stdio.h>
#include <string.h>
#include "../../core/files.h"
#include "../../hw/hw.h"
#include "../objects/world.h"
#include "unpack.h"

namespace engine {
namespace place {

const char UNREADABLE[] = "The file could not be read to its end";
static const char CUT_OFF[] = "The file is cut off";
static const uint8_t MAGIC[16] = { '<', 'r', 'o', 'b', 'l', 'o', 'x', '!', 0x89, 0xFF, 0x0D, 0x0A, 0x1A, 0x0A, 0, 0 };
static const size_t START = 32;       // the first piece
bool isPlace(const uint8_t *f, size_t n) { return n > START && !memcmp(f, MAGIC, 14); }

OnChip::~OnChip() { if (file) files::close(file); }
bool OnChip::open(const char *name) {
  uint32_t sum; if (file) { files::close(file); file = nullptr; }
  if (files::check(name, sum)) file = files::open(name);   // files::read does not look at the checksum
  return file;
}
size_t OnChip::size() { return file ? files::size(file) : 0; }
bool OnChip::read(size_t at, void *to, size_t n) { return file && files::read(file, at, to, n) == n; }

// ---- Numbers. Lists of them are sorted by bytes: first the highest byte of all, then the next one, and so on ----
static uint32_t word(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint32_t fromList(const uint8_t *p, int n, int i) { return (uint32_t)p[i] << 24 | p[i + n] << 16 | p[i + 2 * n] << 8 | p[i + 3 * n]; }
static inline int32_t signedFrom(uint32_t v) { return (int32_t)(v >> 1) ^ -(int32_t)(v & 1); }          // the sign is in the last bit
static inline float floatFrom(uint32_t v) { v = v >> 1 | v << 31; float f; memcpy(&f, &v, 4); return f; }
static inline int32_t add(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }        // numbers of objects are stored as the distance from the last one

uint32_t Reader::number() { const uint8_t *p = skip(4); return p ? word(p) : 0; }
const char *Reader::text(uint32_t &n) { n = number(); const char *s = (const char *)skip(n); if (!s) { n = 0; return ""; } return s; }
void Reader::name(char (&to)[40]) { uint32_t n; const char *s = text(n); snprintf(to, sizeof to, "%.*s", (int)(n < 39 ? n : 39), s); }

// ---- Pieces ----
Pieces::~Pieces() { letGo(); hw::slowFree(whole); }
void Pieces::letGo() { giveBack(room, roomSize); room = nullptr; }
uint8_t *Pieces::fetch(size_t where, size_t n) {
  uint8_t *p = (uint8_t *)take(n ? n : 1);
  if (!p) problem = NO_MEMORY;
  else if (!from->read(where, p, n)) { giveBack(p, n ? n : 1); p = nullptr; problem = UNREADABLE; }
  return p;
}
// Not with take(): this is there only while the file is read, and would not fit beside a large level in the engine's part
bool Pieces::unpackAll() {
  uint8_t head[8]; const size_t n = from->size() - sizeof head;
  if (!from->read(0, head, sizeof head)) { problem = UNREADABLE; return false; }
  const uint32_t full = word(head + 4); const uint8_t *packed = from->look(sizeof head, n); void *copy = nullptr;
  if (full >= 4 * 1024 * 1024) { problem = NO_MEMORY; return false; }
  if (!packed) {
    if (!(copy = hw::slowAlloc(n ? n : 1))) { problem = NO_MEMORY; return false; }
    if (!from->read(sizeof head, copy, n)) { hw::slowFree(copy); problem = UNREADABLE; return false; }
    packed = (const uint8_t *)copy;
  }
  whole = hw::slowAlloc(full ? full : 1);
  problem = whole ? unpack(packed, n, (uint8_t *)whole, full) : NO_MEMORY;
  hw::slowFree(copy); unpacked = InMemory(whole, full); from = &unpacked;
  return !problem;
}
bool Pieces::start() {
  if (at || problem) return !problem;
  uint8_t head[START + 1]; size_t n = from->size() < sizeof head ? from->size() : sizeof head;
  if (!from->read(0, head, n)) { problem = UNREADABLE; return false; }
  if (n >= 12 && !memcmp(head, "AORZ", 4)) {
    if (!unpackAll()) return false;
    n = from->size() < sizeof head ? from->size() : sizeof head; from->read(0, head, n);
  }
  if (!isPlace(head, n)) problem = n > 8 && !memcmp(head, "<roblox ", 8) ? "It is a place file in the old text format. Save it as a normal .rbxl first" : "It is not a Roblox place file";
  objects = n > 24 ? word(head + 20) : 0; at = START;
  return !problem;
}
bool Pieces::next(int wanted) {
  letGo(); piece = Reader();
  if (!start()) return false;
  while (!over && !problem) {
    hw::alive();
    uint8_t head[16]; const size_t size = from->size();
    if (size - at < sizeof head) { problem = CUT_OFF; break; }
    if (!from->read(at, head, sizeof head)) { problem = UNREADABLE; break; }
    const uint32_t packed = word(head + 4), full = word(head + 8), stored = packed ? packed : full; const size_t here = at + sizeof head;
    if (stored > size - here) { problem = CUT_OFF; break; }
    at = here + stored;
    if (!memcmp(head, "END", 4)) { over = true; break; }
    const int k = !memcmp(head, "INST", 4) ? OBJECTS : !memcmp(head, "PROP", 4) ? PROPERTY : !memcmp(head, "PRNT", 4) ? PARENTS : 0;
    if (!(k & wanted)) continue;
    if (full > largest) { problem = "A piece of this file is too large for Aordos"; break; }
    if (!use(here, packed, full)) break;
    kind = (Kind)k; return true;
  }
  return false;
}
bool Pieces::use(size_t here, uint32_t packed, uint32_t full) {
  const uint8_t *data = from->look(here, packed ? packed : full);
  if (packed) {
    uint8_t *copy = nullptr;
    if (!data) { copy = fetch(here, packed); if (!copy) return false; data = copy; }
    room = (uint8_t *)take(full ? full : 1); roomSize = full ? full : 1;
    problem = room ? unpack(data, packed, room, full) : NO_MEMORY;
    giveBack(copy, packed);
    if (problem) { letGo(); return false; }
    data = room;
  } else if (!data) { room = fetch(here, full); roomSize = full ? full : 1; if (!room) return false; data = room; }
  piece.at = data; piece.end = data + full;
  return true;
}

// ---- What is in them ----
Objects::Objects(Reader r) {
  group = r.number(); r.name(name); r.byte(); const uint32_t n = r.number();
  count = n < 65536 ? n : 0; list = n < 65536 ? r.skip((size_t)count * 4) : nullptr;
  bad = r.bad || !list || group >= MOST_GROUPS;
}
int32_t Objects::next() { return sum = add(sum, signedFrom(fromList(list, count, i++))); }
bool Objects::inOrder(int32_t &first) const {
  if (!count) return false;
  first = signedFrom(fromList(list, count, 0));
  for (int k = 1; k < count; k++) if (fromList(list, count, k) != 2) return false;   // 2 is how 1 is stored
  return true;
}

Parents::Parents(Reader r) {
  r.byte(); const uint32_t n = r.number();
  count = n < 65536 ? n : 0; if (n < 65536) { a = r.skip((size_t)count * 4); b = r.skip((size_t)count * 4); }
  bad = r.bad || !a || !b;
}
void Parents::next(int32_t &child, int32_t &parent) {
  child = lastChild = add(lastChild, signedFrom(fromList(a, count, i))); parent = lastParent = add(lastParent, signedFrom(fromList(b, count, i))); i++;
}

Property::Property(Reader r) { group = r.number(); r.name(name); kind = (Kind)r.byte(); rest = r; bad = r.bad; }
bool Property::begin(int count) {
  n = count; i = 0;
  int lists = 1, width = 4;
  switch (kind) {
    case TEXT: lists = 0; break;
    case BOOL: width = 1; break;
    case NUMBER: width = 8; break;
    case INT: case FLOAT: case BRICK: case ENUM: case REF: break;
    case VECTOR2: lists = 2; break;
    case COLOR: case VECTOR3: lists = 3; break;
    case COLOR8: lists = 3; width = 1; break;
    case CFRAME: lists = 3; break;
    default: return false;
  }
  // CFrames: a turn for each, then all positions. Two readers go through them at the same time: 'rest' stays at the turns
  Reader r = rest;
  if (kind == CFRAME) for (int k = 0; k < n && !r.bad; k++) if (!r.byte()) r.skip(36);
  for (int k = 0; k < lists; k++) list[k] = r.skip((size_t)n * width);
  bad = r.bad;
  return !bad;
}
Value Property::next() {
  const int k = i++; Value v;
  auto f = [&](int a) { return floatFrom(fromList(list[a], n, k)); };
  switch (kind) {
    case TEXT: { uint32_t l; const char *s = rest.text(l); v = Value::of(""); v.text = s; v.length = l; bad = rest.bad; break; }
    case BOOL: v = Value::of(list[0][k] != 0); break;
    case INT: v = Value::of((double)signedFrom(fromList(list[0], n, k))); break;
    case FLOAT: v = Value::of((double)f(0)); break;
    case NUMBER: { double x; memcpy(&x, list[0] + k * 8, 8); v = Value::of(x); break; }
    case ENUM: number = (int32_t)fromList(list[0], n, k); break;
    case REF: number = add(k ? number : 0, signedFrom(fromList(list[0], n, k))); break;
    case BRICK: number = (int32_t)fromList(list[0], n, k); if (const BrickColor *c = brickColor(number)) v = Value::color(colorFrom(c->color.r, c->color.g, c->color.b)); break;
    case VECTOR2: v = Value::of(V3{ f(0), f(1), 0 }); v.type = Type::VECTOR2; break;
    case VECTOR3: v = Value::of(V3{ f(0), f(1), f(2) }); break;
    case COLOR: v = Value::color({ f(0), f(1), f(2) }); break;
    case COLOR8: v = Value::color(colorFrom(list[0][k], list[1][k], list[2][k])); break;
    case CFRAME: {
      CF c = IDENTITY;
      if (const int turn = rest.byte()) {   // one of 24 simple ones
        static const V3 WAYS[6] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 } };
        const V3 x = WAYS[(turn - 1) / 6 % 6], y = WAYS[(turn - 1) % 6]; c = fromAxes(x, y, cross(x, y), {});
      } else if (const uint8_t *p = rest.skip(36)) memcpy(c.r, p, 36);
      c.p = { f(0), f(1), f(2) }; v = Value::of(c); break;
    }
  }
  return v;
}

// ---- Names ----
// Classes of which Aordos can use a simpler relative
static const char *const RELATIVES[][2] = { { "Seat", "Part" }, { "VehicleSeat", "Part" }, { "SkateboardPlatform", "Part" }, { "TrussPart", "Part" }, { "FlagStand", "Part" }, { "Platform", "Part" }, { "MeshPart", "Part" }, { "Instance", "Folder" }, { "Actor", "Model" }, { "WorldModel", "Model" }, { "UnionOperation", "Part" },
  { "Motor", "Motor6D" }, { "Snap", "Weld" }, { "ManualWeld", "Weld" }, { "Glue", "Weld" }, { "ManualGlue", "Weld" } };
// Names that properties have only in files
static const char *const FILE_NAMES[][2] = { { "size", "Size" }, { "shape", "Shape" }, { "Color3uint8", "Color" }, { "BrickColor", "Color" }, { "Health_XML", "Health" }, { "CoordinateFrame", "CFrame" } };

const char *relative(const char *name) { for (auto &x : RELATIVES) if (!strcmp(x[0], name)) return x[1]; return name; }
const Class *classFor(const char *name) {
  prepareClasses();   // there may be no world
  const Class *c = classNamed(relative(name));
  return c && c->create && !isA(*c, CameraClass) ? c : nullptr;   // the player brings a camera
}
const Member *propertyFor(const Class &c, const char *name) {
  for (auto &x : FILE_NAMES) if (!strcmp(x[0], name)) { name = x[1]; break; }
  if (!strcmp(name, "Parent")) return nullptr;
  for (const Class *k = &c; k; k = k->base) for (int i = 0; i < k->memberCount; i++) {
    const Member &m = k->members[i];
    if (m.kind == Member::PROPERTY && !strcmp(m.name, name)) return m.flags & (Member::READ_ONLY | Member::NO_EFFECT) ? nullptr : &m;
  }
  return nullptr;
}
bool fits(const Member &m, const Property &p, Value &v) {
  if (p.kind == Property::ENUM && m.type == Type::ENUM) v = Value::of(findItem(ENUMS[m.enumId], p.number));
  if (p.kind == Property::BRICK && m.type == Type::BRICK && v.type != Type::NIL) v = Value::of(brickColor(p.number));
  if (m.type == Type::INT || m.type == Type::FLOAT || m.type == Type::NUMBER) return v.type == Type::NUMBER;
  return v.type == m.type && !(m.type == Type::ENUM && !v.item);
}

}
}
