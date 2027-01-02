#include "stage_api.h"
#include <Luau.h>
#include <math.h>
#include "../engine/game.h"
#include "../engine/render/render.h"
#include "../engine/scene/shapes.h"
#include "../hw/hw.h"
#include "apps.h"
#include "keyboard.h"
#include "pictures.h"
#include "shell.h"
#include "types.h"

namespace stage_api {
using namespace engine;

// Everything on the stage belongs to a group. Groups lie inside other groups, and moving one moves all that is in it.
// Group 0 is the stage itself.
struct Group { int parent, first; CF own, world; float size, worldSize, reach; bool shown, seen, changed, inView; };   // first: its first part, or -1. reach: how far its parts go from its middle
struct Piece { int body, group, next; CF own; V3 size; };   // next: another part of the same group, or -1
struct Shaped { Mesh mesh; V3 *corners; Face *faces; Rgb *colors; uint16_t *beside; };

struct Stage {
  uint16_t *backdrop = nullptr; int behind = -1;   // a finished picture of one group, see stage.backdrop
  Scene scene; List<Group> groups; List<Piece> pieces; List<Shaped *> meshes; bool moved = true, turned = true;   // turned: the camera did; moved: some group has 'changed'
  ~Stage() {
    render::useBackdrop(nullptr); hw::slowFree(backdrop);
    for (int i = 0; i < meshes.count; i++) {
      Shaped &s = *meshes[i]; int c = s.mesh.cornerCount, f = s.mesh.faceCount;
      giveBack(s.corners, c * sizeof(V3)); giveBack(s.faces, f * sizeof(Face)); giveBack(s.colors, f * sizeof(Rgb)); giveBack(s.beside, f * 16); drop(&s);
    }
  }
};
static Stage *stage = nullptr;

void close() {
  if (!stage) return;
  drop(stage); stage = nullptr;
  render::setGray(0);
  render::endSharp();
  if (memoryUsed()) shell::log("the stage left %u bytes behind", (unsigned)memoryUsed());
}
static Stage &get(lua_State *L) {
  if (stage) return *stage;
  if (game::running()) luaL_error(L, "the stage cannot be used while a game is open");
  render::beginSharp();
  stage = make<Stage>();
  Group all = { -1, -1, IDENTITY, IDENTITY, 1, 1, 0, true, true, true, true };
  if (!stage || !stage->groups.add(all)) { if (stage) close(); else render::endSharp(); luaL_error(L, "there is not enough memory for the stage"); }
  return *stage;
}

static float num(lua_State *L, int i) { return (float)luaL_checknumber(L, i); }
static V3 vec(lua_State *L, int i) { const float *v = luaL_checkvector(L, i); return { v[0], v[1], v[2] }; }
static V3 optVec(lua_State *L, int i, V3 other) { return lua_isnoneornil(L, i) ? other : vec(L, i); }
static Rgb color(lua_State *L, int i) {
  types::Color3 c = types::toColor3(L, i);
  auto part = [](float f) { return (uint8_t)(clampf(f, 0, 1) * 255 + 0.5f); };
  return { part(c.r), part(c.g), part(c.b) };
}
// First turns around its own upright axis (y), then tilts towards the viewer (x), then rolls to the side (z). Degrees.
static CF turned(V3 t, V3 p) {
  const float D = (float)M_PI / 180;
  CF c = angles(0, 0, t.z * D) * angles(t.x * D, 0, 0) * angles(0, t.y * D, 0);
  c.p = p;
  return c;
}
static int groupAt(lua_State *L, int i) {
  Stage &s = get(L); int g = luaL_checkinteger(L, i);
  if (g < 0 || g >= s.groups.count) luaL_error(L, "there is no group %d", g);
  return g;
}
static int newGroup(lua_State *L, int parent) {
  Group g = { parent, -1, IDENTITY, IDENTITY, 1, 1, 0, true, true, true, true };
  if (!stage->groups.add(g)) luaL_error(L, "there is not enough memory for more groups");
  stage->moved = true;
  return stage->groups.count - 1;
}
static int newPiece(lua_State *L, int group, Shape shape, const CF &own, V3 size, Rgb c, float solid, bool glows) {
  Stage &s = *stage; int id = s.scene.add();
  Piece p = { id, group, s.groups[group].first, own, size };
  if (id < 0 || !s.pieces.add(p)) luaL_error(L, "there is not enough memory for more parts");
  Body &b = s.scene[id];
  b.shape = shape; b.color = c; b.transparency = (uint8_t)(255 - clampf(solid, 0, 1) * 255); b.glows = glows;
  Group &g = s.groups[group]; g.first = s.pieces.count - 1;
  g.reach = fmaxf(g.reach, length(own.p) + length(size) * 0.5f); g.changed = s.moved = true;
  return s.pieces.count - 1;
}
static Piece &pieceAt(lua_State *L, int i) {
  Stage &s = get(L); int k = luaL_checkinteger(L, i);
  if (k < 0 || k >= s.pieces.count) luaL_error(L, "there is no part %d", k);
  return s.pieces[k];
}

static int newPhoto(lua_State *L, int group, const Photo *p, const CF &own, float height) {
  int id = newPiece(L, group, BOX, own, { height * p->w / p->h, height, 0.01f }, { 255, 255, 255 }, 1, true);
  stage->scene[stage->pieces[id].body].setPhoto(p);
  return id;
}
// stage.group(parent?) -> group
static int group(lua_State *L) { get(L); lua_pushinteger(L, newGroup(L, lua_isnoneornil(L, 1) ? 0 : groupAt(L, 1))); return 1; }
// stage.part(group, shape, position, size, color, turn?, solid?, glows?) -> part
static int part(lua_State *L) {
  static const char *const NAMES[] = { "Block", "Ball", "Cylinder", "Wedge", "CornerWedge", nullptr };
  lua_settop(L, 8);
  int g = groupAt(L, 1); Shape shape = (Shape)luaL_checkoption(L, 2, nullptr, NAMES);
  V3 p = vec(L, 3), size = vec(L, 4); Rgb c = color(L, 5); V3 t = optVec(L, 6, { 0, 0, 0 });
  lua_pushinteger(L, newPiece(L, g, shape, turned(t, p), size, c, (float)luaL_optnumber(L, 7, 1), lua_toboolean(L, 8)));
  return 1;
}
// stage.model(appId, parent?) -> a new group with the model from the top of that app's file
static int model(lua_State *L) {
  lua_settop(L, 2); get(L);
  App *a = apps::find(luaL_checkstring(L, 1));
  if (!a) luaL_error(L, "there is no app called '%s'", lua_tostring(L, 1));
  int g = newGroup(L, lua_isnil(L, 2) ? 0 : groupAt(L, 2));
  for (int i = 0; i < a->partCount; i++) {
    const ModelPart &m = a->parts[i];
    if (m.photo[0]) { if (const Photo *p = pictures::get(m.photo)) newPhoto(L, g, p, turned(m.turn, m.position), m.size.y); continue; }
    newPiece(L, g, m.shape, turned(m.turn, m.position), m.size, m.color, m.solid, m.glows);
  }
  lua_pushinteger(L, g);
  return 1;
}
// stage.photo(group, name, position, height, turn?) -> part, width. The position is the middle of the picture
static int photo(lua_State *L) {
  lua_settop(L, 5);
  int g = groupAt(L, 1); const char *name = luaL_checkstring(L, 2), *problem = nullptr; V3 p = vec(L, 3); float height = num(L, 4); V3 t = optVec(L, 5, { 0, 0, 0 });
  const Photo *f = pictures::get(name, &problem);
  if (!f) luaL_error(L, "the picture '%s' cannot be used: %s", name, problem);
  lua_pushinteger(L, newPhoto(L, g, f, turned(t, p), height)); lua_pushnumber(L, height * f->w / f->h);
  return 2;
}
static int gray(lua_State *L) { get(L); render::setGray(num(L, 1)); return 0; }   // stage.gray(amount): 0 = in colour, 1 = black and white
// stage.mesh(group, corners, faces, colors) -> part. Faces are lists of 3 to 8 corner numbers, colors has one for each face
static int mesh(lua_State *L) {
  lua_settop(L, 4);
  int g = groupAt(L, 1); Stage &s = *stage;
  for (int i = 2; i <= 4; i++) luaL_checktype(L, i, LUA_TTABLE);
  int corners = lua_objlen(L, 2), faces = lua_objlen(L, 3);
  if (corners < 3 || corners > MAX_CORNERS || faces < 1 || faces > MAX_CORNERS) luaL_error(L, "a mesh can have up to %d corners and %d faces", MAX_CORNERS, MAX_CORNERS);
  Shaped *made = make<Shaped>();
  if (!made || !s.meshes.add(made)) { drop(made); luaL_error(L, "there is not enough memory for this mesh"); }   // from here on the stage owns the memory
  Shaped &m = *made; m.mesh.cornerCount = corners; m.mesh.faceCount = faces;
  m.corners = (V3 *)take(corners * sizeof(V3)); m.faces = (Face *)take(faces * sizeof(Face)); m.colors = (Rgb *)take(faces * sizeof(Rgb)); m.beside = (uint16_t *)take(faces * 16);
  if (!m.corners || !m.faces || !m.colors || !m.beside) luaL_error(L, "there is not enough memory for this mesh");
  V3 most = { 0.001f, 0.001f, 0.001f };
  for (int i = 0; i < corners; i++) {
    lua_rawgeti(L, 2, i + 1); V3 v = m.corners[i] = vec(L, -1); lua_pop(L, 1);
    most = { fmaxf(most.x, fabsf(v.x)), fmaxf(most.y, fabsf(v.y)), fmaxf(most.z, fabsf(v.z)) };
  }
  for (int i = 0; i < corners; i++) { V3 &v = m.corners[i]; v = { v.x / most.x, v.y / most.y, v.z / most.z }; }
  for (int i = 0; i < faces; i++) {
    lua_rawgeti(L, 3, i + 1); luaL_checktype(L, -1, LUA_TTABLE);
    Face &f = m.faces[i]; f.count = lua_objlen(L, -1);
    if (f.count < 3 || f.count > 8) luaL_error(L, "face %d must have 3 to 8 corners", i + 1);
    for (int k = 0; k < f.count; k++) { lua_rawgeti(L, -1, k + 1); int c = luaL_checkinteger(L, -1); lua_pop(L, 1); if (c < 1 || c > corners) luaL_error(L, "face %d: there is no corner %d", i + 1, c); f.corner[k] = c - 1; }
    lua_pop(L, 1);
    V3 a = m.corners[f.corner[0]]; f.normal = unit(cross(m.corners[f.corner[1]] - a, m.corners[f.corner[2]] - a));
    lua_rawgeti(L, 4, i + 1); m.colors[i] = color(L, lua_gettop(L)); lua_pop(L, 1);
  }
  m.mesh.corners = m.corners; m.mesh.faces = m.faces; m.mesh.colors = m.colors; m.mesh.beside = m.beside;
  findBeside(m.mesh, m.beside);
  int id = newPiece(L, g, BOX, IDENTITY, most * 2, { 255, 255, 255 }, 1, false);
  s.scene[s.pieces[id].body].setMesh(&m.mesh);
  lua_pushinteger(L, id);
  return 1;
}
// stage.move(group, position, turn?, size?)
static int move(lua_State *L) {
  int g = groupAt(L, 1); Group &q = stage->groups[g];
  q.own = turned(optVec(L, 3, { 0, 0, 0 }), vec(L, 2)); q.size = (float)luaL_optnumber(L, 4, 1);
  q.changed = stage->moved = true;
  return 0;
}
static int show(lua_State *L) { int g = groupAt(L, 1); bool on = lua_toboolean(L, 2); if (stage->groups[g].shown != on) { stage->groups[g].shown = on; stage->groups[g].changed = stage->moved = true; } return 0; }
// stage.paint(part, color, solid?, glows?)
static int paint(lua_State *L) {
  int body = pieceAt(L, 1).body; Body &b = stage->scene[body];
  b.color = color(L, 2);
  if (!lua_isnoneornil(L, 3)) b.transparency = (uint8_t)(255 - clampf(num(L, 3), 0, 1) * 255);
  if (!lua_isnoneornil(L, 4)) b.glows = lua_toboolean(L, 4);
  return 0;
}
// stage.resize(part, size)
static int resize(lua_State *L) {
  Piece &p = pieceAt(L, 1); p.size = vec(L, 2);
  Group &g = stage->groups[p.group]; g.reach = fmaxf(g.reach, length(p.own.p) + length(p.size) * 0.5f);
  g.changed = stage->moved = true;
  return 0;
}
static int closeStage(lua_State *) { close(); return 0; }   // stage.close(): everything on it is gone, for example before a game opens
// stage.light(towardsTheSun, shadowColor, sunColor)
static int light(lua_State *L) {
  Light &l = get(L).scene.light; types::Color3 a = types::toColor3(L, 2), b = types::toColor3(L, 3);
  l.sun = vec(L, 1); l.ambient = { a.r, a.g, a.b }; l.bright = { b.r, b.g, b.b };
  return 0;
}
static int sky(lua_State *L) { Light &l = get(L).scene.light; l.skyTop = color(L, 1); l.skyBottom = color(L, 2); return 0; }
static int camera(lua_State *L) {
  View &v = get(L).scene.view; V3 eye = vec(L, 1), target = vec(L, 2); float fov = clampf((float)luaL_optnumber(L, 3, 50), 1, 120);
  V3 ahead = unit(target - eye);
  if (length(eye - v.cf.p) > 1e-4f || length(ahead + v.cf.back()) > 1e-5f || fov != v.fov) stage->turned = stage->moved = true;
  v.cf = lookAt(eye, target); v.fov = fov;
  return 0;
}

static bool isBehind(int group) {   // is it part of the backdrop?
  for (int g = group; g > 0 && stage->behind > 0; g = stage->groups[g].parent) if (g == stage->behind) return true;
  return false;
}
static void arrange() {
  Stage &s = *stage;
  if (!s.moved) return;
  s.moved = false;
  // Half the height and width of the view at distance 1, and how much a ball sticks out over a slanted edge
  const CF &cam = s.scene.view.cf; const float high = tanf(s.scene.view.fov * (float)M_PI / 360), wide = high * 5 / 3, outY = sqrtf(1 + high * high), outX = sqrtf(1 + wide * wide);
  for (int i = 1; i < s.groups.count; i++) {   // a parent always comes before what is in it
    Group &g = s.groups[i], &p = s.groups[g.parent];
    if (p.changed) g.changed = true;
    if (g.changed) {
      CF own = g.own; own.p = own.p * p.worldSize;
      g.world = p.world * own; g.worldSize = p.worldSize * g.size; g.seen = g.shown && p.seen && g.worldSize > 0.001f;
    } else if (!s.turned) continue;
    V3 d = g.world.p - cam.p; float z = -dot(d, cam.back()), r = g.reach * g.worldSize; bool was = g.inView;
    g.inView = g.seen && z > -r && fabsf(dot(d, cam.right())) < z * wide + r * outX && fabsf(dot(d, cam.up())) < z * high + r * outY;
    if (g.inView != was) g.changed = true;
  }
  s.turned = false;
  for (int i = 0; i < s.groups.count; i++) {
    Group &g = s.groups[i];
    if (!g.changed) continue;
    g.changed = false;
    const bool hidden = isBehind(i);
    for (int k = g.first; k >= 0; k = s.pieces[k].next) {
      const Piece &p = s.pieces[k]; Body &b = s.scene[p.body];
      b.visible = i == 0 || g.inView;
      if (!b.visible) continue;
      if (hidden) b.visible = false;
      CF own = p.own; own.p = own.p * g.worldSize;
      s.scene.place(p.body, g.world * own); s.scene.resize(p.body, p.size * g.worldSize);
    }
  }
}
// stage.draw(quick?)
// stage.backdrop(group): draws this group once and uses the picture from then on, so whatever is in it costs nothing.
// Everything else must be in front of it. Call it again when something in it has changed.
static int setBackdrop(lua_State *L) {
  int root = groupAt(L, 1); Stage &s = *stage;
  if (!s.backdrop && !(s.backdrop = (uint16_t *)hw::slowAlloc(hw::W * hw::H * 2))) luaL_error(L, "there is not enough memory for a backdrop");
  arrange();
  s.behind = root;
  auto show = [&](bool back) {
    for (int i = 0; i < s.pieces.count; i++) {
      const Piece &p = s.pieces[i]; Body &b = s.scene[p.body];
      b.visible = isBehind(p.group) == back && (p.group == 0 || s.groups[p.group].inView);
    }
  };
  show(true); render::drawBackdrop(s.scene, s.backdrop); show(false);
  render::useBackdrop(s.backdrop);
  return 0;
}
static int draw(lua_State *L) { get(L); keyboard::spoil(); arrange(); render::drawSharp(stage->scene, lua_toboolean(L, 1)); return 0; }
// stage.find(group, position?) -> x, y, distance on the screen, or nil when it is behind the camera
static int find(lua_State *L) {
  int i = groupAt(L, 1); V3 v = optVec(L, 2, { 0, 0, 0 });
  arrange();
  const Group &g = stage->groups[i]; float x, y, far;
  if (!render::project(stage->scene.view, toWorld(g.world, v * g.worldSize), x, y, far)) { lua_pushnil(L); return 1; }
  lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, far);
  return 3;
}
static int numbers(lua_State *L) {
  lua_newtable(L);
  auto set = [&](const char *k, double v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); };
  set("drawn", render::stats.drawn); set("faces", render::stats.faces); set("pixels", render::stats.pixels);
  set("missed", render::stats.missed); set("lines", render::stats.lines); set("sortMs", render::stats.sortUs / 1000.0); set("drawMs", render::stats.drawUs / 1000.0); set("clearMs", render::stats.clearUs / 1000.0); set("copyMs", render::stats.copyUs / 1000.0);
  return 1;
}

void add(lua_State *L) {
  static const luaL_Reg STAGE[] = { { "group", group }, { "part", part }, { "model", model }, { "mesh", mesh }, { "photo", photo }, { "gray", gray }, { "move", move }, { "show", show }, { "paint", paint }, { "resize", resize }, { "close", closeStage },
    { "light", light }, { "sky", sky }, { "camera", camera }, { "backdrop", setBackdrop }, { "draw", draw }, { "find", find }, { "numbers", numbers }, { nullptr, nullptr } };
  luaL_register(L, "stage", STAGE); lua_pop(L, 1);
}

}
