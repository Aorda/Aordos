#pragma GCC optimize("O2")
#include "physics.h"
#include <string.h>
#include <algorithm>
#include "../scene/shapes.h"
#include "shape.h"

namespace engine {

static const int DISTURBED = 128, TOUCHES = 600, MOST_TOUCHES = 4000;   // at most so many places where something changed in a step. So many pairs of bodies that touch are remembered: with those that sleep, and at the very most

bool Mover::stirred = true;
Physics::Physics(Scene &s) : scene(s) { prepareShapes(); }
Physics::~Physics() {
  for (int i = 0; i < movers.count; i++) drop(movers[i]);
  if (grid) for (int i = 0; i < CELLS * CELLS; i++) grid[i].clear();
  giveBack(grid, CELLS * CELLS * sizeof *grid); giveBack(around, sizeof *around);
}
bool Physics::open() { grid = (List<Level> *)take(CELLS * CELLS * sizeof *grid); around = (Around *)take(sizeof *around); return grid && around && disturbed.reserve(DISTURBED); }   // all zeros is an empty list

// ---- Finding what is near: a grid of columns ----
static V3 reach(const Body &b) {   // half the size of the upright box around it
  const float *r = b.cf.r; V3 h = b.half;
  return { fabsf(r[0]) * h.x + fabsf(r[1]) * h.y + fabsf(r[2]) * h.z, fabsf(r[3]) * h.x + fabsf(r[4]) * h.y + fabsf(r[5]) * h.z, fabsf(r[6]) * h.x + fabsf(r[7]) * h.y + fabsf(r[8]) * h.z };
}

Box Physics::boxOf(int id) const { const Body &b = scene[id]; const V3 p = b.cf.p, r = reach(b); return { p.x - r.x, p.y - r.y, p.z - r.z, p.x + r.x, p.y + r.y, p.z + r.z }; }
Physics::Cells Physics::cellsOf(const Box &b) {
  Cells c = { cellOf(b.x0, CELL), cellOf(b.z0, CELL), cellOf(b.x1, CELL), cellOf(b.z1, CELL), false }; const int wide = c.x1 - c.x0 + 1, deep = c.z1 - c.z0 + 1;
  c.large = wide > 31 || deep > 31 || wide * deep > 100;   // in this order, because the product of two huge numbers runs over. Every question goes through all large ones, so there should be few: with 16 instead of 100, Martian Invasion had 721
  return c;
}
bool Physics::put(int id) {   // false: no memory. Then some cells may not know it
  const Box &b = boxes[id]; const Cells c = cellsOf(b); scene[id].inGrid = true;
  if (c.large) return large.add(id);
  Level l = { (uint16_t)id, (int16_t)heightOf(b.y0), (int16_t)heightOf(b.y1), 0 };
  bool all = true;
  for (int x = c.x0; x <= c.x1; x++) for (int z = c.z0; z <= c.z1; z++) { l.fold = foldOf(x, z); all &= grid[(x & (CELLS - 1)) * CELLS + (z & (CELLS - 1))].add(l); }
  return all;
}
void Physics::takeOut(int id) {
  if (!scene[id].inGrid) return;
  const Cells c = cellsOf(boxes[id]); scene[id].inGrid = false;
  if (c.large) { const int i = large.find(id); if (i >= 0) large.removeFast(i); }
  else for (int x = c.x0; x <= c.x1; x++) for (int z = c.z0; z <= c.z1; z++) { List<Level> &l = grid[(x & (CELLS - 1)) * CELLS + (z & (CELLS - 1))]; for (int i = 0; i < l.count; i++) if (l[i].id == id) { l.removeFast(i); break; } }
}
bool Physics::added(int id) {
  while (boxes.count <= id) if (!boxes.add(Box())) return false;
  while (seen.count <= id) if (!seen.add(0)) return false;
  boxes[id] = boxOf(id); if (put(id)) return true;
  takeOut(id); return false;
}
void Physics::moved(int id) {
  Body &b = scene[id];
  if (b.anchored) jointsMoved = true;
  if (!b.inGrid) return;
  const Box now = boxOf(id), was = boxes[id]; const Cells x = cellsOf(was), y = cellsOf(now);
  if (!b.mover && !b.group && memcmp(&now, &was, sizeof now)) { disturb(was); disturb(now); }   // what hangs on anchored parts is told of every move, but mostly stays where it is
  if (heightOf(boxes[id].y0) == heightOf(now.y0) && heightOf(boxes[id].y1) == heightOf(now.y1) && x.x0 == y.x0 && x.z0 == y.z0 && x.x1 == y.x1 && x.z1 == y.z1) { boxes[id] = now; return; }
  takeOut(id); boxes[id] = now; if (!put(id)) b.lost = lost = true;
}
bool Physics::findPlaces() {
  lost = false;
  for (int i = 0, top = scene.top(); i < top; i++) { Body &b = scene[i]; if (!b.lost || !b.used) continue; takeOut(i); b.lost = !put(i); lost |= b.lost; }
  return !lost;
}
void Physics::disturb(int id) { if (scene[id].inGrid) disturb(boxes[id]); }
void Physics::disturb(const Box &b) {
  if (!movers.count) return;
  if (disturbed.count < DISTURBED) { disturbed.add(b); return; }   // cannot fail, see open()
  Box &l = disturbed[DISTURBED - 1]; l = { fminf(l.x0, b.x0), fminf(l.y0, b.y0), fminf(l.z0, b.z0), fmaxf(l.x1, b.x1), fmaxf(l.y1, b.y1), fmaxf(l.z1, b.z1) };   // rather too many wake up than too few
}
void Physics::removed(int id) {
  if (scene[id].solid) disturb(id);
  if (scene[id].tied) staleBonds = true; else dropMover(id);   // with a whole castle, looking through all bonds for each brick would take seconds
  takeOut(id);
  for (int i = 0; i < walkers.count; i++) if (walkers[i]->body == id) walkers[i]->body = -1;   // his number may belong to something else soon
  for (int i = touching.count - 1; i >= 0; i--) if (touching[i].a == id || touching[i].b == id) touching.removeFast(i);
}

// ---- Questions ----
bool Physics::raycast(V3 from, V3 dir, Hit &hit, bool (*want)(int, void *), void *data) {
  float best = 1, far = length(dir);
  if (far < 1e-6f) return false;
  auto test = [&](int id) {
    Body &b = scene[id];
    if (!b.queryable || (want && !want(id, data))) return;
    V3 d = b.cf.p - from; float along = clampf(dot(d, dir) / (far * far), 0, best);   // first a quick look at the ball around it
    V3 gap = d - dir * along;
    if (dot(gap, gap) > b.radius * b.radius) return;
    float t; V3 n;
    if (rayHits(b, unrotate(b.cf, from - b.cf.p), unrotate(b.cf, dir), t, n) && t < best) { best = t; hit.body = id; hit.normal = rotate(b.cf, n); }
  };
  hit.body = -1;
  // Long rays walk through the grid in pieces, so far things are only looked at when nothing near was hit
  int pieces = 1 + (int)(sqrtf(dir.x * dir.x + dir.z * dir.z) / 64);
  if (pieces > 32) pieces = 32;
  for (int i = 0; i < pieces && (hit.body < 0 || best > (float)i / pieces); i++) {
    V3 a = from + dir * ((float)i / pieces), b = from + dir * ((float)(i + 1) / pieces);
    near(fminf(a.x, b.x), fminf(a.z, b.z), fmaxf(a.x, b.x), fmaxf(a.z, b.z), test, fminf(a.y, b.y), fmaxf(a.y, b.y));
  }
  if (hit.body < 0) return false;
  hit.point = from + dir * best; hit.distance = best * far;
  return true;
}

// Do two boxes overlap? Tries all 15 directions in which there could be a gap between them.
static bool boxesOverlap(const CF &a, V3 h, const CF &b, V3 k, float margin) {
  V3 d = b.p - a.p, ax[3] = { a.right(), a.up(), a.back() }, bx[3] = { b.right(), b.up(), b.back() };
  float hh[3] = { h.x + margin, h.y + margin, h.z + margin }, kk[3] = { k.x, k.y, k.z }, r[3][3], q[3][3], t[3];
  for (int i = 0; i < 3; i++) { t[i] = dot(d, ax[i]); for (int j = 0; j < 3; j++) { r[i][j] = dot(ax[i], bx[j]); q[i][j] = fabsf(r[i][j]) + 1e-5f; } }
  for (int i = 0; i < 3; i++) if (fabsf(t[i]) > hh[i] + kk[0] * q[i][0] + kk[1] * q[i][1] + kk[2] * q[i][2]) return false;
  for (int j = 0; j < 3; j++) if (fabsf(t[0] * r[0][j] + t[1] * r[1][j] + t[2] * r[2][j]) > hh[0] * q[0][j] + hh[1] * q[1][j] + hh[2] * q[2][j] + kk[j]) return false;
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
    int i1 = (i + 1) % 3, i2 = (i + 2) % 3, j1 = (j + 1) % 3, j2 = (j + 2) % 3;
    if (fabsf(t[i2] * r[i1][j] - t[i1] * r[i2][j]) > hh[i1] * q[i2][j] + hh[i2] * q[i1][j] + kk[j1] * q[i][j2] + kk[j2] * q[i][j1]) return false;
  }
  return true;
}
bool Physics::overlap(int a, int b, float margin) {
  Body &p = scene[a], &q = scene[b]; V3 d = p.cf.p - q.cf.p; float r = p.radius + q.radius + margin;
  if (dot(d, d) > r * r || !boxesOverlap(p.cf, p.half, q.cf, q.half, margin)) return false;
  if (p.shape == BOX && q.shape == BOX) return true;
  // For other shapes, see whether the middle of the box can move onto the surface: exact for balls, close for the rest
  auto touches = [&](Body &round, Body &box) {
    V3 c = toObject(box.cf, round.cf.p); c = { clampf(c.x, -box.half.x, box.half.x), clampf(c.y, -box.half.y, box.half.y), clampf(c.z, -box.half.z, box.half.z) };
    V3 n; return distanceTo(round, toObject(round.cf, toWorld(box.cf, c)), n) <= margin + 0.05f;
  };
  return p.shape == BOX ? touches(q, p) : touches(p, q);
}
int Physics::inBox(const CF &cf, V3 half, int *out, int room, bool (*want)(int, void *), void *data) {
  Body probe = {}; probe.cf = cf; probe.half = half; V3 r = reach(probe); int n = 0;
  near(cf.p.x - r.x, cf.p.z - r.z, cf.p.x + r.x, cf.p.z + r.z, [&](int id) { Body &b = scene[id]; if (n < room && b.queryable && (!want || want(id, data)) && boxesOverlap(cf, half, b.cf, b.half, 0)) out[n++] = id; });
  return n;
}

void Physics::inBall(V3 at, float radius, List<int> &out) {
  near(at.x - radius, at.z - radius, at.x + radius, at.z + radius, [&](int id) {
    const Body &b = scene[id]; const V3 in = toObject(b.cf, at), out1 = { fmaxf(fabsf(in.x) - b.half.x, 0), fmaxf(fabsf(in.y) - b.half.y, 0), fmaxf(fabsf(in.z) - b.half.z, 0) };   // to its nearest point
    if (length(out1) <= radius) out.add(id);
  }, at.y - radius, at.y + radius);
}

// ---- Walking ----
void Physics::gather(const Box &in) {   // nothing may come, go or move until around->on is false again
  Around &a = *around; a.in = in; a.count = 0; bool all = true; const int most = sizeof a.id / sizeof *a.id;
  near(in.x0, in.z0, in.x1, in.z1, [&](int id) { if (a.count < most) { a.id[a.count] = id; a.box[a.count++] = boxes[id]; } else all = false; }, in.y0, in.y1);
  a.on = all;
}
static const float WIDTH = 1.0f, KNEE = 1.4f, TOP = 2.4f;    // studs: half as wide as the body, how high a step may be, above the middle

void Physics::collide(Walker &w, V3 &p) {
  // The capsule reaches from the knees to the head. What is lower is a step, and the legs take care of it.
  float low = -w.height + KNEE + WIDTH, high = fmaxf(TOP - WIDTH, low);
  int close[48], n = 0;
  near(p.x - 3, p.z - 3, p.x + 3, p.z + 3, [&](int id) {
    Body &b = scene[id];
    if (!b.solid || b.group == w.group || n == 48) return;
    V3 d = b.cf.p - p; float r = b.radius + 4;
    if (dot(d, d) < r * r) close[n++] = id;
  }, p.y - w.height - 1, p.y + TOP + 1);
  for (int round = 0; round < 4; round++) {
    float worst = 0.001f; V3 push = {}; int what = -1;
    for (int i = 0; i < n; i++) {
      Body &b = scene[close[i]];
      V3 a = toObject(b.cf, { p.x, p.y + low, p.z }), up = unrotate(b.cf, { 0, high - low, 0 }), m;
      // Nearly always it is clearly beside the part
      auto beside = [](float a, float way, float half) { float b = a + way; return fminf(a, b) > half + WIDTH || fmaxf(a, b) < -half - WIDTH; };
      if (beside(a.x, up.x, b.half.x) || beside(a.y, up.y, b.half.y) || beside(a.z, up.z, b.half.z)) continue;
      // The distance along the capsule's middle line has one lowest point; close in on it
      float t0 = 0, t1 = 1;
      for (int k = 0; k < 9; k++) { float u = t0 + (t1 - t0) * 0.38f, v = t0 + (t1 - t0) * 0.62f; if (distanceTo(b, a + up * u, m) < distanceTo(b, a + up * v, m)) t1 = v; else t0 = u; }
      float in = WIDTH - distanceTo(b, a + up * ((t0 + t1) / 2), m);
      if (in > worst) { worst = in; push = rotate(b.cf, m); what = close[i]; }
    }
    if (worst <= 0.001f) break;
    p += push * worst;
    float into = dot(w.velocity, push);
    if (Mover *m = scene[what].mover) {   // a loose part: push it, and be slowed down by its weight
      const float OWN = 14;
      float gap = into - dot(m->velocity, push);
      if (gap < 0) { wake(what); m->velocity += push * (gap * OWN / (OWN + m->mass)); w.velocity = w.velocity - push * (gap * m->mass / (OWN + m->mass)); }
    } else if (into < 0) w.velocity = w.velocity - push * into;   // slides along the wall
  }
}

struct Skip { Scene *scene; uint16_t group; };
void Physics::walk(Walker &w) {
  Body &b = scene[w.body];
  w.before = b.cf; w.landed = w.jumped = false;
  if (w.frozen) { w.velocity = {}; return; }
  V3 p = b.cf.p;
  // Speed up or slow down towards the wish, also in the air, as in Roblox
  V3 miss = { w.wish.x - w.velocity.x, 0, w.wish.z - w.velocity.z }; float l = length(miss), most = 240 * STEP;
  w.velocity += l > most ? miss * (most / l) : miss;
  if (w.jump && (w.grounded || w.sinceGround < 0.08f) && w.velocity.y < w.jumpSpeed * 0.5f) { w.velocity.y = w.jumpSpeed; w.grounded = false; w.sinceGround = 1; w.jumped = true; }
  if (!w.grounded) w.velocity.y = fmaxf(w.velocity.y - gravity * STEP, -400);
  // Move in pieces shorter than the capsule is wide, so nothing is jumped over
  w.velocity = slowed(w.velocity);
  V3 way = w.velocity * STEP; if (w.grounded) way.y = 0;
  { const V3 to = p + way; gather({ fminf(p.x, to.x) - 4, fminf(p.y, to.y) - w.height - 2.5f, fminf(p.z, to.z) - 4, fmaxf(p.x, to.x) + 4, fmaxf(p.y, to.y) + TOP + 2, fmaxf(p.z, to.z) + 4 }); }
  const int parts = 1 + (int)(length(way) / 0.7f);
  for (int i = 0; i < parts; i++) { p += way * (1.0f / parts); collide(w, p); }

  // The legs: rays down from the knees, at the middle and four sides
  Skip skip = { &scene, w.group };
  auto want = [](int id, void *d) { Skip &s = *(Skip *)d; Body &o = (*s.scene)[id]; return o.solid && o.group != s.group; };
  bool was = w.grounded; float reachDown = w.height + (was ? 1.0f : 0.05f) - (w.height - KNEE - 0.6f), top = -1e9f; int floor = -1;
  if (w.velocity.y <= 0.1f || was) {
    static const float AT[5][2] = { { 0, 0 }, { 0.7f, 0 }, { -0.7f, 0 }, { 0, 0.7f }, { 0, -0.7f } };
    for (auto &o : AT) {
      Hit h; V3 from = { p.x + o[0], p.y - (w.height - KNEE - 0.6f), p.z + o[1] };
      if (raycast(from, { 0, -reachDown, 0 }, h, want, &skip) && h.normal.y > 0.35f && h.point.y > top) { top = h.point.y; floor = h.body; }
    }
  }
  around->on = false;
  w.grounded = floor >= 0; w.floor = floor;
  if (w.grounded) {
    float target = top + w.height;
    w.landed = !was; w.fallSpeed = -w.velocity.y;
    p.y = was ? p.y + (target - p.y) * 0.4f : fmaxf(p.y, target);   // glides over steps instead of snapping
    if (was && fabsf(target - p.y) < 0.02f) p.y = target;
    w.velocity.y = 0; w.sinceGround = 0;
  } else w.sinceGround += STEP;

  CF turned = b.cf; turned.p = p;
  if (w.turns && dot(w.wish, w.wish) > 0.01f) {   // face where it walks
    float now = atan2f(b.cf.r[2], b.cf.r[8]), want = atan2f(-w.wish.x, -w.wish.z), d = want - now;
    while (d > (float)M_PI) d -= 2 * (float)M_PI;
    while (d < -(float)M_PI) d += 2 * (float)M_PI;
    turned = angles(0, now + d * 0.25f, 0); turned.p = p;
  }
  b.cf = turned; moved(w.body);
}

void Physics::holdJoints(bool drawn) {
  bool all = jointsMoved;
  if (!drawn) jointsMoved = false;
  for (int i = 0; i < chain.count; i++) {
    const Link &link = chain[i]; Body &from = scene[link.from];
    if (scene[from.root].anchored) { if (!all || drawn) continue; }   // hangs on something that stands still
    else if (const Mover *m = from.mover) if (m->asleep) { if (i >= m->first && i < m->first + m->links) i = m->first + m->links - 1; continue; }   // and with it the rest of this piece
    const CF at = along(link, drawn ? from.shownAt() : from.cf);
    if (drawn) scene.draw(link.to, at); else { scene.place(link.to, at); moved(link.to); }
  }
}

void Physics::carry(int id) {
  const Body &b = scene[id];
  if (b.root != id || b.anchored || !b.tied) return;
  for (int i = b.mover ? b.mover->first : 0, left = b.mover ? b.mover->links : chain.count; left > 0; i++, left--) {
    const Link &l = chain[i];
    if (!scene[l.from].used || scene[l.from].root != id || !scene[l.to].used) continue;
    const CF at = along(l, scene[l.from].cf);
    disturb(l.to); scene.place(l.to, at); moved(l.to);
  }
}

void Physics::contacts() {
  enum { MOVES, WAITS, SLEEPS }; auto state = [&](int id) { const Body &b = scene[id]; return b.mover ? b.mover->asleep ? SLEEPS : b.mover->waits ? WAITS : MOVES : b.group ? MOVES : SLEEPS; };
  uint32_t pairs[MOST_TOUCHES];   // which two bodies each belongs to, close together in memory, as in solve()
  for (int i = 0; i < touching.count; i++) { Pair &t = touching[i]; pairs[i] = both(t.a, t.b); if (t.sleeps && !Mover::stirred) { t.still = true; continue; } const int s = std::min(state(t.a), state(t.b)); t.still = s != MOVES; t.sleeps = s == SLEEPS; }   // nothing changed there
  Mover::stirred = false;
  List<Pair> began; int next = 0;
  auto touch = [&](int a, int b) {
    const uint32_t pair = both(a, b);
    int k = next, left = touching.count; for (; left > 0; left--, k++) { if (k >= touching.count) k = 0; if (pairs[k] == pair) break; }   // nearly always it is the one after the last
    if (left > 0) { touching[k].still = true; touching[k].missed = 0; next = k + 1; return; }
    const Pair now = { a, b, true, false, 0 }; if (touching.count < MOST_TOUCHES && touching.add(now)) { pairs[touching.count - 1] = pair; began.add(now); }
  };
  for (int i = 0; i < looseTouch.count; i++) touch(looseTouch[i].a, looseTouch[i].b);
  for (int i = 0; i < walkers.count; i++) {
    Walker &w = *walkers[i];
    if (w.body < 0) continue;
    V3 p = scene[w.body].cf.p; int close[64], n = 0, own[24], m = 0;
    near(p.x - 5, p.z - 5, p.x + 5, p.z + 5, [&](int id) {
      Body &b = scene[id];
      if (b.group == w.group) { if (m < 24 && b.touchable) own[m++] = id; return; }
      V3 d = b.cf.p - p; float r = b.radius + 5;
      if (b.touchable && n < 64 && dot(d, d) < r * r) close[n++] = id;
    }, p.y - 5 - w.height, p.y + 5);
    for (int a = 0; a < n; a++) for (int o = 0; o < m; o++) {
      if (overlap(own[o], close[a], 0.08f)) touch(own[o], close[a]);
    }
  }
  // Pieces that take turns shake a little, and would touch each other anew every time
  if (atOnce < movers.count) for (int i = 0; i < touching.count; i++) { Pair &t = touching[i]; if (!t.still) t.still = ++t.missed < 4; }
  // Scripts may react at once and remove bodies, so first finish the lists, then tell
  List<Pair> ended;
  for (int i = touching.count - 1; i >= 0; i--) {
    const Pair &t = touching[i];
    if (!t.still) ended.add(t); else if (!t.sleeps || touching.count <= TOUCHES) continue;   // too many: it forgets some that sleep. At worst, a script hears of them again when they wake up
    touching.removeFast(i);
  }
  auto tell = [&](List<Pair> &l, bool start) { for (int i = 0; i < l.count; i++) if (listener && scene[l[i].a].used && scene[l[i].b].used) listener->contact(l[i].a, l[i].b, start); };
  tell(ended, false); tell(began, true);
}

void Physics::rest() { tidyBonds(); scene.rested(); }   // in this order, or bonds of a body that is gone would hold the new one
void Physics::step() {
  rest();
  for (int i = 0; i < walkers.count; i++) if (walkers[i]->body >= 0) walk(*walkers[i]);
  moveLoose();
  holdJoints(false);
  for (int i = 0; i < movers.count; i++) { Mover &m = *movers[i]; if (m.changed && !m.asleep) { m.changed = false; weigh(m); } }
  contacts();
  for (int i = 0; i < bumped.count; i++) if (scene[bumped[i]].used) wake(bumped[i]);
  // Below the bottom of the world? Tell last, because this removes bodies
  List<int> gone; const bool other = bottom != checkedBottom; checkedBottom = bottom;
  for (int i = 0; i < movers.count; i++) if (!movers[i]->asleep || other) for (int k = 0; k < movers[i]->parts.count; k++) if (scene[movers[i]->parts[k]].cf.p.y < bottom) gone.add(movers[i]->parts[k]);
  for (int i = 0; i < gone.count; i++) if (listener && scene[gone[i]].used) listener->fell(gone[i]);
  takeTurns();
}
void Physics::drawBetween(float t) {
  for (int i = 0; i < walkers.count; i++) { Walker &w = *walkers[i]; if (w.body >= 0) scene.draw(w.body, mix(w.before, scene[w.body].cf, t)); }
  for (int i = 0; i < movers.count; i++) { const Mover &m = *movers[i]; if (!m.asleep) scene.draw(m.body, mix(m.before, scene[m.body].cf, t)); }
  holdJoints(true);
}

}
