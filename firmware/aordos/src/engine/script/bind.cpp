// Shows the engine's objects and types to Luau, with Roblox's names and behaviour.
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/shell.h"
#include "../../core/types.h"
#include "../objects/tools.h"
#include "../place/place.h"
#include "scripts.h"

namespace engine {
using namespace types;

// ---- Names. Luau gives every known name a number, so looking up a property compares numbers, not text ----
struct Entry { const Class *cls; const Member *member; int (*method)(lua_State *); int next; };
static List<const char *> names; static List<int> firstEntry; static List<Entry> entries;
static int16_t *table = nullptr; static const int TABLE = 2048;
static uint32_t hash(const char *s, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int findName(const char *s, size_t n) {
  if (table) for (uint32_t i = hash(s, n) % TABLE; table[i]; i = (i + 1) % TABLE) { const char *k = names[table[i] - 1]; if (!strncmp(k, s, n) && !k[n]) return table[i] - 1; }
  return -1;
}
static bool addEntry(const char *name, const Entry &e) {
  size_t n = strlen(name); int id = findName(name, n);
  if (id < 0) { id = names.count; if (!names.add(name) || !firstEntry.add(-1)) return false; uint32_t i = hash(name, n) % TABLE; while (table[i]) i = (i + 1) % TABLE; table[i] = id + 1; }
  Entry x = e; x.next = firstEntry[id]; firstEntry[id] = entries.count; return entries.add(x);
}
bool prepareNames() {   // false when there is no memory. forgetNames cleans up
  if (table) return true;
  prepareClasses();
  table = (int16_t *)take(TABLE * sizeof *table);
  bool all = table;
  for (int c = 0; all && c < classCount(); c++) { const Class &k = classAt(c); for (int i = 0; all && i < k.memberCount; i++) all = addEntry(k.members[i].name, { &k, &k.members[i], nullptr, -1 }); }
  for (int i = 0; all && i < METHOD_COUNT; i++) all = addEntry(METHODS[i].name, { METHODS[i].cls, nullptr, METHODS[i].f, -1 });
  return all;
}
void forgetNames() { giveBack(table, TABLE * sizeof *table); table = nullptr; names.clear(); firstEntry.clear(); entries.clear(); }
static int16_t nameNumber(lua_State *, const char *s, size_t n) { return (int16_t)findName(s, n); }
static const Entry *lookUp(const Class &c, int atom) {
  if (atom >= 0) for (int i = firstEntry[atom]; i >= 0; i = entries[i].next) if (isA(c, *entries[i].cls)) return &entries[i];
  return nullptr;
}

// In the first years, names began with a small letter: findFirstChild, brickColor, className. Roblox still understands them
static const Entry *lookUpOld(const Class &c, const char *name) {
  char now[40]; size_t n = strlen(name);
  if (*name < 'a' || *name > 'z' || n >= sizeof now) return nullptr;
  memcpy(now, name, n + 1); now[0] -= 32;
  return lookUp(c, findName(now, n));
}

// ---- Objects: one handle for each, so == and tables with objects as keys work ----
static const int HANDLES = -7001;   // places in the registry
static const int ITEMS = -7002;
void pushObject(lua_State *L, Object *o) {
  if (!o) { lua_pushnil(L); return; }
  lua_rawgeti(L, LUA_REGISTRYINDEX, HANDLES);
  const int place = o->id & 0xFFFF;   // without the round, so that the table stays dense: 16 bytes for each object instead of 32. An old handle in the same place belongs to another object
  lua_rawgeti(L, -1, place);
  Object **h = (Object **)lua_touserdatatagged(L, -1, OBJECT);
  if (h && *h == o) { lua_remove(L, -2); return; }
  lua_pop(L, 1);
  *(Object **)lua_newuserdatataggedwithmetatable(L, sizeof o, OBJECT) = o;
  o->hold();
  lua_pushvalue(L, -1); lua_rawseti(L, -3, place);
  lua_remove(L, -2);
}
static Object *maybeObject(lua_State *L, int i) { Object **h = (Object **)lua_touserdatatagged(L, i, OBJECT); return h ? *h : nullptr; }
Object *toObject(lua_State *L, int i) { Object *o = maybeObject(L, i); if (!o) luaL_typeerror(L, i, "Instance"); return o; }
Object *toClass(lua_State *L, int i, const Class &c) { Object *o = maybeObject(L, i); if (!o || !isA(o->cls, c)) luaL_typeerror(L, i, c.name); return o; }
static void objectGone(lua_State *, void *p) { (*(Object **)p)->releaseLater(); }   // Luau cleans up: nothing may be deleted now

struct SignalRef { Object *object; const Member *event, *property; };
static void pushSignal(lua_State *L, Object *o, const Member *event, const Member *property) {
  *(SignalRef *)lua_newuserdatataggedwithmetatable(L, sizeof(SignalRef), SIGNAL) = { o, event, property }; o->hold();
}
static void signalGone(lua_State *, void *p) { ((SignalRef *)p)->object->releaseLater(); }

// ---- Values ----
void pushCFrame(lua_State *L, const CF &c) { *(CF *)lua_newuserdatataggedwithmetatable(L, sizeof(CF), CFRAME) = c; }
void pushVector2(lua_State *L, float x, float y) { float *v = (float *)lua_newuserdatataggedwithmetatable(L, 8, VECTOR2); v[0] = x; v[1] = y; }
void pushItem(lua_State *L, const EnumItem *item) {
  if (!item) { lua_pushnil(L); return; }
  lua_rawgeti(L, LUA_REGISTRYINDEX, ITEMS);
  lua_pushlightuserdata(L, (void *)item); lua_rawget(L, -2);
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    *(const EnumItem **)lua_newuserdatataggedwithmetatable(L, sizeof item, ENUM_ITEM) = item;
    lua_pushlightuserdata(L, (void *)item); lua_pushvalue(L, -2); lua_rawset(L, -4);
  }
  lua_remove(L, -2);
}
static void pushBrick(lua_State *L, const BrickColor *c) { *(const BrickColor **)lua_newuserdatataggedwithmetatable(L, sizeof c, BRICK_COLOR) = c ? c : brickColor(194); }
void pushValue(lua_State *L, const Value &v) {
  switch (v.type) {
    case Type::NIL: lua_pushnil(L); break;
    case Type::BOOL: lua_pushboolean(L, v.b); break;
    case Type::INT: case Type::FLOAT: case Type::NUMBER: lua_pushnumber(L, v.n); break;
    case Type::TEXT: lua_pushlstring(L, v.text, v.length); break;
    case Type::VECTOR3: lua_pushvector(L, v.v.x, v.v.y, v.v.z); break;
    case Type::VECTOR2: pushVector2(L, v.v.x, v.v.y); break;
    case Type::CFRAME: pushCFrame(L, v.cf); break;
    case Type::COLOR: pushColor3(L, { v.v.x, v.v.y, v.v.z }); break;
    case Type::ENUM: pushItem(L, v.item); break;
    case Type::OBJECT: pushObject(L, v.object); break;
    case Type::BRICK: pushBrick(L, v.brick); break;
  }
}
V3 toVector3(lua_State *L, int i) { const float *v = lua_tovector(L, i); if (!v) luaL_typeerror(L, i, "Vector3"); return { v[0], v[1], v[2] }; }
CF toCFrame(lua_State *L, int i) { return *(CF *)check(L, i, CFRAME, "CFrame"); }
bool readValue(lua_State *L, int i, Type type, int enumId, Value &v) {
  v.type = type;
  switch (type) {
    case Type::NIL: return false;
    case Type::BOOL: if (!lua_isboolean(L, i)) return false; v.b = lua_toboolean(L, i); return true;
    case Type::INT: case Type::FLOAT: case Type::NUMBER: if (!lua_isnumber(L, i)) return false; v.n = lua_tonumber(L, i); return true;
    case Type::TEXT: { if (!lua_isstring(L, i)) return false; size_t n; v.text = lua_tolstring(L, i, &n); v.length = n; return true; }
    case Type::VECTOR3: { const float *p = lua_tovector(L, i); if (!p) return false; v.v = { p[0], p[1], p[2] }; return true; }
    case Type::VECTOR2: { float *p = (float *)lua_touserdatatagged(L, i, VECTOR2); if (!p) return false; v.v = { p[0], p[1], 0 }; return true; }
    case Type::CFRAME: { CF *p = (CF *)lua_touserdatatagged(L, i, CFRAME); if (!p) return false; v.cf = *p; return true; }
    case Type::COLOR: { Color3 *p = (Color3 *)lua_touserdatatagged(L, i, COLOR3); if (!p) return false; v.v = { p->r, p->g, p->b }; return true; }
    case Type::OBJECT: if (lua_isnoneornil(L, i)) { v.object = nullptr; return true; } v.object = maybeObject(L, i); return v.object != nullptr;
    case Type::BRICK: { const BrickColor **p = (const BrickColor **)lua_touserdatatagged(L, i, BRICK_COLOR); if (!p) return false; v.brick = *p; return true; }
    case Type::ENUM:
      if (const EnumItem **p = (const EnumItem **)lua_touserdatatagged(L, i, ENUM_ITEM)) { v.item = *p; return v.item->type == &ENUMS[enumId]; }
      if (lua_type(L, i) == LUA_TNUMBER) v.item = findItem(ENUMS[enumId], lua_tointeger(L, i)); else if (lua_type(L, i) == LUA_TSTRING) v.item = findItem(ENUMS[enumId], lua_tostring(L, i)); else return false;
      return v.item != nullptr;
  }
  return false;
}
const EnumItem *toItem(lua_State *L, int i, int enumId) { Value v; if (!readValue(L, i, Type::ENUM, enumId, v)) luaL_typeerror(L, i, ENUMS[enumId].name); return v.item; }
static const char *typeName(const Member &m) {
  static const char *const N[] = { "nil", "boolean", "number", "number", "number", "string", "Vector3", "Vector2", "CFrame", "Color3", "", "Instance", "BrickColor" };
  return m.type == Type::ENUM ? ENUMS[m.enumId].name : N[(int)m.type];
}

// ---- Instance ----
static int objectIndex(lua_State *L) {
  Object *o = toObject(L, 1); int atom; const char *key = lua_tostringatom(L, 2, &atom);
  if (!key) luaL_typeerror(L, 2, "string");
  const Entry *e = lookUp(o->cls, atom); Object *child = e ? nullptr : o->findChild(key);
  if (!e && !child) e = lookUpOld(o->cls, key);
  if (e) {
    if (e->method) lua_pushcfunction(L, e->method, key);
    else if (e->member->kind == Member::EVENT) pushSignal(L, o, e->member, nullptr);
    else pushValue(L, o->get(*e->member));
    return 1;
  }
  if (!child && o == Scripts::of(L).world.game) child = Scripts::of(L).world.service(key);   // game.Lighting and the like, also before anybody used them
  if (child) { pushObject(L, child); return 1; }
  if (o->cls.flags & Class::LOOSE) { for (int i = 0; i < o->attributes.count; i++) if (!strcmp(o->attributes[i]->name.get(), key)) { pushValue(L, o->getAttribute(*o->attributes[i])); return 1; } lua_pushnil(L); return 1; }
  char path[120]; o->path(path, sizeof path);
  luaL_error(L, "%s is not a valid member of %s \"%s\"", key, o->cls.name, path);
}
static int objectNewIndex(lua_State *L) {
  Object *o = toObject(L, 1); int atom; const char *key = lua_tostringatom(L, 2, &atom);
  if (!key) luaL_typeerror(L, 2, "string");
  const Entry *e = lookUp(o->cls, atom);
  if (!e) e = lookUpOld(o->cls, key);
  if (!e && o->cls.flags & Class::LOOSE) {   // remembered, without any effect
    static const Type TRY[] = { Type::BOOL, Type::VECTOR3, Type::VECTOR2, Type::CFRAME, Type::COLOR, Type::BRICK, Type::OBJECT }; Value v; int t = lua_type(L, 3);
    if (t == LUA_TNUMBER) readValue(L, 3, Type::NUMBER, 0, v); else if (t == LUA_TSTRING) readValue(L, 3, Type::TEXT, 0, v); else if (t != LUA_TNIL) { bool ok = false; for (Type k : TRY) if (readValue(L, 3, k, 0, v)) { ok = true; break; } if (!ok) return 0; }
    if (t == LUA_TNIL) v = Value();
    if (!o->setAttribute(key, v)) luaL_error(L, "There is not enough memory");
    return 0;
  }
  if (!e || !e->member || e->member->kind != Member::PROPERTY) { char path[120]; o->path(path, sizeof path); luaL_error(L, "%s is not a valid member of %s \"%s\"", key, o->cls.name, path); }
  Value v;
  if (!readValue(L, 3, e->member->type, e->member->enumId, v)) luaL_error(L, "Unable to assign property %s. %s expected, got %s", key, typeName(*e->member), luaL_typename(L, 3));
  if (const char *problem = o->set(*e->member, v)) luaL_error(L, "Unable to assign property %s: %s", key, problem);
  return 0;
}
static int objectCall(lua_State *L) {
  Object *o = toObject(L, 1); int atom; const char *key = lua_namecallatom(L, &atom);
  const Entry *e = lookUp(o->cls, atom);
  if (!e) e = lookUpOld(o->cls, key);
  if (e && e->method) return e->method(L);
  if (!e && o->cls.flags & Class::LOOSE) return 0;   // Sound:Play() and the like
  char path[120]; o->path(path, sizeof path);
  if (e) luaL_error(L, "%s of %s \"%s\" cannot be called", key, o->cls.name, path);
  luaL_error(L, "%s is not a valid member of %s \"%s\"", key, o->cls.name, path);
}
static int objectText(lua_State *L) { lua_pushstring(L, toObject(L, 1)->name()); return 1; }
void makeRoom(lua_State *L) { lua_gc(L, LUA_GCCOLLECT, 0); Scripts::of(L).world.cleanUp(); }   // objects that no script knows any more can go at once
static int instanceNew(lua_State *L) {
  lua_settop(L, 2);
  const char *name = luaL_checkstring(L, 1); const Class *c = classNamed(place::relative(name));
  if (!c) luaL_error(L, "Aordos does not support the class \"%s\"", name);
  if (!(c->flags & Class::CREATABLE)) luaL_error(L, "Unable to create an Instance of type \"%s\"", name);
  if (isA(*c, LooseClass)) { World &w = Scripts::of(L).world; const uint64_t bit = 1ull << ((c->first - LooseClass.first) & 63); if (!(w.mentioned & bit)) { w.mentioned |= bit; shell::log("[game] %s objects do nothing on Aordos yet", name); } }   // only for the log
  World &world = Scripts::of(L).world; Object *o = world.create(*c);
  if (!o) { makeRoom(L); o = world.create(*c); }
  if (!o) luaL_error(L, "There is not enough memory for more objects");
  o->hold(); world.passOn(o); pushObject(L, o);
  if (!lua_isnoneornil(L, 2)) if (const char *problem = o->setParent(toObject(L, 2))) luaL_error(L, "%s", problem);
  return 1;
}
const Member *propertyNamed(const Class &c, const char *name) {
  const Entry *e = lookUp(c, findName(name, strlen(name)));
  return e && e->member && e->member->kind == Member::PROPERTY ? e->member : nullptr;
}
void pushPropertySignal(lua_State *L, Object *o, const Member *m) { pushSignal(L, o, nullptr, m); }

// ---- RBXScriptSignal and RBXScriptConnection ----
static int signalConnect(lua_State *L, bool once) {
  SignalRef &s = *(SignalRef *)check(L, 1, SIGNAL, "RBXScriptSignal");
  luaL_checktype(L, 2, LUA_TFUNCTION);
  if (s.object->destroyed) luaL_error(L, "The object of this event was destroyed");
  Scripts::Ear *e = Scripts::of(L).listen(L, *s.object, s.event, s.property, 2, once);
  Scripts::Ear **c = (Scripts::Ear **)lua_newuserdatataggedwithmetatable(L, sizeof e, CONNECTION);
  *c = e; e->owners++;
  return 1;
}
static int signalCall(lua_State *L) {
  SignalRef &s = *(SignalRef *)check(L, 1, SIGNAL, "RBXScriptSignal"); const char *k = lua_namecallatom(L, nullptr);
  if (!strcmp(k, "Connect") || !strcmp(k, "connect") || !strcmp(k, "ConnectParallel")) return signalConnect(L, false);
  if (!strcmp(k, "Once")) return signalConnect(L, true);
  if (!strcmp(k, "Wait") || !strcmp(k, "wait")) {
    if (!lua_isyieldable(L)) luaL_error(L, "Wait cannot be used here");
    Scripts::of(L).listen(L, *s.object, s.event, s.property, 0, true);
    lua_settop(L, 0);
    return lua_yield(L, 0);
  }
  wrongMember(L, "RBXScriptSignal", k);
}
static int signalText(lua_State *L) { SignalRef &s = *(SignalRef *)check(L, 1, SIGNAL, "RBXScriptSignal"); char t[80]; snprintf(t, sizeof t, "Signal %s", s.event ? s.event->name : s.property->name); lua_pushstring(L, t); return 1; }
static int connectionCall(lua_State *L) {
  Scripts::Ear *e = *(Scripts::Ear **)check(L, 1, CONNECTION, "RBXScriptConnection"); const char *k = lua_namecallatom(L, nullptr);
  if (strcmp(k, "Disconnect") && strcmp(k, "disconnect")) wrongMember(L, "RBXScriptConnection", k);
  e->on = false;
  return 0;
}
static int connectionIndex(lua_State *L) {
  Scripts::Ear *e = *(Scripts::Ear **)check(L, 1, CONNECTION, "RBXScriptConnection"); const char *k = luaL_checkstring(L, 2);
  if (strcmp(k, "Connected")) wrongMember(L, "RBXScriptConnection", k);
  lua_pushboolean(L, e->on);
  return 1;
}
static void connectionGone(lua_State *L, void *p) { Scripts::Ear *e = *(Scripts::Ear **)p; if (--e->owners <= 0) { Scripts::of(L).forget(e); engine::drop(e); } }   // its function was already let go

// ---- Enum ----
static int enumsIndex(lua_State *L) {
  const char *k = luaL_checkstring(L, 2);
  for (int i = 0; i < E_COUNT; i++) if (!strcmp(ENUMS[i].name, k)) { *(const EnumType **)lua_newuserdatataggedwithmetatable(L, sizeof(void *), ENUM_TYPE) = &ENUMS[i]; return 1; }
  luaL_error(L, "%s is not an Enum that Aordos supports", k);
}
static int enumIndex(lua_State *L) {
  const EnumType *t = *(const EnumType **)check(L, 1, ENUM_TYPE, "Enum"); const char *k = luaL_checkstring(L, 2);
  if (const EnumItem *i = findItem(*t, k)) { pushItem(L, i); return 1; }
  luaL_error(L, "%s is not a valid member of \"Enum.%s\"", k, t->name);
}
static int enumCall(lua_State *L) {
  const EnumType *t = *(const EnumType **)check(L, 1, ENUM_TYPE, "Enum"); const char *k = lua_namecallatom(L, nullptr);
  if (!strcmp(k, "GetEnumItems")) { lua_createtable(L, t->count, 0); for (int i = 0; i < t->count; i++) { pushItem(L, &t->items[i]); lua_rawseti(L, -2, i + 1); } return 1; }
  if (!strcmp(k, "FromName")) { pushItem(L, findItem(*t, luaL_checkstring(L, 2))); return 1; }
  if (!strcmp(k, "FromValue")) { pushItem(L, findItem(*t, luaL_checkinteger(L, 2))); return 1; }
  wrongMember(L, "Enum", k);
}
static int enumText(lua_State *L) { lua_pushstring(L, (*(const EnumType **)check(L, 1, ENUM_TYPE, "Enum"))->name); return 1; }
static int enumEq(lua_State *L) { lua_pushboolean(L, *(void **)check(L, 1, ENUM_TYPE, "Enum") == *(void **)check(L, 2, ENUM_TYPE, "Enum")); return 1; }
static int itemIndex(lua_State *L) {
  const EnumItem *i = *(const EnumItem **)check(L, 1, ENUM_ITEM, "EnumItem"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Name")) lua_pushstring(L, i->name);
  else if (!strcmp(k, "Value")) lua_pushinteger(L, i->value);
  else if (!strcmp(k, "EnumType")) *(const EnumType **)lua_newuserdatataggedwithmetatable(L, sizeof(void *), ENUM_TYPE) = i->type;
  else wrongMember(L, "EnumItem", k);
  return 1;
}
static int itemText(lua_State *L) { const EnumItem *i = *(const EnumItem **)check(L, 1, ENUM_ITEM, "EnumItem"); char s[80]; snprintf(s, sizeof s, "Enum.%s.%s", i->type->name, i->name); lua_pushstring(L, s); return 1; }

// ---- BrickColor: Roblox's old named colours ----
static const BrickColor *toBrick(lua_State *L, int i) { return *(const BrickColor **)check(L, i, BRICK_COLOR, "BrickColor"); }
static int brickNew(lua_State *L) {
  const BrickColor *c = nullptr;
  if (lua_type(L, 1) == LUA_TNUMBER && lua_gettop(L) >= 3) c = nearestBrickColor({ (float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3) });
  else if (lua_type(L, 1) == LUA_TNUMBER) c = brickColor(lua_tointeger(L, 1));
  else if (Color3 *p = (Color3 *)lua_touserdatatagged(L, 1, COLOR3)) c = nearestBrickColor({ p->r, p->g, p->b });
  else if (!lua_isnoneornil(L, 1)) c = brickColor(luaL_checkstring(L, 1));   // old scripts sometimes pass nothing
  pushBrick(L, c);   // an unknown one gives Medium stone grey, as in Roblox
  return 1;
}
static int brickPalette(lua_State *L) { int n = luaL_checkinteger(L, 1); for (int i = 0; const BrickColor *c = brickColorAt(i); i++) if (c->palette == n) { pushBrick(L, c); return 1; } luaL_error(L, "palette index out of range"); }
static int brickRandom(lua_State *L) { static uint32_t seed = 12345; for (;;) { seed = seed * 1664525 + 1013904223 + (uint32_t)Scripts::of(L).now; const BrickColor *c = brickColorAt((seed >> 16) % 208); if (c && c->palette >= 0) { pushBrick(L, c); return 1; } } }
static int brickNamed(lua_State *L) { pushBrick(L, brickColor(lua_tostring(L, lua_upvalueindex(1)))); return 1; }
static int brickIndex(lua_State *L) {
  const BrickColor *c = toBrick(L, 1); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Name") || !strcmp(k, "name")) lua_pushstring(L, c->name); else if (!strcmp(k, "Number") || !strcmp(k, "number")) lua_pushinteger(L, c->number);
  else if (!strcmp(k, "Color") || !strcmp(k, "color")) pushColor3(L, { c->color.r / 255.0f, c->color.g / 255.0f, c->color.b / 255.0f });
  else if (!strcmp(k, "r")) lua_pushnumber(L, c->color.r / 255.0); else if (!strcmp(k, "g")) lua_pushnumber(L, c->color.g / 255.0); else if (!strcmp(k, "b")) lua_pushnumber(L, c->color.b / 255.0);
  else wrongMember(L, "BrickColor", k);
  return 1;
}
static int brickEq(lua_State *L) { lua_pushboolean(L, toBrick(L, 1) == toBrick(L, 2)); return 1; }
static int brickText(lua_State *L) { lua_pushstring(L, toBrick(L, 1)->name); return 1; }

// ---- Vector3: Luau's own vector, so adding and multiplying cost almost nothing ----
static float num(lua_State *L, int i, float other = 0) { return (float)luaL_optnumber(L, i, other); }
static void push(lua_State *L, V3 v) { lua_pushvector(L, v.x, v.y, v.z); }
static int v3New(lua_State *L) { lua_pushvector(L, num(L, 1), num(L, 2), num(L, 3)); return 1; }
static int v3Normal(lua_State *L) { static const V3 N[] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, -1 } }; push(L, N[toItem(L, 1, E_NormalId)->value]); return 1; }
static int v3Index(lua_State *L) {
  V3 v = toVector3(L, 1); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Magnitude") || !strcmp(k, "magnitude")) lua_pushnumber(L, length(v));
  else if (!strcmp(k, "Unit") || !strcmp(k, "unit")) { float l = length(v); push(L, v * (1 / l)); }   // a vector without length gives nan, as in Roblox
  else if (!strcmp(k, "X") || !strcmp(k, "x")) lua_pushnumber(L, v.x);
  else if (!strcmp(k, "Y") || !strcmp(k, "y")) lua_pushnumber(L, v.y);
  else if (!strcmp(k, "Z") || !strcmp(k, "z")) lua_pushnumber(L, v.z);
  else wrongMember(L, "Vector3", k);
  return 1;
}
static int v3Call(lua_State *L) {
  V3 v = toVector3(L, 1); const char *k = lua_namecallatom(L, nullptr);
  auto each = [&](float (*f)(float)) { push(L, { f(v.x), f(v.y), f(v.z) }); return 1; };
  if (!strcmp(k, "Dot")) { lua_pushnumber(L, dot(v, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "Cross")) { push(L, cross(v, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "Lerp")) { push(L, lerp(v, toVector3(L, 2), (float)luaL_checknumber(L, 3))); return 1; }
  if (!strcmp(k, "Abs")) return each(fabsf);
  if (!strcmp(k, "Floor")) return each(floorf);
  if (!strcmp(k, "Ceil")) return each(ceilf);
  if (!strcmp(k, "Sign")) return each([](float f) { return f > 0 ? 1.0f : f < 0 ? -1.0f : 0.0f; });
  if (!strcmp(k, "Max")) { V3 o = toVector3(L, 2); push(L, { fmaxf(v.x, o.x), fmaxf(v.y, o.y), fmaxf(v.z, o.z) }); return 1; }
  if (!strcmp(k, "Min")) { V3 o = toVector3(L, 2); push(L, { fminf(v.x, o.x), fminf(v.y, o.y), fminf(v.z, o.z) }); return 1; }
  if (!strcmp(k, "Angle")) { V3 o = toVector3(L, 2); float a = atan2f(length(cross(v, o)), dot(v, o)); if (!lua_isnoneornil(L, 3) && dot(cross(v, o), toVector3(L, 3)) < 0) a = -a; lua_pushnumber(L, a); return 1; }
  if (!strcmp(k, "FuzzyEq")) { V3 d = v - toVector3(L, 2); float e = num(L, 3, 1e-5f); lua_pushboolean(L, dot(d, d) <= e * e * fmaxf(1, dot(v, v))); return 1; }
  wrongMember(L, "Vector3", k);
}
static int v3Text(lua_State *L) { V3 v = toVector3(L, 1); char s[80]; snprintf(s, sizeof s, "%g, %g, %g", v.x, v.y, v.z); lua_pushstring(L, s); return 1; }

// ---- Vector2 ----
struct V2 { float x, y; };
static V2 toV2(lua_State *L, int i) { return *(V2 *)check(L, i, VECTOR2, "Vector2"); }
static int v2New(lua_State *L) { pushVector2(L, num(L, 1), num(L, 2)); return 1; }
static int v2Index(lua_State *L) {
  V2 v = toV2(L, 1); const char *k = luaL_checkstring(L, 2); float l = sqrtf(v.x * v.x + v.y * v.y);
  if (!strcmp(k, "X") || !strcmp(k, "x")) lua_pushnumber(L, v.x); else if (!strcmp(k, "Y") || !strcmp(k, "y")) lua_pushnumber(L, v.y);
  else if (!strcmp(k, "Magnitude")) lua_pushnumber(L, l); else if (!strcmp(k, "Unit")) pushVector2(L, v.x / l, v.y / l); else wrongMember(L, "Vector2", k);
  return 1;
}
static int v2Call(lua_State *L) {
  V2 v = toV2(L, 1); const char *k = lua_namecallatom(L, nullptr); V2 o = toV2(L, 2);
  if (!strcmp(k, "Dot")) { lua_pushnumber(L, v.x * o.x + v.y * o.y); return 1; }
  if (!strcmp(k, "Lerp")) { float t = (float)luaL_checknumber(L, 3); pushVector2(L, v.x + (o.x - v.x) * t, v.y + (o.y - v.y) * t); return 1; }
  wrongMember(L, "Vector2", k);
}
static int v2Add(lua_State *L) { V2 a = toV2(L, 1), b = toV2(L, 2); pushVector2(L, a.x + b.x, a.y + b.y); return 1; }
static int v2Sub(lua_State *L) { V2 a = toV2(L, 1), b = toV2(L, 2); pushVector2(L, a.x - b.x, a.y - b.y); return 1; }
static int v2Mul(lua_State *L) { V2 a, b; if (lua_isnumber(L, 1)) a = { num(L, 1), num(L, 1) }; else a = toV2(L, 1); if (lua_isnumber(L, 2)) b = { num(L, 2), num(L, 2) }; else b = toV2(L, 2); pushVector2(L, a.x * b.x, a.y * b.y); return 1; }
static int v2Div(lua_State *L) { V2 a = toV2(L, 1), b; if (lua_isnumber(L, 2)) b = { num(L, 2), num(L, 2) }; else b = toV2(L, 2); pushVector2(L, a.x / b.x, a.y / b.y); return 1; }
static int v2Neg(lua_State *L) { V2 a = toV2(L, 1); pushVector2(L, -a.x, -a.y); return 1; }
static int v2Eq(lua_State *L) { V2 a = toV2(L, 1), b = toV2(L, 2); lua_pushboolean(L, a.x == b.x && a.y == b.y); return 1; }
static int v2Text(lua_State *L) { V2 v = toV2(L, 1); char s[60]; snprintf(s, sizeof s, "%g, %g", v.x, v.y); lua_pushstring(L, s); return 1; }

// ---- CFrame ----
static int cfNew(lua_State *L) {
  int n = lua_gettop(L);
  if (n == 0) { pushCFrame(L, IDENTITY); return 1; }
  if (lua_isvector(L, 1)) { V3 p = toVector3(L, 1); pushCFrame(L, n > 1 && !lua_isnil(L, 2) ? lookAt(p, toVector3(L, 2)) : at(p)); return 1; }
  CF c = at({ (float)luaL_checknumber(L, 1), (float)luaL_checknumber(L, 2), (float)luaL_checknumber(L, 3) });
  if (n == 7) {
    float x = num(L, 4), y = num(L, 5), z = num(L, 6), w = num(L, 7), l = sqrtf(x * x + y * y + z * z + w * w);
    if (l > 0) { x /= l; y /= l; z /= l; w /= l; }
    const float r[9] = { 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y), 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x), 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y) };
    memcpy(c.r, r, sizeof r);
  } else if (n == 12) for (int i = 0; i < 9; i++) c.r[i] = (float)luaL_checknumber(L, 4 + i);
  else if (n != 3) luaL_error(L, "CFrame.new takes 0, 1, 2, 3, 7 or 12 values");
  pushCFrame(L, c);
  return 1;
}
static int cfAngles(lua_State *L) { pushCFrame(L, angles(num(L, 1), num(L, 2), num(L, 3))); return 1; }
static int cfOrientation(lua_State *L) { pushCFrame(L, angles(0, num(L, 2), 0) * angles(num(L, 1), 0, 0) * angles(0, 0, num(L, 3))); return 1; }
static int cfAxis(lua_State *L) { pushCFrame(L, fromAxisAngle(toVector3(L, 1), (float)luaL_checknumber(L, 2))); return 1; }
static int cfLookAt(lua_State *L) { pushCFrame(L, lookAt(toVector3(L, 1), toVector3(L, 2), lua_isnoneornil(L, 3) ? V3{ 0, 1, 0 } : toVector3(L, 3))); return 1; }
static int cfLookAlong(lua_State *L) { V3 p = toVector3(L, 1); pushCFrame(L, lookAt(p, p + toVector3(L, 2), lua_isnoneornil(L, 3) ? V3{ 0, 1, 0 } : toVector3(L, 3))); return 1; }
static int cfMatrix(lua_State *L) { V3 x = toVector3(L, 2), y = toVector3(L, 3); pushCFrame(L, fromAxes(x, y, lua_isnoneornil(L, 4) ? unit(cross(x, y)) : toVector3(L, 4), toVector3(L, 1))); return 1; }
static int cfIndex(lua_State *L) {
  const CF &c = *(CF *)check(L, 1, CFRAME, "CFrame"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Position") || !strcmp(k, "p")) push(L, c.p);
  else if (!strcmp(k, "LookVector") || !strcmp(k, "lookVector")) push(L, -c.back());
  else if (!strcmp(k, "RightVector") || !strcmp(k, "rightVector") || !strcmp(k, "XVector")) push(L, c.right());
  else if (!strcmp(k, "UpVector") || !strcmp(k, "upVector") || !strcmp(k, "YVector")) push(L, c.up());
  else if (!strcmp(k, "ZVector")) push(L, c.back());
  else if (!strcmp(k, "X") || !strcmp(k, "x")) lua_pushnumber(L, c.p.x);
  else if (!strcmp(k, "Y") || !strcmp(k, "y")) lua_pushnumber(L, c.p.y);
  else if (!strcmp(k, "Z") || !strcmp(k, "z")) lua_pushnumber(L, c.p.z);
  else if (!strcmp(k, "Rotation")) { CF r = c; r.p = {}; pushCFrame(L, r); }
  else wrongMember(L, "CFrame", k);
  return 1;
}
static int cfCall(lua_State *L) {
  CF c = toCFrame(L, 1); const char *k = lua_namecallatom(L, nullptr); float x, y, z;
  if (!strcmp(k, "Inverse") || !strcmp(k, "inverse")) { pushCFrame(L, inverse(c)); return 1; }
  if (!strcmp(k, "ToWorldSpace") || !strcmp(k, "toWorldSpace")) { pushCFrame(L, c * toCFrame(L, 2)); return 1; }
  if (!strcmp(k, "ToObjectSpace") || !strcmp(k, "toObjectSpace")) { pushCFrame(L, inverse(c) * toCFrame(L, 2)); return 1; }
  if (!strcmp(k, "PointToWorldSpace") || !strcmp(k, "pointToWorldSpace")) { push(L, toWorld(c, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "PointToObjectSpace") || !strcmp(k, "pointToObjectSpace")) { push(L, engine::toObject(c, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "VectorToWorldSpace") || !strcmp(k, "vectorToWorldSpace")) { push(L, rotate(c, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "VectorToObjectSpace") || !strcmp(k, "vectorToObjectSpace")) { push(L, unrotate(c, toVector3(L, 2))); return 1; }
  if (!strcmp(k, "Lerp") || !strcmp(k, "lerp")) { pushCFrame(L, mix(c, toCFrame(L, 2), (float)luaL_checknumber(L, 3))); return 1; }
  if (!strcmp(k, "Orthonormalize")) { pushCFrame(L, orthonormal(c)); return 1; }
  if (!strcmp(k, "GetComponents") || !strcmp(k, "components")) { lua_pushnumber(L, c.p.x); lua_pushnumber(L, c.p.y); lua_pushnumber(L, c.p.z); for (float r : c.r) lua_pushnumber(L, r); return 12; }
  if (!strcmp(k, "ToEulerAnglesXYZ") || !strcmp(k, "toEulerAnglesXYZ") || !strcmp(k, "ToEulerAngles")) { toAngles(c, x, y, z); lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, z); return 3; }
  if (!strcmp(k, "ToOrientation") || !strcmp(k, "ToEulerAnglesYXZ")) { lua_pushnumber(L, asinf(clampf(-c.r[5], -1, 1))); lua_pushnumber(L, atan2f(c.r[2], c.r[8])); lua_pushnumber(L, atan2f(c.r[3], c.r[4])); return 3; }
  if (!strcmp(k, "ToAxisAngle")) { V3 a = { c.r[7] - c.r[5], c.r[2] - c.r[6], c.r[3] - c.r[1] }; float s = length(a) / 2, t = (c.r[0] + c.r[4] + c.r[8] - 1) / 2; push(L, s > 1e-6f ? unit(a) : V3{ 1, 0, 0 }); lua_pushnumber(L, atan2f(s, t)); return 2; }
  wrongMember(L, "CFrame", k);
}
static int cfMul(lua_State *L) { CF a = toCFrame(L, 1); if (lua_isvector(L, 2)) push(L, toWorld(a, toVector3(L, 2))); else pushCFrame(L, a * toCFrame(L, 2)); return 1; }
static int cfAdd(lua_State *L) { CF a = toCFrame(L, 1); a.p += toVector3(L, 2); pushCFrame(L, a); return 1; }
static int cfSub(lua_State *L) { CF a = toCFrame(L, 1); a.p = a.p - toVector3(L, 2); pushCFrame(L, a); return 1; }
static int cfEq(lua_State *L) { lua_pushboolean(L, !memcmp(check(L, 1, CFRAME, "CFrame"), check(L, 2, CFRAME, "CFrame"), sizeof(CF))); return 1; }
static int cfText(lua_State *L) { CF c = toCFrame(L, 1); char s[200]; int n = snprintf(s, sizeof s, "%g, %g, %g", c.p.x, c.p.y, c.p.z); for (float r : c.r) n += snprintf(s + n, sizeof s - n, ", %g", r); lua_pushstring(L, s); return 1; }

void bindObjects(lua_State *L) {
  lua_callbacks(L)->useratom = nameNumber;
  lua_newtable(L); lua_newtable(L); lua_pushstring(L, "v"); lua_setfield(L, -2, "__mode"); lua_setmetatable(L, -2); lua_rawseti(L, LUA_REGISTRYINDEX, HANDLES);
  lua_newtable(L); lua_rawseti(L, LUA_REGISTRYINDEX, ITEMS);
#define META(tag, name, ...) { static const Function M[] = { __VA_ARGS__, { nullptr, nullptr } }; newType(L, tag, name, M); }
  META(OBJECT, "Instance", { "__index", objectIndex }, { "__newindex", objectNewIndex }, { "__namecall", objectCall }, { "__tostring", objectText })
  META(SIGNAL, "RBXScriptSignal", { "__namecall", signalCall }, { "__tostring", signalText })
  META(CONNECTION, "RBXScriptConnection", { "__namecall", connectionCall }, { "__index", connectionIndex })
  META(ENUMS_, "Enums", { "__index", enumsIndex })
  META(ENUM_TYPE, "Enum", { "__index", enumIndex }, { "__namecall", enumCall }, { "__tostring", enumText }, { "__eq", enumEq })
  META(ENUM_ITEM, "EnumItem", { "__index", itemIndex }, { "__tostring", itemText })
  META(VECTOR2, "Vector2", { "__index", v2Index }, { "__namecall", v2Call }, { "__add", v2Add }, { "__sub", v2Sub }, { "__mul", v2Mul }, { "__div", v2Div }, { "__unm", v2Neg }, { "__eq", v2Eq }, { "__tostring", v2Text })
  META(CFRAME, "CFrame", { "__index", cfIndex }, { "__namecall", cfCall }, { "__mul", cfMul }, { "__add", cfAdd }, { "__sub", cfSub }, { "__eq", cfEq }, { "__tostring", cfText })
  META(BRICK_COLOR, "BrickColor", { "__index", brickIndex }, { "__eq", brickEq }, { "__tostring", brickText })
  lua_setuserdatadtor(L, OBJECT, objectGone); lua_setuserdatadtor(L, SIGNAL, signalGone); lua_setuserdatadtor(L, CONNECTION, connectionGone);
  // Vector3 is a type of Luau itself, so its metatable is set on a value
  lua_pushvector(L, 0, 0, 0); lua_newtable(L);
  static const Function V[] = { { "__index", v3Index }, { "__namecall", v3Call }, { "__tostring", v3Text } };
  for (auto &f : V) { lua_pushcfunction(L, f.f, f.name); lua_setfield(L, -2, f.name); }
  lua_pushstring(L, "Vector3"); lua_setfield(L, -2, "__type"); lua_setreadonly(L, -1, true); lua_setmetatable(L, -2); lua_pop(L, 1);

  static const luaL_Reg INSTANCE[] = { { "new", instanceNew }, { nullptr, nullptr } }, VEC3[] = { { "new", v3New }, { "FromNormalId", v3Normal }, { nullptr, nullptr } }, VEC2[] = { { "new", v2New }, { nullptr, nullptr } },
    CFRAMES[] = { { "new", cfNew }, { "Angles", cfAngles }, { "fromEulerAnglesXYZ", cfAngles }, { "fromEulerAnglesYXZ", cfOrientation }, { "fromOrientation", cfOrientation }, { "fromAxisAngle", cfAxis }, { "lookAt", cfLookAt }, { "lookAlong", cfLookAlong }, { "fromMatrix", cfMatrix }, { nullptr, nullptr } };
  static const luaL_Reg BRICKS[] = { { "new", brickNew }, { "New", brickNew }, { "palette", brickPalette }, { "random", brickRandom }, { "Random", brickRandom }, { nullptr, nullptr } };
  luaL_register(L, "BrickColor", BRICKS);
  static const char *const SHORT[][2] = { { "White", "White" }, { "Gray", "Medium stone grey" }, { "DarkGray", "Dark stone grey" }, { "Black", "Black" }, { "Red", "Bright red" }, { "Yellow", "Bright yellow" }, { "Green", "Dark green" }, { "Blue", "Bright blue" } };
  for (auto &s : SHORT) { lua_pushstring(L, s[1]); lua_pushcclosure(L, brickNamed, s[0], 1); lua_setfield(L, -2, s[0]); }
  luaL_register(L, "Instance", INSTANCE); luaL_register(L, "Vector2", VEC2);
  pushVector2(L, 0, 0); lua_setfield(L, -2, "zero"); pushVector2(L, 1, 1); lua_setfield(L, -2, "one"); pushVector2(L, 1, 0); lua_setfield(L, -2, "xAxis"); pushVector2(L, 0, 1); lua_setfield(L, -2, "yAxis");
  luaL_register(L, "Vector3", VEC3);
  struct { const char *n; V3 v; } const C[] = { { "zero", { 0, 0, 0 } }, { "one", { 1, 1, 1 } }, { "xAxis", { 1, 0, 0 } }, { "yAxis", { 0, 1, 0 } }, { "zAxis", { 0, 0, 1 } } };
  for (auto &c : C) { push(L, c.v); lua_setfield(L, -2, c.n); }
  luaL_register(L, "CFrame", CFRAMES); pushCFrame(L, IDENTITY); lua_setfield(L, -2, "identity");
  lua_newuserdatataggedwithmetatable(L, 4, ENUMS_); lua_setglobal(L, "Enum");
  lua_settop(L, 0);
}

}
