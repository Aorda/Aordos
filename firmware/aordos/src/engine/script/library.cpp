// What scripts can call: methods of objects, services, task, and the smaller types.
#include <Luau.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../../core/types.h"
#include "../../hw/hw.h"
#include "../objects/tools.h"
#include "../render/render.h"
#include "scripts.h"

namespace engine {
using namespace types;
const Member *propertyNamed(const Class &c, const char *name);
void pushPropertySignal(lua_State *L, Object *o, const Member *m);
void makeRoom(lua_State *L);

static World &worldOf(lua_State *L) { return Scripts::of(L).world; }
static void push(lua_State *L, V3 v) { lua_pushvector(L, v.x, v.y, v.z); }
#define METHOD(n) static int n(lua_State *L)

// ==== Instance ====
static const Class &classArg(lua_State *L, int i) { const Class *c = classNamed(luaL_checkstring(L, i)); static const Class NONE = { "", nullptr, 0, nullptr, 0, nullptr, -1, -1 }; return c ? *c : NONE; }
METHOD(findFirstChild) { pushObject(L, toObject(L, 1)->findChild(luaL_checkstring(L, 2), lua_toboolean(L, 3))); return 1; }
METHOD(findOfClass) { pushObject(L, toObject(L, 1)->findClass(classArg(L, 2), true)); return 1; }
METHOD(findWhichIsA) { pushObject(L, toObject(L, 1)->findClass(classArg(L, 2), false, lua_toboolean(L, 3))); return 1; }
METHOD(findAncestor) { const char *n = luaL_checkstring(L, 2); Object *o = toObject(L, 1)->parent; while (o && strcmp(o->name(), n)) o = o->parent; pushObject(L, o); return 1; }
METHOD(findAncestorOfClass) { const Class &c = classArg(L, 2); Object *o = toObject(L, 1)->parent; while (o && &o->cls != &c) o = o->parent; pushObject(L, o); return 1; }
METHOD(findAncestorWhichIsA) { const Class &c = classArg(L, 2); Object *o = toObject(L, 1)->parent; while (o && !isA(o->cls, c)) o = o->parent; pushObject(L, o); return 1; }
// The thread that runs now waits until somebody wakes it
static int rest(lua_State *L, const Scripts::Sleeper &z) { if (!Scripts::of(L).sleep(z)) luaL_error(L, "There is not enough memory to wait"); lua_settop(L, 0); return lua_yield(L, 0); }
METHOD(waitForChild) {
  Object *o = toObject(L, 1); size_t n; const char *name = luaL_checklstring(L, 2, &n);
  if (Object *c = o->findChild(name)) { pushObject(L, c); return 1; }
  if (!lua_isyieldable(L)) luaL_error(L, "WaitForChild cannot wait here");
  Scripts &s = Scripts::of(L); Scripts::Sleeper z = {};
  z.thread = L; z.due = s.now + luaL_optnumber(L, 3, 1e9); z.child = World::link(o);
  lua_pushthread(L); z.ref = lua_ref(L, -1); lua_pop(L, 1);   // before the name, because Luau may stop here for lack of memory
  z.name = make<Text>();
  if (!z.name || !z.name->set(name, n)) { drop(z.name); lua_unref(L, z.ref); luaL_error(L, "There is not enough memory"); }
  return rest(L, z);
}
// For a list of n objects. Scripts of old levels ask for all parts again and again, and each time leave a table and its
// handles behind. Luau cleans up only bit by bit while memory is taken, so it also has to do as much as the lists take
static void newList(lua_State *L, int n) {
  int &owed = Scripts::of(L).owed; owed += 40 + n * 100;
  if (owed >= 1024) { lua_gc(L, LUA_GCSTEP, owed / 1024); owed %= 1024; }
  lua_createtable(L, n, 0);
}
METHOD(getChildren) { Object *o = toObject(L, 1); newList(L, o->children.count); for (int i = 0; i < o->children.count; i++) { pushObject(L, o->children[i]); lua_rawseti(L, -2, i + 1); } return 1; }
static void descendants(lua_State *L, Object *o, int &n) { luaL_checkstack(L, 4, "too deep"); for (int i = 0; i < o->children.count; i++) { pushObject(L, o->children[i]); lua_rawseti(L, -2, ++n); descendants(L, o->children[i], n); } }
static int countBelow(const Object &o) { int n = o.children.count; for (int i = 0; i < o.children.count; i++) n += countBelow(*o.children[i]); return n; }
METHOD(getDescendants) { Object *o = toObject(L, 1); int n = 0; newList(L, countBelow(*o)); descendants(L, o, n); return 1; }
METHOD(isAMethod) { lua_pushboolean(L, isA(toObject(L, 1)->cls, classArg(L, 2))); return 1; }
METHOD(isDescendantOf) { Object *a = lua_isnoneornil(L, 2) ? nullptr : toObject(L, 2), *o = toObject(L, 1); lua_pushboolean(L, a ? o->isUnder(a) : true); return 1; }
METHOD(isAncestorOf) { lua_pushboolean(L, toObject(L, 2)->isUnder(toObject(L, 1))); return 1; }
METHOD(getFullName) { char s[200]; toObject(L, 1)->path(s, sizeof s); lua_pushstring(L, s); return 1; }
METHOD(destroy) { toObject(L, 1)->destroy(); return 0; }
METHOD(cloneObject) {
  Object *o = toObject(L, 1), *c = nullptr;
  if (o->canBeCopied()) { c = o->clone(); if (!c) { makeRoom(L); c = o->clone(); } if (!c) luaL_error(L, "There is not enough memory for a copy of %s", o->name()); worldOf(L).passOn(c); }
  pushObject(L, c); return 1;
}
METHOD(clearAll) { toObject(L, 1)->clearChildren(); return 0; }
METHOD(propertySignal) {
  Object *o = toObject(L, 1); const char *n = luaL_checkstring(L, 2); const Member *m = propertyNamed(o->cls, n);
  if (!m) luaL_error(L, "%s is not a valid property name.", n);
  pushPropertySignal(L, o, m);
  return 1;
}
METHOD(setAttribute) {
  Object *o = toObject(L, 1); const char *n = luaL_checkstring(L, 2); Value v;
  static const Type TRY[] = { Type::VECTOR3, Type::VECTOR2, Type::CFRAME, Type::COLOR };
  int t = lua_type(L, 3); bool ok = t == LUA_TNIL || t == LUA_TNONE;
  if (t == LUA_TNUMBER) ok = readValue(L, 3, Type::NUMBER, 0, v); else if (t == LUA_TSTRING) ok = readValue(L, 3, Type::TEXT, 0, v); else if (t == LUA_TBOOLEAN) ok = readValue(L, 3, Type::BOOL, 0, v);
  else if (!ok) for (Type k : TRY) if (readValue(L, 3, k, 0, v)) { ok = true; break; }
  if (!ok) luaL_error(L, "%s is not a supported attribute type", luaL_typename(L, 3));
  if (t == LUA_TNIL || t == LUA_TNONE) v = Value();
  if (!o->setAttribute(n, v)) luaL_error(L, "There is not enough memory");
  return 0;
}
METHOD(getAttribute) {
  Object *o = toObject(L, 1); const char *n = luaL_checkstring(L, 2);
  for (int i = 0; i < o->attributes.count; i++) if (!strcmp(o->attributes[i]->name.get(), n)) { pushValue(L, o->getAttribute(*o->attributes[i])); return 1; }
  lua_pushnil(L); return 1;
}
METHOD(getAttributes) { Object *o = toObject(L, 1); lua_newtable(L); for (int i = 0; i < o->attributes.count; i++) { pushValue(L, o->getAttribute(*o->attributes[i])); lua_setfield(L, -2, o->attributes[i]->name.get()); } return 1; }

// ==== DataModel, parts and models ====
METHOD(getService) {
  const char *n = luaL_checkstring(L, 2); Object *s = worldOf(L).service(n);
  if (!s) luaL_error(L, classNamed(n) ? "'%s' is not a service" : "Aordos does not support the service '%s'", n);
  pushObject(L, s); return 1;
}
METHOD(findService) { pushObject(L, worldOf(L).service(luaL_checkstring(L, 2))); return 1; }
METHOD(getPivot) { Object *o = toObject(L, 1); pushCFrame(L, isA(o->cls, BasePartClass) ? ((BasePart *)o)->where() : ((Model *)o)->pivot()); return 1; }
static void turnTo(lua_State *L, const CF &c) { if (!((Model *)toObject(L, 1))->pivotTo(c)) luaL_error(L, "There is not enough memory to move %s", toObject(L, 1)->name()); }
METHOD(pivotTo) { Object *o = toObject(L, 1); CF c = toCFrame(L, 2); if (isA(o->cls, BasePartClass)) ((BasePart *)o)->place(c); else turnTo(L, c); return 0; }
METHOD(moveTo) { Model *m = (Model *)toObject(L, 1); CF c = m->pivot(); c.p = toVector3(L, 2); turnTo(L, c); return 0; }
METHOD(translateBy) { Model *m = (Model *)toObject(L, 1); CF c = m->pivot(); c.p += toVector3(L, 2); turnTo(L, c); return 0; }
METHOD(getBounds) { CF c = IDENTITY; V3 s = {}; ((Model *)toObject(L, 1))->bounds(c, s); pushCFrame(L, c); push(L, s); return 2; }
METHOD(getExtents) { CF c; V3 s = {}; ((Model *)toObject(L, 1))->bounds(c, s); push(L, s); return 1; }
METHOD(getMass) { V3 s = ((BasePart *)toObject(L, 1))->size; lua_pushnumber(L, s.x * s.y * s.z * 0.7f); return 1; }
static void pushBodies(lua_State *L, World &w, const int *ids, int n, int skip) { lua_newtable(L); int k = 0; for (int i = 0; i < n; i++) if (ids[i] != skip) { pushObject(L, (Object *)w.scene[ids[i]].owner); lua_rawseti(L, -2, ++k); } }
METHOD(getTouching) {
  BasePart *p = (BasePart *)toObject(L, 1); World &w = worldOf(L); int ids[64], n = 0;
  if (p->body >= 0) { n = w.physics.inBox(p->where(), p->size * 0.5f, ids, 64); int k = 0; for (int i = 0; i < n; i++) if (ids[i] != p->body && w.physics.overlap(p->body, ids[i], 0)) ids[k++] = ids[i]; n = k; }
  pushBodies(L, w, ids, n, p->body); return 1;
}

METHOD(applyImpulse) { BasePart *p = (BasePart *)toObject(L, 1); V3 j = toVector3(L, 2); World &w = worldOf(L); w.findJoints(); if (p->body >= 0) if (Mover *m = w.scene[p->body].mover) w.physics.push(p->body, j, toWorld(w.scene[m->body].cf, m->middle)); return 0; }
METHOD(applyImpulseAt) { BasePart *p = (BasePart *)toObject(L, 1); V3 j = toVector3(L, 2), at = toVector3(L, 3); World &w = worldOf(L); w.findJoints(); if (p->body >= 0) w.physics.push(p->body, j, at); return 0; }
METHOD(setMinutes) { Lighting *l = (Lighting *)toClass(L, 1, LightingClass); double m = fmod(luaL_checknumber(L, 2), 1440); l->clock = (float)((m < 0 ? m + 1440 : m) / 60); l->apply(); return 0; }
METHOD(getMinutes) { lua_pushnumber(L, ((Lighting *)toClass(L, 1, LightingClass))->clock * 60); return 1; }
METHOD(takeAway) { if (const char *why = toObject(L, 1)->setParent(nullptr)) luaL_error(L, "%s", why); return 0; }   // unlike Destroy it can come back
METHOD(makeJoints) { if (!worldOf(L).joinSurfaces(*toObject(L, 1))) luaL_error(L, "There is not enough memory to join all parts"); return 0; }
METHOD(getMouse) { World &w = worldOf(L); pushObject(L, w.find(((Player *)toClass(L, 1, PlayerClass))->mouse)); return 1; }
METHOD(activate) { Tool *t = (Tool *)toClass(L, 1, ToolClass); if (t->enabled) { t->fire(TOOL_MEMBERS[TO_Activated]); t->fire(TOOL_MEMBERS[TO_Deactivated]); } return 0; }
METHOD(equipTool) {   // only the player's own character has a hand for it
  World &w = worldOf(L); toObject(L, 1); Object *t = toObject(L, 2); Player *p = (Player *)w.find(w.players->local);
  if (&t->cls != &ToolClass && &t->cls != &HopperBinClass) luaL_error(L, "%s is not a Tool", t->name());
  if (p) w.players->equip(*p, t);
  return 0;
}
METHOD(unequipTools) { World &w = worldOf(L); if (Player *p = (Player *)w.find(w.players->local)) w.players->equip(*p, nullptr); return 0; }
METHOD(breakAll) { breakJoints(*toObject(L, 1)); return 0; }

// ==== Rays ====
struct RayParams { Link list[32]; int count; int type; bool respect; };
struct RayResult { Object *part; V3 at, normal; float distance; };
METHOD(paramsNew) { RayParams &p = *(RayParams *)lua_newuserdatataggedwithmetatable(L, sizeof(RayParams), RAYCAST_PARAMS); memset(&p, 0, sizeof p); return 1; }
METHOD(paramsSet) {
  RayParams &p = *(RayParams *)check(L, 1, RAYCAST_PARAMS, "RaycastParams"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "FilterType")) p.type = toItem(L, 3, E_RaycastFilterType)->value;
  else if (!strcmp(k, "RespectCanCollide")) p.respect = lua_toboolean(L, 3);
  else if (!strcmp(k, "IgnoreWater") || !strcmp(k, "CollisionGroup") || !strcmp(k, "BruteForceAllSlow")) {}
  else if (!strcmp(k, "FilterDescendantsInstances")) {
    luaL_checktype(L, 3, LUA_TTABLE); int n = lua_objlen(L, 3);
    if (n > 32) luaL_error(L, "Aordos allows up to 32 objects in FilterDescendantsInstances");
    for (int i = 0; i < n; i++) { lua_rawgeti(L, 3, i + 1); p.list[i] = World::link(toObject(L, -1)); lua_pop(L, 1); }
    p.count = n;
  } else wrongMember(L, "RaycastParams", k);
  return 0;
}
METHOD(paramsGet) {
  RayParams &p = *(RayParams *)check(L, 1, RAYCAST_PARAMS, "RaycastParams"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "FilterType")) pushItem(L, findItem(ENUMS[E_RaycastFilterType], p.type));
  else if (!strcmp(k, "RespectCanCollide")) lua_pushboolean(L, p.respect);
  else if (!strcmp(k, "FilterDescendantsInstances")) { lua_newtable(L); for (int i = 0; i < p.count; i++) { pushObject(L, worldOf(L).find(p.list[i])); lua_rawseti(L, -2, i + 1); } }
  else wrongMember(L, "RaycastParams", k);
  return 1;
}
METHOD(resultGet) {
  RayResult &r = *(RayResult *)check(L, 1, RAYCAST_RESULT, "RaycastResult"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Instance")) pushObject(L, r.part); else if (!strcmp(k, "Position")) push(L, r.at); else if (!strcmp(k, "Normal")) push(L, r.normal); else if (!strcmp(k, "Distance")) lua_pushnumber(L, r.distance);
  else if (!strcmp(k, "Material")) pushItem(L, findItem(ENUMS[E_Material], ((BasePart *)r.part)->material)); else wrongMember(L, "RaycastResult", k);
  return 1;
}
static void resultGone(lua_State *, void *p) { ((RayResult *)p)->part->releaseLater(); }
struct Filter { World *w; const RayParams *p; };
static bool passes(int body, void *data) {
  Filter &f = *(Filter *)data; Body &b = f.w->scene[body];
  if (!f.p) return true;
  if (f.p->respect && !b.solid) return false;
  bool in = false; Object *o = (Object *)b.owner;
  for (int i = 0; i < f.p->count && !in; i++) { Object *a = f.w->find(f.p->list[i]); in = a && (a == o || o->isUnder(a)); }
  return in == (f.p->type == 1);
}
METHOD(raycast) {
  World &w = worldOf(L); V3 from = toVector3(L, 2), dir = toVector3(L, 3); Filter f = { &w, lua_isnoneornil(L, 4) ? nullptr : (RayParams *)check(L, 4, RAYCAST_PARAMS, "RaycastParams") }; Hit h;
  if (!w.physics.raycast(from, dir, h, passes, &f)) { lua_pushnil(L); return 1; }
  Object *o = (Object *)w.scene[h.body].owner;
  *(RayResult *)lua_newuserdatataggedwithmetatable(L, sizeof(RayResult), RAYCAST_RESULT) = { o, h.point, h.normal, h.distance }; o->hold();
  return 1;
}
METHOD(boxQuery) { World &w = worldOf(L); int ids[64], n = w.physics.inBox(toCFrame(L, 2), toVector3(L, 3) * 0.5f, ids, 64); pushBodies(L, w, ids, n, -1); return 1; }

// ==== Humanoid, players, camera ====
METHOD(takeDamage) { Humanoid *h = (Humanoid *)toObject(L, 1); if (h->parent && h->parent->findClass(ForceFieldClass)) return 0; h->setHealth(h->health - (float)luaL_checknumber(L, 2)); return 0; }
METHOD(humanMove) { Humanoid *h = (Humanoid *)toObject(L, 1); V3 d = toVector3(L, 2); d.y = 0; float l = length(d); h->moveDirection = l > 1 ? d * (1 / l) : d; h->hasGoal = false; return 0; }
METHOD(humanMoveTo) { Humanoid *h = (Humanoid *)toObject(L, 1); h->goal = toVector3(L, 2); h->hasGoal = true; h->goalTime = 0; return 0; }
METHOD(getState) { pushItem(L, findItem(ENUMS[E_HumanoidStateType], ((Humanoid *)toObject(L, 1))->state)); return 1; }
METHOD(changeState) { Humanoid *h = (Humanoid *)toObject(L, 1); int s = toItem(L, 2, E_HumanoidStateType)->value; if (s == 3) h->jump = true; else if (s == 15) h->setHealth(0); else luaL_error(L, "Aordos can only change the state to Jumping or Dead"); return 0; }
METHOD(getPlayers) { return getChildren(L); }
METHOD(playerFrom) { World &w = worldOf(L); Object *c = lua_isnoneornil(L, 2) ? nullptr : toObject(L, 2); for (int i = 0; c && i < w.players->children.count; i++) { Object *p = w.players->children[i]; if (&p->cls == &PlayerClass && w.find(((Player *)p)->character) == c) { pushObject(L, p); return 1; } } lua_pushnil(L); return 1; }
METHOD(loadCharacter) { worldOf(L).players->spawn(*(Player *)toObject(L, 1)); return 0; }
METHOD(worldToScreen) { Camera *c = (Camera *)toObject(L, 1); View v; v.cf = c->cf; v.fov = c->fov; float x = 0, y = 0, d = 0; bool in = render::project(v, toVector3(L, 2), x, y, d) && x >= 0 && y >= 0 && x < hw::W && y < hw::H; lua_pushvector(L, x, y, d); lua_pushboolean(L, in); return 2; }

// ==== Services ====
METHOD(yes) { lua_pushboolean(L, true); return 1; }
METHOD(no) { lua_pushboolean(L, false); return 1; }
METHOD(bindRender) {
  Scripts &s = Scripts::of(L); size_t n; const char *name = luaL_checklstring(L, 2, &n); int priority = luaL_checkinteger(L, 3); luaL_checktype(L, 4, LUA_TFUNCTION);
  const int ref = lua_ref(L, 4); Scripts::Render *r = make<Scripts::Render>();
  if (!r || !r->name.set(name, n) || !s.renders.add(r)) { drop(r); lua_unref(L, ref); luaL_error(L, "There is not enough memory"); }
  r->priority = priority; r->function = ref;
  for (int i = s.renders.count - 1; i > 0 && s.renders[i - 1]->priority > s.renders[i]->priority; i--) { auto t = s.renders[i]; s.renders[i] = s.renders[i - 1]; s.renders[i - 1] = t; }
  return 0;
}
METHOD(unbindRender) { Scripts &s = Scripts::of(L); const char *n = luaL_checkstring(L, 2); for (int i = s.renders.count - 1; i >= 0; i--) if (!strcmp(s.renders[i]->name.get(), n)) { lua_unref(L, s.renders[i]->function); drop(s.renders[i]); s.renders.removeAt(i); } return 0; }
METHOD(isKeyDown) { lua_pushboolean(L, Scripts::of(L).isDown(toItem(L, 2, E_KeyCode)->value)); return 1; }
struct TweenSettings { float time, delay; int style, direction, repeats; bool reverses; };
METHOD(tweenInfoNew) {
  TweenSettings t = { (float)luaL_optnumber(L, 1, 1), (float)luaL_optnumber(L, 6, 0), lua_isnoneornil(L, 2) ? 3 : toItem(L, 2, E_EasingStyle)->value, lua_isnoneornil(L, 3) ? 1 : toItem(L, 3, E_EasingDirection)->value, luaL_optinteger(L, 4, 0), (bool)lua_toboolean(L, 5) };
  *(TweenSettings *)lua_newuserdatataggedwithmetatable(L, sizeof t, TWEEN_INFO) = t; return 1;
}
METHOD(tweenInfoGet) {
  TweenSettings &t = *(TweenSettings *)check(L, 1, TWEEN_INFO, "TweenInfo"); const char *k = luaL_checkstring(L, 2);
  if (!strcmp(k, "Time")) lua_pushnumber(L, t.time); else if (!strcmp(k, "DelayTime")) lua_pushnumber(L, t.delay); else if (!strcmp(k, "RepeatCount")) lua_pushinteger(L, t.repeats); else if (!strcmp(k, "Reverses")) lua_pushboolean(L, t.reverses);
  else if (!strcmp(k, "EasingStyle")) pushItem(L, findItem(ENUMS[E_EasingStyle], t.style)); else if (!strcmp(k, "EasingDirection")) pushItem(L, findItem(ENUMS[E_EasingDirection], t.direction)); else wrongMember(L, "TweenInfo", k);
  return 1;
}
METHOD(tweenCreate) {
  Object *o = toObject(L, 2); TweenSettings &s = *(TweenSettings *)check(L, 3, TWEEN_INFO, "TweenInfo"); luaL_checktype(L, 4, LUA_TTABLE);
  Tween *t = (Tween *)worldOf(L).create(TweenClass);
  if (!t) luaL_error(L, "There is not enough memory");
  t->hold(); worldOf(L).passOn(t); pushObject(L, t);   // owned by Luau from here on, so an error below loses nothing
  t->target = World::link(o); t->length = s.time; t->delay = s.delay; t->style = s.style; t->direction = s.direction; t->repeats = s.repeats; t->reverses = s.reverses;
  for (lua_pushnil(L); lua_next(L, 4); lua_pop(L, 1)) {
    if (lua_type(L, -2) != LUA_TSTRING) luaL_error(L, "TweenService: property names must be text");
    const char *n = lua_tostring(L, -2); const Member *m = propertyNamed(o->cls, n);
    if (!m) luaL_error(L, "TweenService:Create no property named '%s' for object '%s'", n, o->name());
    Value v;
    if (m->type == Type::TEXT || m->type == Type::OBJECT || m->type == Type::ENUM || m->flags & Member::READ_ONLY || !readValue(L, -1, m->type, m->enumId, v)) luaL_error(L, "TweenService:Create property named '%s' cannot be tweened to this value", n);
    if (!t->tracks.add({ m, Value(), v })) luaL_error(L, "There is not enough memory");
  }
  return 1;
}
METHOD(tweenPlay) {
  Scripts &s = Scripts::of(L); Tween *t = (Tween *)toObject(L, 1);
  for (int i = 0; i < s.tweens.count; i++) if (s.tweens[i] != t && s.tweens[i]->state == 2 && s.tweens[i]->target.id == t->target.id)   // a newer tween of the same property takes over
    for (int a = 0; a < t->tracks.count; a++) for (int b = 0; b < s.tweens[i]->tracks.count; b++) if (t->tracks[a].property == s.tweens[i]->tracks[b].property) { s.tweens[i]->stop(true); break; }
  t->play();
  if (s.tweens.find(t) < 0) { if (!s.tweens.add(t)) luaL_error(L, "There is not enough memory"); t->hold(); }
  return 0;
}
METHOD(tweenPause) { ((Tween *)toObject(L, 1))->stop(false); return 0; }
METHOD(tweenCancel) { ((Tween *)toObject(L, 1))->stop(true); return 0; }
METHOD(tweenValue) { lua_pushnumber(L, ease(toItem(L, 3, E_EasingStyle)->value, toItem(L, 4, E_EasingDirection)->value, (float)luaL_checknumber(L, 2))); return 1; }
static int destroyLater(lua_State *L) { destroy(L); return 0; }
METHOD(debrisAdd) {
  toObject(L, 2); double life = luaL_optnumber(L, 3, 10); Scripts &s = Scripts::of(L);
  Scripts::Sleeper z = {}; z.thread = s.thread(L, z.ref); lua_pushcfunction(z.thread, destroyLater, "Debris"); lua_xpush(L, z.thread, 2); z.args = 1; z.due = s.now + life;
  if (!s.sleep(z)) luaL_error(L, "There is not enough memory"); return 0;
}
METHOD(fireEvent) { Object *o = toObject(L, 1); Scripts::of(L).fireFromStack(*o, BINDABLE_MEMBERS[0], L, 2, lua_gettop(L) - 1); return 0; }
METHOD(fireServer) { Object *o = toObject(L, 1); Scripts &s = Scripts::of(L); pushObject(L, s.world.find(s.world.players->local)); lua_insert(L, 2); s.fireFromStack(*o, REMOTE_MEMBERS[0], L, 2, lua_gettop(L) - 1); return 0; }
METHOD(fireClient) { Object *o = toObject(L, 1); Scripts::of(L).fireFromStack(*o, REMOTE_MEMBERS[1], L, 3, lua_gettop(L) - 2); return 0; }
METHOD(fireAll) { Object *o = toObject(L, 1); Scripts::of(L).fireFromStack(*o, REMOTE_MEMBERS[1], L, 2, lua_gettop(L) - 1); return 0; }

extern Class TweenServiceClass, DebrisClass;
// Ray.new(from, direction) and Workspace:FindPartOnRay(ray, ignore), from before Raycast
// Sizes and positions of 2D things. Nothing shows them yet, but scripts work with them
static void pushUdim(lua_State *L, double scale, double offset) { lua_createtable(L, 0, 2); lua_pushnumber(L, scale); lua_setfield(L, -2, "Scale"); lua_pushnumber(L, offset); lua_setfield(L, -2, "Offset"); }
METHOD(udimNew) { pushUdim(L, luaL_optnumber(L, 1, 0), luaL_optnumber(L, 2, 0)); return 1; }
METHOD(udim2New) { const double n[4] = { luaL_optnumber(L, 1, 0), luaL_optnumber(L, 2, 0), luaL_optnumber(L, 3, 0), luaL_optnumber(L, 4, 0) }; lua_createtable(L, 0, 2); pushUdim(L, n[0], n[1]); lua_setfield(L, -2, "X"); pushUdim(L, n[2], n[3]); lua_setfield(L, -2, "Y"); return 1; }
METHOD(rayNew) { V3 a = toVector3(L, 1), d = toVector3(L, 2); lua_createtable(L, 0, 2); push(L, a); lua_setfield(L, -2, "Origin"); push(L, d); lua_setfield(L, -2, "Direction"); return 1; }
METHOD(oldRay) {
  World &w = worldOf(L); luaL_checktype(L, 2, LUA_TTABLE); lua_settop(L, 3);
  lua_getfield(L, 2, "Origin"); V3 from = toVector3(L, -1); lua_getfield(L, 2, "Direction"); V3 way = toVector3(L, -1);
  RayParams p = {}; if (!lua_isnoneornil(L, 3)) { p.list[0] = World::link(toObject(L, 3)); p.count = 1; }
  Filter f = { &w, &p }; Hit h;
  if (!w.physics.raycast(from, way, h, passes, &f)) { lua_pushnil(L); push(L, from + way); return 2; }
  pushObject(L, (Object *)w.scene[h.body].owner); push(L, h.point); push(L, h.normal); return 3;
}
// The methods. A name with a small first letter is only needed here where it is not simply the old form of a newer one
const Method METHODS[] = {
  { &ObjectClass, "FindFirstChild", findFirstChild }, { &ObjectClass, "FindFirstChildOfClass", findOfClass }, { &ObjectClass, "FindFirstChildWhichIsA", findWhichIsA }, { &ObjectClass, "FindFirstAncestor", findAncestor }, { &ObjectClass, "FindFirstAncestorOfClass", findAncestorOfClass }, { &ObjectClass, "FindFirstAncestorWhichIsA", findAncestorWhichIsA },
  { &ObjectClass, "WaitForChild", waitForChild }, { &ObjectClass, "GetChildren", getChildren }, { &ObjectClass, "children", getChildren }, { &ObjectClass, "GetDescendants", getDescendants }, { &ObjectClass, "IsA", isAMethod }, { &ObjectClass, "IsDescendantOf", isDescendantOf }, { &ObjectClass, "IsAncestorOf", isAncestorOf },
  { &ObjectClass, "GetFullName", getFullName }, { &ObjectClass, "Destroy", destroy }, { &ObjectClass, "Remove", takeAway }, { &ObjectClass, "Clone", cloneObject }, { &ObjectClass, "ClearAllChildren", clearAll }, { &ObjectClass, "GetPropertyChangedSignal", propertySignal },
  { &ObjectClass, "SetAttribute", setAttribute }, { &ObjectClass, "GetAttribute", getAttribute }, { &ObjectClass, "GetAttributes", getAttributes },
  { &DataModelClass, "GetService", getService }, { &DataModelClass, "service", getService }, { &DataModelClass, "FindService", findService },
  { &BasePartClass, "GetPivot", getPivot }, { &BasePartClass, "PivotTo", pivotTo }, { &BasePartClass, "GetMass", getMass }, { &BasePartClass, "GetTouchingParts", getTouching }, { &BasePartClass, "ApplyImpulse", applyImpulse }, { &BasePartClass, "ApplyImpulseAtPosition", applyImpulseAt }, { &BasePartClass, "BreakJoints", breakAll }, { &ModelClass, "BreakJoints", breakAll },
  { &ModelClass, "GetPivot", getPivot }, { &ModelClass, "PivotTo", pivotTo }, { &ModelClass, "SetPrimaryPartCFrame", pivotTo }, { &ModelClass, "GetPrimaryPartCFrame", getPivot }, { &ModelClass, "MoveTo", moveTo }, { &ModelClass, "TranslateBy", translateBy }, { &ModelClass, "GetBoundingBox", getBounds }, { &ModelClass, "GetExtentsSize", getExtents },
  { &WorkspaceClass, "Raycast", raycast }, { &WorkspaceClass, "GetPartBoundsInBox", boxQuery },
  { &HumanoidClass, "TakeDamage", takeDamage }, { &ToolClass, "Activate", activate }, { &LightingClass, "SetMinutesAfterMidnight", setMinutes }, { &LightingClass, "GetMinutesAfterMidnight", getMinutes }, { &HumanoidClass, "EquipTool", equipTool }, { &HumanoidClass, "UnequipTools", unequipTools }, { &PlayerClass, "GetMouse", getMouse }, { &PVInstanceClass, "MakeJoints", makeJoints },
  { &PlayersClass, "playerFromCharacter", playerFrom }, { &ModelClass, "move", translateBy }, { &WorkspaceClass, "FindPartOnRay", oldRay }, { &HumanoidClass, "Move", humanMove }, { &HumanoidClass, "MoveTo", humanMoveTo }, { &HumanoidClass, "GetState", getState }, { &HumanoidClass, "ChangeState", changeState },
  { &PlayersClass, "GetPlayers", getPlayers }, { &PlayersClass, "GetPlayerFromCharacter", playerFrom }, { &PlayerClass, "LoadCharacter", loadCharacter },
  { &CameraClass, "WorldToScreenPoint", worldToScreen }, { &CameraClass, "WorldToViewportPoint", worldToScreen },
  { &RunServiceClass, "IsClient", yes }, { &RunServiceClass, "IsServer", yes }, { &RunServiceClass, "IsRunning", yes }, { &RunServiceClass, "IsStudio", no }, { &RunServiceClass, "BindToRenderStep", bindRender }, { &RunServiceClass, "UnbindFromRenderStep", unbindRender },
  { &UserInputServiceClass, "IsKeyDown", isKeyDown },
  { &TweenServiceClass, "Create", tweenCreate }, { &TweenServiceClass, "GetValue", tweenValue }, { &TweenClass, "Play", tweenPlay }, { &TweenClass, "Pause", tweenPause }, { &TweenClass, "Cancel", tweenCancel },
  { &DebrisClass, "AddItem", debrisAdd }, { &BindableEventClass, "Fire", fireEvent }, { &RemoteEventClass, "FireServer", fireServer }, { &RemoteEventClass, "FireClient", fireClient }, { &RemoteEventClass, "FireAllClients", fireAll } };
const int METHOD_COUNT = COUNT(METHODS);

// ==== task ====
static lua_State *newThread(lua_State *L, int &ref) {   // from a function, or a thread that was made before
  if (lua_State *t = lua_tothread(L, 1)) { lua_pushvalue(L, 1); ref = lua_ref(L, -1); lua_pop(L, 1); return t; }
  luaL_checktype(L, 1, LUA_TFUNCTION);
  lua_State *t = Scripts::of(L).thread(L, ref); lua_xpush(L, t, 1);
  return t;
}
static int giveArgs(lua_State *L, lua_State *t, int first) { int n = lua_gettop(L) - first + 1; if (n < 0) n = 0; luaL_checkstack(L, 1, "too many"); lua_rawcheckstack(t, n + 1); for (int i = 0; i < n; i++) lua_xpush(L, t, first + i); return n; }
METHOD(taskSpawn) { int ref; lua_State *t = newThread(L, ref); int n = giveArgs(L, t, 2); lua_pushthread(t); lua_xmove(t, L, 1); Scripts::of(L).run(t, ref, n); return 1; }
METHOD(taskDefer) { int ref; lua_State *t = newThread(L, ref); int n = giveArgs(L, t, 2); lua_pushthread(t); lua_xmove(t, L, 1); Scripts::of(L).later(t, ref, n, nullptr); return 1; }
METHOD(taskDelay) {
  double wait = luaL_optnumber(L, 1, 0); lua_remove(L, 1); Scripts &s = Scripts::of(L); Scripts::Sleeper z = {};
  z.thread = newThread(L, z.ref); z.args = giveArgs(L, z.thread, 2); z.due = s.now + wait; z.since = s.now;
  lua_pushthread(z.thread); lua_xmove(z.thread, L, 1); if (!s.sleep(z)) luaL_error(L, "There is not enough memory");
  return 1;
}
static int waitFor(lua_State *L, double t) {
  if (!lua_isyieldable(L)) luaL_error(L, "task.wait cannot be used here");
  Scripts &s = Scripts::of(L); Scripts::Sleeper z = {}; z.thread = L; z.due = s.now + t; z.since = s.now; z.tellTime = true;
  lua_pushthread(L); z.ref = lua_ref(L, -1); lua_pop(L, 1);
  return rest(L, z);
}
METHOD(taskWait) { return waitFor(L, luaL_optnumber(L, 1, 0)); }
METHOD(oldWait) { return waitFor(L, fmax(luaL_optnumber(L, 1, 0), 0.03)); }
METHOD(taskCancel) { lua_State *t = lua_tothread(L, 1); if (!t) luaL_typeerror(L, 1, "thread"); Scripts::of(L).cancel(t); return 0; }
METHOD(nothing) { return 0; }

// ==== Random ====
struct Dice { uint64_t state; };
static uint32_t roll(Dice &d) { uint64_t o = d.state; d.state = o * 6364136223846793005ULL + 105; uint32_t x = (uint32_t)(((o >> 18) ^ o) >> 27), r = (uint32_t)(o >> 59); return x >> r | x << (-r & 31); }
METHOD(randomNew) { Dice &d = *(Dice *)lua_newuserdatataggedwithmetatable(L, sizeof(Dice), RANDOM); d.state = 0; roll(d); d.state += lua_isnoneornil(L, 1) ? Scripts::of(L).seed++ : (uint64_t)(int64_t)luaL_checknumber(L, 1); roll(d); return 1; }
METHOD(randomCall) {
  Dice &d = *(Dice *)check(L, 1, RANDOM, "Random"); const char *k = lua_namecallatom(L, nullptr);
  auto part = [&] { return ((uint64_t)roll(d) << 21 ^ roll(d) >> 11) * (1.0 / 9007199254740992.0); };
  if (!strcmp(k, "NextInteger")) { int a = luaL_checkinteger(L, 2), b = luaL_checkinteger(L, 3); if (a > b) luaL_error(L, "the first number must not be larger than the second"); lua_pushinteger(L, a + (int)((uint64_t)roll(d) * ((uint64_t)((int64_t)b - a) + 1) >> 32)); return 1; }
  if (!strcmp(k, "NextNumber")) { double a = luaL_optnumber(L, 2, 0), b = luaL_optnumber(L, 3, 1); lua_pushnumber(L, a + part() * (b - a)); return 1; }
  if (!strcmp(k, "NextUnitVector")) { float z = (float)part() * 2 - 1, a = (float)part() * 2 * (float)M_PI, r = sqrtf(1 - z * z); lua_pushvector(L, r * cosf(a), r * sinf(a), z); return 1; }
  if (!strcmp(k, "Shuffle")) { luaL_checktype(L, 2, LUA_TTABLE); for (int i = lua_objlen(L, 2); i > 1; i--) { int j = 1 + (int)((uint64_t)roll(d) * i >> 32); lua_rawgeti(L, 2, i); lua_rawgeti(L, 2, j); lua_rawseti(L, 2, i); lua_rawseti(L, 2, j); } return 0; }
  if (!strcmp(k, "Clone")) { Dice c = d; *(Dice *)lua_newuserdatataggedwithmetatable(L, sizeof(Dice), RANDOM) = c; return 1; }
  wrongMember(L, "Random", k);
}

// ==== Global functions ====
static int printAll(lua_State *L, bool warning) {
  char s[400]; size_t k = 0; s[0] = 0;
  for (int i = 1, n = lua_gettop(L); i <= n && k < sizeof s - 1; i++) { k += snprintf(s + k, sizeof s - k, "%s%s", i > 1 ? " " : "", luaL_tolstring(L, i, nullptr)); lua_pop(L, 1); }
  Scripts::of(L).say(s, warning); return 0;
}
METHOD(printText) { return printAll(L, false); }
METHOD(warnText) { return printAll(L, true); }
METHOD(clockTime) { lua_pushnumber(L, Scripts::of(L).now); return 1; }
METHOD(tick) { static double start = 0; if (start == 0 || fabs(hw::clock() - start - hw::seconds()) > 2) start = hw::clock() - hw::seconds(); lua_pushnumber(L, start + hw::seconds()); return 1; }
METHOD(require) { Object *m = toClass(L, 1, ModuleScriptClass); lua_settop(L, 1); return Scripts::of(L).require(L, *(BaseScript *)m); }

void bindLibrary(lua_State *L) {
#define META(tag, name, ...) { static const Function M[] = { __VA_ARGS__, { nullptr, nullptr } }; newType(L, tag, name, M); }
  META(RANDOM, "Random", { "__namecall", randomCall }) META(RAYCAST_PARAMS, "RaycastParams", { "__index", paramsGet }, { "__newindex", paramsSet }) META(RAYCAST_RESULT, "RaycastResult", { "__index", resultGet }) META(TWEEN_INFO, "TweenInfo", { "__index", tweenInfoGet })
  lua_setuserdatadtor(L, RAYCAST_RESULT, resultGone);
  static const luaL_Reg TASK[] = { { "spawn", taskSpawn }, { "defer", taskDefer }, { "delay", taskDelay }, { "wait", taskWait }, { "cancel", taskCancel }, { "synchronize", nothing }, { "desynchronize", nothing }, { nullptr, nullptr } },
    RAND[] = { { "new", randomNew }, { nullptr, nullptr } }, PARAMS[] = { { "new", paramsNew }, { nullptr, nullptr } }, TWEEN[] = { { "new", tweenInfoNew }, { nullptr, nullptr } }, RAY[] = { { "new", rayNew }, { nullptr, nullptr } }, UDIM[] = { { "new", udimNew }, { nullptr, nullptr } }, UDIM2[] = { { "new", udim2New }, { nullptr, nullptr } };
  luaL_register(L, "task", TASK); luaL_register(L, "Random", RAND); luaL_register(L, "RaycastParams", PARAMS); luaL_register(L, "TweenInfo", TWEEN); luaL_register(L, "Ray", RAY); luaL_register(L, "UDim", UDIM); luaL_register(L, "UDim2", UDIM2);
  struct { const char *n; int (*f)(lua_State *); } const G[] = { { "print", printText }, { "warn", warnText }, { "wait", oldWait }, { "Wait", oldWait }, { "spawn", taskDefer }, { "Spawn", taskDefer }, { "delay", taskDelay }, { "Delay", taskDelay }, { "time", clockTime }, { "elapsedTime", clockTime }, { "tick", tick }, { "require", require } };
  for (auto &g : G) { lua_pushcfunction(L, g.f, g.n); lua_setglobal(L, g.n); }
  lua_newtable(L); lua_setglobal(L, "_G"); lua_newtable(L); lua_setglobal(L, "shared");
  World &w = worldOf(L);
  pushObject(L, w.game); lua_pushvalue(L, -1); lua_setglobal(L, "game"); lua_setglobal(L, "Game");
  pushObject(L, w.workspace); lua_pushvalue(L, -1); lua_setglobal(L, "workspace"); lua_setglobal(L, "Workspace");
  lua_settop(L, 0);
}

}
