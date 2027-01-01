#pragma GCC optimize("O2")
// Loose parts: they fall, tumble, bounce, slide, push each other and come to rest. Parts that are joined move as one.
// Each step looks for the points where shapes touch, and then changes the speeds a little, several times in a row,
// until no point moves into another shape any more ("sequential impulses").
#include <algorithm>
#include "physics.h"
#include "touch.h"

namespace engine {

static const float HEAVY = 0.7f;            // mass of one cubic stud, like Roblox's plastic
static const int MOST_HITS = 400, MOST_PAIRS = 300, MOST_OLD = 1600;   // in one step: points where something touches, pairs of bodies that are looked at closely, and remembered points. 45 parts that tumble over each other need about 150 points and 90 pairs
static const float NEAR = 0.05f, AHEAD = 0.25f;   // looks this far ahead, for parts that others push during the step

static V3 turn(const float *m, V3 v) { return { m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z }; }
static V3 easeOf(const Mover &m, const CF &c, V3 v) { return rotate(c, turn(m.ease, unrotate(c, v))); }

// ---- What moves together ----
bool Physics::arrange() {
  tidyBonds();
  const int top = scene.top(), all = joints.count + bonds.count; const size_t some = top && all;
  // For every body, the list of what it is joined to. Edge e belongs to joint or bond e / 2; its last bit says from which side
  struct Room { int *p; size_t n; Room(size_t c) : p(c ? (int *)take(c * sizeof(int)) : nullptr), n(c) {} ~Room() { giveBack(p, n * sizeof(int)); } } first(some * top), next(some * all * 2), line(some * top);
  if (some && (!first.p || !next.p || !line.p)) return freeze();
  bool full = false;
  chain.count = places.count = fresh.count = 0; jointsMoved = Mover::stirred = true; arranged++;
  for (int i = 0; i < top; i++) { Body &b = scene[i]; if (b.used) { b.root = b.anchored ? i : -1; b.tied = b.fresh = false; } }
  for (int i = 0; i < walkers.count; i++) if (walkers[i]->body >= 0) scene[walkers[i]->body].root = walkers[i]->body;
  if (some) {
    for (int i = 0; i < top; i++) first.p[i] = -1;
    auto ends = [&](int k, int &a, int &b) { if (k < joints.count) { a = joints[k]->on ? joints[k]->a : -1; b = joints[k]->b; } else { a = bonds[k - joints.count].a; b = bonds[k - joints.count].b; } return a >= 0 && b >= 0; };
    for (int k = all - 1; k >= 0; k--) {
      int a, b;
      if (!ends(k, a, b)) continue;
      scene[a].tied = scene[b].tied = true;
      next.p[k * 2] = first.p[a]; first.p[a] = k * 2; next.p[k * 2 + 1] = first.p[b]; first.p[b] = k * 2 + 1;
    }
    int n = 0;
    auto spread = [&](int done) {   // from the bodies in line, along everything that holds, to all others
      for (; done < n; done++) {
        const int from = line.p[done];
        for (int e = first.p[from]; e >= 0; e = next.p[e]) {
          int a, b; const int k = e / 2; ends(k, a, b); const int to = e & 1 ? a : b;
          if (scene[to].root >= 0) continue;
          scene[to].root = scene[from].root; line.p[n++] = to;
          const bool stands = scene[scene[from].root].anchored;
          if (k < joints.count) {   // what moves in every step is worked out only once, if possible. The rest would only take memory
            const Joint &j = *joints[k]; const bool back = e & 1;
            if (stands || j.moves) full |= !chain.add({ joints[k], back, from, to, -1 });
            else { const CF own = j.between(); full |= !places.add(back ? inverse(own) : own) || !chain.add({ nullptr, false, from, to, places.count - 1 }); }
          }
          // What hangs on something anchored never moves. Rounding errors must go at once: this is worked out again and again from its own result
          else if (!stands) full |= !places.add(orthonormal(inverse(scene[from].cf) * scene[to].cf)) || !chain.add({ nullptr, false, from, to, places.count - 1 });
        }
      }
    };
    for (int i = 0; i < top; i++) if (scene[i].used && scene[i].root >= 0) line.p[n++] = i;
    spread(0);
    for (int i = 0; i < top; i++) {   // of joined parts that hang on nothing, the largest leads
      if (!scene[i].used || scene[i].root >= 0 || first.p[i] < 0) continue;
      const int began = n; int best = i; float size = -1;
      scene[i].root = i; line.p[n++] = i;
      for (int k = began; k < n; k++) {
        const int id = line.p[k]; const Body &b = scene[id]; float v = b.half.x * b.half.y * b.half.z;
        if (v > size) { size = v; best = id; }
        for (int e = first.p[id]; e >= 0; e = next.p[e]) { int a, c; ends(e / 2, a, c); const int to = e & 1 ? a : c; if (scene[to].root < 0) { scene[to].root = i; line.p[n++] = to; } }
      }
      for (int k = began; k < n; k++) scene[line.p[k]].root = -1;
      n = began; scene[best].root = best; line.p[n++] = best;
      spread(began);
    }
  }
  for (int i = 0; i < movers.count; i++) movers[i]->keep = false;
  for (int i = 0; i < top; i++) {
    Body &b = scene[i];
    if (!b.used) { b.mover = nullptr; continue; }
    if (b.root < 0) b.root = i;
    if (b.motion && scene[b.root].anchored) b.motion->drawn = b.cf;   // from now on nobody moves it between two steps any more
    if (b.mover && b.mover->body != i) b.mover = nullptr;
    if (b.root != i || b.anchored || b.group) { b.mover = nullptr; continue; }
    if (!b.mover) {
      Mover *m = make<Mover>();
      if (!m || !movers.add(m)) { drop(m); return freeze(); }
      m->body = i; m->velocity = scene.speed(i); m->spin = scene.spin(i); m->before = b.cf; b.mover = m;
    }
    b.mover->keep = true; b.mover->parts.count = b.mover->links = 0; b.mover->boxed = false;
  }
  for (int i = movers.count - 1; i >= 0; i--) if (!movers[i]->keep) { drop(movers[i]); movers.removeFast(i); }
  for (int i = 0; movers.count && i < top; i++) { Body &b = scene[i]; if (b.used && !b.anchored) { b.mover = scene[b.root].mover; if (b.mover) full |= !b.mover->parts.add(i); } }
  if (full) return freeze();
  for (int i = 0; i < movers.count; i++) { Mover &m = *movers[i]; const float was = m.mass; weigh(m); if (fabsf(m.mass - was) > was * 0.001f) wake(m.body); }   // it has lost or won a part
  for (int i = 0; i < chain.count; i++) {
    const Link &l = chain[i]; Mover *m = scene[l.from].mover;
    if (!m) continue;
    if (m->links++ == 0) m->first = i;   // all of one piece follow each other
    const CF at = along(l, scene[l.from].cf), &is = scene[l.to].cf; float off = length(at.p - is.p);
    for (int k = 0; k < 9; k++) off += fabsf(at.r[k] - is.r[k]);
    if (off > 0.01f) m->changed = true;   // the joint will only now put it there
  }
  return true;
}
// Without memory, nobody knows any more what belongs together. Half a result would tear things apart, so everything loose
// stands still where it is. The bodies keep their speed, so it goes on when there is memory again
bool Physics::freeze() {
  chain.count = places.count = 0;
  for (int i = 0; i < movers.count; i++) drop(movers[i]);
  movers.count = 0;
  fresh.count = 0;
  for (int i = 0, top = scene.top(); i < top; i++) { Body &b = scene[i]; b.mover = nullptr; if (!b.used) continue; b.fresh = false; b.root = i; if (b.motion) b.motion->drawn = b.cf; }
  return false;
}

// Most of what comes and goes is held by nothing: bullets, rockets, falling rocks. That changes nothing for all others
bool Physics::settles(int id) {
  Body &b = scene[id];
  if (b.tied || b.group || fresh.count == 512) return false;   // for so many at once, arrange() is as quick
  return b.fresh || (b.fresh = fresh.add(id));
}
bool Physics::settleFresh() {
  while (fresh.count) { const int id = fresh[fresh.count - 1]; Body &b = scene[id]; if (b.used && b.fresh && !alone(id)) return false; b.fresh = false; fresh.count--; }
  return true;
}
bool Physics::alone(int id) {
  Body &b = scene[id]; b.root = id; Mover::stirred = true;
  if (b.anchored || b.group) { dropMover(id); if (b.motion && b.anchored) b.motion->drawn = b.cf; return true; }
  if (!b.mover) {
    Mover *m = make<Mover>();
    if (!m || !m->parts.add(id) || !movers.add(m)) { drop(m); return false; }
    m->body = id; m->velocity = scene.speed(id); m->spin = scene.spin(id); m->before = b.cf; b.mover = m;
  }
  weigh(*b.mover); return true;
}
void Physics::dropMover(int id) { Mover *&m = scene[id].mover; const int i = m ? movers.find(m) : -1; if (i >= 0) { drop(m); movers.removeFast(i); } m = nullptr; }

void Physics::weigh(Mover &m) {
  const CF &root = scene[m.body].cf; float mass = 0; V3 middle = {};
  auto massOf = [](const Body &b) { return fmaxf(8 * b.half.x * b.half.y * b.half.z * HEAVY * (b.shape == BOX ? 1 : b.shape == BALL ? 0.52f : b.shape == CYLINDER ? 0.785f : b.shape == WEDGE ? 0.5f : 0.33f), 0.01f); };
  for (int i = 0; i < m.parts.count; i++) { Body &b = scene[m.parts[i]]; float w = massOf(b); mass += w; middle += toObject(root, b.cf.p) * w; }
  middle = middle * (1 / mass);
  float in[9] = {};
  for (int i = 0; i < m.parts.count; i++) {
    Body &b = scene[m.parts[i]]; float w = massOf(b); V3 h = b.half, d = toObject(root, b.cf.p) - middle;
    V3 own = V3{ h.y * h.y + h.z * h.z, h.x * h.x + h.z * h.z, h.x * h.x + h.y * h.y } * (w / (b.shape == BALL ? 5.0f : 3.0f));
    V3 ax[3] = { unrotate(root, b.cf.right()), unrotate(root, b.cf.up()), unrotate(root, b.cf.back()) };
    const float o[3] = { own.x, own.y, own.z }, v[3] = { d.x, d.y, d.z };
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
      float s = 0;
      for (int k = 0; k < 3; k++) { const float a[3] = { ax[k].x, ax[k].y, ax[k].z }; s += o[k] * a[r] * a[c]; }
      in[r * 3 + c] += s + w * ((r == c ? dot(d, d) : 0) - v[r] * v[c]);
    }
  }
  float a = in[0], b = in[1], c = in[2], e = in[4], f = in[5], i = in[8], det = a * (e * i - f * f) - b * (b * i - f * c) + c * (b * f - e * c), q = 1 / fmaxf(det, 1e-9f);
  const float inv[9] = { (e * i - f * f) * q, (c * f - b * i) * q, (b * f - c * e) * q, (c * f - b * i) * q, (a * i - c * c) * q, (b * c - a * f) * q, (b * f - c * e) * q, (b * c - a * f) * q, (a * e - b * b) * q };
  for (int k = 0; k < 9; k++) m.ease[k] = inv[k];
  m.mass = mass; m.middle = middle;
}

// ---- Bonds ----
bool Physics::bond(int id, bool (*want)(int, int, V3, void *), void *data) {
  const Body &a = scene[id]; const float E = 0.1f;   // old levels are not built exactly
  const Box own = boxes[id]; List<int> close; bool all = true;   // the ground can have thousands of neighbours
  near(own.x0 - E, own.z0 - E, own.x1 + E, own.z1 + E, [&](int k) { if (k != id && !(a.anchored && scene[k].anchored)) all &= close.add(k); }, own.y0 - E, own.y1 + E);   // what is anchored holds without any bond
  for (int i = 0; i < close.count; i++) {
    const Body &b = scene[close[i]];
    // Which of the six sides of a looks at b? They must lie on each other there, and overlap in the other two directions
    V3 d = toObject(a.cf, b.cf.p); const float *x = a.cf.r, *y = b.cf.r; float size[3]; const float half[3] = { b.half.x, b.half.y, b.half.z }, at[3] = { d.x, d.y, d.z }, mine[3] = { a.half.x, a.half.y, a.half.z };
    for (int k = 0; k < 3; k++) { size[k] = 0; for (int m = 0; m < 3; m++) size[k] += fabsf(x[k] * y[m] + x[k + 3] * y[m + 3] + x[k + 6] * y[m + 6]) * half[m]; if (b.shape == BALL) size[k] = b.half.x; }
    int side = -1;
    for (int k = 0; k < 3; k++) {
      float gap = fabsf(at[k]) - mine[k] - size[k];
      if (gap > E) { side = -2; break; }
      if (gap > -E) { if (side >= 0) { side = -2; break; } side = k; }   // touching in two directions is only an edge
    }
    if (side < 0) continue;
    V3 normal = (side == 0 ? a.cf.right() : side == 1 ? a.cf.up() : a.cf.back()) * (at[side] < 0 ? -1.0f : 1.0f);
    if (!want(id, close[i], normal, data)) continue;
    if (bonds.add({ (uint16_t)id, (uint16_t)close[i] })) scene[id].tied = scene[close[i]].tied = true; else all = false;
  }
  return all;
}
bool Physics::breakBonds(const Marks &of) {
  const int had = bonds.count;
  for (int i = had - 1; i >= 0; i--) if (of.has(bonds[i].a) || of.has(bonds[i].b)) bonds.removeFast(i);
  return bonds.count < had;
}
void Physics::tidyBonds() {
  if (!staleBonds) return;
  staleBonds = false;
  for (int i = bonds.count - 1; i >= 0; i--) if (!scene[bonds[i].a].used || !scene[bonds[i].b].used) bonds.removeFast(i);
}

// ---- Pushing and waking ----
void Physics::settle() {
  for (int i = 0; i < movers.count; i++) {
    Mover &m = *movers[i];
    if (dot(m.velocity, m.velocity) > 0.01f) continue;
    bool rests = false;
    for (int k = 0; k < m.parts.count && !rests; k++) {
      const int id = m.parts[k]; const Body &b = scene[id]; const float r = b.radius + 0.1f; int close[64], n = 0;
      if (!b.solid) continue;
      near(b.cf.p.x - r, b.cf.p.z - r, b.cf.p.x + r, b.cf.p.z + r, [&](int o) { const Body &q = scene[o]; if (q.solid && q.root != b.root && !q.group && n < 64) close[n++] = o; }, b.cf.p.y - r, b.cf.p.y + r);
      for (int j = 0; j < n && !rests; j++) rests = overlap(id, close[j], 0.1f);
    }
    if (rests) { m.sleep(scene[m.body].cf); m.calm = 1; }
  }
}
void Physics::wake(int id) { if (Mover *m = scene[id].mover) { m->rouse(); m->calm = 0; } }
void Physics::push(int id, V3 impulse, V3 at) {
  Mover *m = scene[id].mover;
  if (!m) return;
  const CF &c = scene[m->body].cf;
  m->velocity += impulse * (1 / m->mass);
  m->spin += easeOf(*m, c, cross(at - toWorld(c, m->middle), impulse));
  wake(id);
}
void Physics::setMotion(int id, V3 velocity, V3 spin) {
  scene.setMotion(id, velocity, spin);
  if (Mover *m = scene[id].mover) { m->velocity = velocity; m->spin = spin; wake(id); }
}

// ---- Where shapes touch ----
void Physics::findHits(int ia, int ib) {
  Body &a = scene[ia], &b = scene[ib];
  Mover *other = b.mover && b.mover->moves() ? b.mover : nullptr; pairs++;
  // Fast parts look further ahead, so they are stopped at the surface and never end up inside
  V3 speed = other ? a.mover->velocity - other->velocity : a.mover->velocity, n; TouchPoint p[4];
  int count = touchPoints(a, b, AHEAD + length(speed) * STEP, n, p); bool touching = false;
  for (int i = 0; i < count; i++) {
    if (found.count < 2 * MOST_HITS) found.add({ ia, ib, p[i].at, n, -p[i].gap });
    if (p[i].gap < NEAR) touching = true;
  }
  if (count > 0) { a.mover->busy = true; if (other) other->busy = true; }
  if (touching && a.touchable && b.touchable) looseTouch.add({ ia, ib, true });
}
// There is not enough time for all points. A house that stands on the ground has thousands, but rests just as well on 64. Every
// piece gets the same limit, and gives up those next to a deeper one. If the first pieces took all, the others would sink into the ground
void Physics::choose() {
  auto pieces = [&](auto f) { for (int i = 0, end; i < found.count; i = end) { const Mover *m = scene[found[i].ia].mover; for (end = i + 1; end < found.count && scene[found[end].ia].mover == m; end++) {} f(i, end - i); } };
  int most = 64;
  for (int less : { 32, 16, 8, 6, 4 }) { int all = 0; pieces([&](int, int n) { all += n < most ? n : most; }); if (all <= MOST_HITS) break; most = less; }   // on three, the middle of a box lies just at the edge of what carries it, and it would rock for ever
  hits.count = 0;
  pieces([&](int from, int n) {
    const int keep = n < most ? n : most;
    for (int g = 0; g < keep; g++) {
      const int begin = from + n * g / keep, end = from + n * (g + 1) / keep; int best = begin;
      for (int k = begin + 1; k < end; k++) if (found[k].depth > found[best].depth + 0.02f) best = k;   // nearly the same: always the same one, or a house would never come to rest
      const Found &f = found[best]; Contact c = {}; c.ia = f.ia; c.ib = f.ib; c.a = scene[f.ia].mover; if (Mover *o = scene[f.ib].mover) if (o->moves()) c.b = o; c.at = f.at; c.n = f.n; c.depth = f.depth;
      hits.add(c);   // for one step it may be more than MOST_HITS. In the next one, fewer pieces move
    }
  });
}

// ---- Changing the speeds so that nothing moves into anything ----
void Physics::solve() {
  for (int i = 0; i < movers.count; i++) {   // how easily each one turns, as it lies now: R * ease * R turned around
    Mover &m = *movers[i];
    if (!m.moves()) continue;
    const float *r = scene[m.body].cf.r, *e = m.ease; float h[9];
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) h[a * 3 + b] = r[a * 3] * e[b] + r[a * 3 + 1] * e[3 + b] + r[a * 3 + 2] * e[6 + b];
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) m.turned[a * 3 + b] = h[a * 3] * r[b * 3] + h[a * 3 + 1] * r[b * 3 + 1] + h[a * 3 + 2] * r[b * 3 + 2];
  }
  auto speedAt = [&](const Contact &c) { V3 v = c.a->velocity + cross(c.a->spin, c.ra); return c.b ? v - c.b->velocity - cross(c.b->spin, c.rb) : v; };
  auto apply = [&](const Contact &c, V3 j) {
    c.a->velocity += j * (1 / c.a->mass); c.a->spin += turn(c.a->turned, cross(c.ra, j));
    if (c.b) { c.b->velocity += j * (-1 / c.b->mass); c.b->spin += turn(c.b->turned, cross(c.rb, -j)); }
  };
  auto shift = [&](const Contact &c, V3 j) {
    c.a->shift += j * (1 / c.a->mass); c.a->twist += turn(c.a->turned, cross(c.ra, j));
    if (c.b) { c.b->shift += j * (-1 / c.b->mass); c.b->twist += turn(c.b->turned, cross(c.rb, -j)); }
  };
  uint32_t pairs[MOST_OLD];   // which two bodies each old point belongs to, close together in memory: to go through the points themselves takes ten times as long
  for (int k = 0; k < old.count; k++) pairs[k] = both(old[k].ia, old[k].ib);
  for (int i = 0; i < hits.count; i++) {
    Contact &c = hits[i]; const uint32_t pair = both(c.ia, c.ib);
    c.ra = c.at - toWorld(scene[c.a->body].cf, c.a->middle);
    if (c.b) c.rb = c.at - toWorld(scene[c.b->body].cf, c.b->middle);
    c.t1 = unit(fabsf(c.n.x) > 0.7f ? cross(c.n, { 0, 1, 0 }) : cross(c.n, { 1, 0, 0 })); c.t2 = cross(c.n, c.t1);
    auto massAlong = [&](V3 d) {
      float k = 1 / c.a->mass + dot(cross(turn(c.a->turned, cross(c.ra, d)), c.ra), d);
      if (c.b) k += 1 / c.b->mass + dot(cross(turn(c.b->turned, cross(c.rb, d)), c.rb), d);
      return 1 / k;
    };
    c.massN = massAlong(c.n); c.mass1 = massAlong(c.t1); c.mass2 = massAlong(c.t2);
    float v = dot(speedAt(c), c.n);
    // Start from the answer of the last step. That is what makes towers stand still
    for (int k = 0; k < old.count; k++) {
      if (pairs[k] != pair) continue;
      const Old &p = old[k]; const V3 d = p.at - c.at;
      if (dot(d, d) < 0.04f) { c.sumN = p.sumN; const V3 f = p.rub * (p.ia == c.ia ? 1.0f : -1.0f); c.sum1 = dot(f, c.t1); c.sum2 = dot(f, c.t2); pairs[k] = 0; break; }   // each old answer counts once
    }
    // Still apart: it may come as close as it is. Fast: bounce. Overlapping: move apart a little in every step
    c.wanted = c.depth < 0 ? c.depth / STEP : 0;
    c.apart = fminf(fmaxf(c.depth - 0.01f, 0) * 15, 12);
    if (c.depth > 0.05f) { c.a->squeezed = true; if (c.b) c.b->squeezed = true; }
    if (v < -8 && c.depth > v * STEP) c.wanted = fmaxf(c.wanted, -v * std::max(scene[c.ia].bounce, scene[c.ib].bounce) * (1 / 255.0f));
    c.rub = sqrtf(scene[c.ia].slide * (float)scene[c.ib].slide) * (1 / 255.0f);
  }
  for (int i = 0; i < hits.count; i++) { const Contact &c = hits[i]; if (c.sumN > 0) apply(c, c.n * c.sumN + c.t1 * c.sum1 + c.t2 * c.sum2); }
  for (int round = 0; round < 10; round++)
    for (int k = 0; k < hits.count; k++) {
      Contact &c = hits[round & 1 ? hits.count - 1 - k : k];   // back and forth, so that no side is preferred
      V3 v = speedAt(c);
      float old = c.sum1, most = c.rub * c.sumN;
      c.sum1 = clampf(old - dot(v, c.t1) * c.mass1, -most, most); V3 j = c.t1 * (c.sum1 - old);
      old = c.sum2; c.sum2 = clampf(old - dot(v, c.t2) * c.mass2, -most, most); j += c.t2 * (c.sum2 - old);
      apply(c, j);
      old = c.sumN; c.sumN = fmaxf(old + (c.wanted - dot(speedAt(c), c.n)) * c.massN, 0);
      apply(c, c.n * (c.sumN - old));
      if (c.apart > 0) {
        V3 s = c.a->shift + cross(c.a->twist, c.ra);
        if (c.b) s = s - c.b->shift - cross(c.b->twist, c.rb);
        old = c.sumA; c.sumA = fmaxf(old + (c.apart - dot(s, c.n)) * c.massN, 0);
        shift(c, c.n * (c.sumA - old));
      }
    }
}

// When hundreds of pieces tumble over each other, there is no time for all of them. If some were not looked at, they would
// sink into others, and that makes even more work. So they take turns, and a large collapse runs slower. What flies freely
// goes on as always. It is decided at the end of a step for the next one, so that whatever pushes the pieces knows whose turn it is
void Physics::takeTurns() {
  const int work = (int)(std::max(pairs * 100 / MOST_PAIRS, found.count * 100 / MOST_HITS) / spare); int busy = 0, moved = 0;   // of this step, in percent
  for (int i = 0; i < movers.count; i++) { const Mover &m = *movers[i]; if (m.busy && !m.asleep) { busy++; moved += !m.waits; } }
  if (work > 100) atOnce = std::max(moved * 100 / work, 8); else if (moved < busy) atOnce = std::max(moved, 8) * 11 / 10 + 1; else atOnce = 1 << 20;
  pairs = found.count = 0;
  int start = whose < movers.count ? whose : 0, left = atOnce;
  for (int k = 0; k < movers.count; k++) {
    const int i = (start + k) % movers.count; Mover &m = *movers[i]; const bool counts = m.busy && !m.asleep;
    m.waits = counts && left <= 0;
    if (counts && --left == 0) whose = i + 1;
  }
}
// Keeps the answers of this step for the next one. Those of pieces that had to wait still count
void Physics::remember() {
  int kept = 0;
  for (int i = 0; i < old.count; i++) { const Mover *m = scene[old[i].ia].mover; if (m && m->waits && !m->asleep) old[kept++] = old[i]; }
  old.count = kept;
  for (int i = 0; i < hits.count; i++) { const Contact &c = hits[i]; if (c.sumN > 0 && old.count < MOST_OLD) old.add({ c.ia, c.ib, c.at, c.t1 * c.sum1 + c.t2 * c.sum2, c.sumN }); }
  hits.count = 0;
}
Box Physics::wholeOf(const Mover &m) const {
  Box w = boxes[m.parts[0]];
  for (int k = 1; k < m.parts.count; k++) { const Box &x = boxes[m.parts[k]]; w = { fminf(w.x0, x.x0), fminf(w.y0, x.y0), fminf(w.z0, x.z0), fmaxf(w.x1, x.x1), fmaxf(w.y1, x.y1), fmaxf(w.z1, x.z1) }; }
  return w;
}
void Physics::wakeDisturbed() {
  const float E = 0.5f; auto meet = [&](const Box &x, const Box &y) { return x.x0 - E < y.x1 && x.x1 + E > y.x0 && x.y0 - E < y.y1 && x.y1 + E > y.y0 && x.z0 - E < y.z1 && x.z1 + E > y.z0; };
  if (!disturbed.count) return;
  Box all = disturbed[0];
  for (int i = 1; i < disturbed.count; i++) { const Box &x = disturbed[i]; all = { fminf(all.x0, x.x0), fminf(all.y0, x.y0), fminf(all.z0, x.z0), fmaxf(all.x1, x.x1), fmaxf(all.y1, x.y1), fmaxf(all.z1, x.z1) }; }
  for (int k = 0; k < movers.count; k++) {
    Mover &m = *movers[k];
    if (!m.asleep) continue;
    if (!m.boxed) { m.around = wholeOf(m); m.boxed = true; }
    if (!meet(all, m.around)) continue;
    for (int p = 0; p < m.parts.count && m.asleep; p++) {
      const Box &y = boxes[m.parts[p]];
      if (meet(all, y)) for (int i = 0; i < disturbed.count; i++) if (meet(disturbed[i], y)) { m.rouse(); m.calm = 0; break; }
    }
  }
  disturbed.count = 0;
}

void Physics::moveLoose() {
  looseTouch.count = bumped.count = 0;
  wakeDisturbed();
  bool any = false;
  for (int i = 0; i < movers.count; i++) { Mover &m = *movers[i]; if (m.asleep) continue; m.before = scene[m.body].cf; if (m.moves()) { m.velocity = slowed(m.velocity); m.velocity.y -= gravity * STEP; any = true; m.busy = false; } }
  if (!any) { remember(); return; }
  for (int i = 0; i < movers.count; i++) {
    Mover &m = *movers[i];
    if (!m.moves()) continue;
    const float r = 0.1f + AHEAD + length(m.velocity) * STEP; const V3 way = m.velocity * STEP; const bool fast = r > 10;   // very fast: only what lies along its way
    const Box out = fast ? Box{ fminf(way.x, 0) - 1, fminf(way.y, 0) - 1, fminf(way.z, 0) - 1, fmaxf(way.x, 0) + 1, fmaxf(way.y, 0) + 1, fmaxf(way.z, 0) + 1 } : Box{ -r, -r, -r, r, r, r };
    auto stranger = [&](int o) {   // does this piece have to look at it at all?
      const Body &q = scene[o];
      if ((!q.solid && !q.touchable) || q.root == m.body || (!q.anchored && !q.group && (m.flying > 0 || (q.mover && q.mover->flying > 0)))) return false;
      return !q.mover || !q.mover->moves() || q.mover->body > m.body;   // otherwise that pair was already looked at from the other side. By their numbers: where they lie in memory is chance
    };
    int around[128], n = 0; bool all = true;
    auto search = [&](const Box &x) { n = 0; all = true; near(x.x0 + out.x0, x.z0 + out.z0, x.x1 + out.x1, x.z1 + out.z1, [&](int o) { if (!stranger(o)) return; if (n < 128) around[n++] = o; else all = false; }, x.y0 + out.y0, x.y1 + out.y1); };
    // Around most pieces there is little. Then it is found once, and not again for each part
    search(wholeOf(m)); const bool once = all || m.parts.count == 1;
    for (int k = 0; k < m.parts.count; k++) {
      const int id = m.parts[k]; Body &b = scene[id]; const Box x = boxes[id];
      if (!b.solid && !b.touchable) continue;
      if (!once) search(x);
      for (int j = 0; j < n; j++) {
        const int o = around[j]; const Box &y = boxes[o];
        if (x.x0 + out.x0 > y.x1 || x.x1 + out.x1 < y.x0 || x.z0 + out.z0 > y.z1 || x.z1 + out.z1 < y.z0 || x.y0 + out.y0 > y.y1 || x.y1 + out.y1 < y.y0) continue;
        Body &q = scene[o]; const V3 d = q.cf.p - b.cf.p; const float s = q.radius + b.radius + r;
        if (dot(d, d) >= s * s) continue;
        if (b.solid && q.solid) {
          findHits(id, o);
          if (q.mover && q.mover->asleep) {   // a bump wakes it, but only for the next step: in this one it still counts as standing still
            V3 v = m.velocity; v.y += gravity * STEP;
            if (dot(v, v) > 1 && overlap(id, o, 0.1f)) bumped.add(o);
          }
        } else if (b.touchable && q.touchable && overlap(id, o, 0.02f)) looseTouch.add({ id, o, true });
      }
    }
  }
  choose(); if (hits.count) solve();
  // Something fast turns around at the surface within this one step, and is never seen close to it. The push it got tells
  for (int i = 0; i < hits.count; i++) { const Contact &c = hits[i]; if (c.sumN > 0 && c.depth <= -NEAR && scene[c.ia].touchable && scene[c.ib].touchable) looseTouch.add({ c.ia, c.ib, true }); }

  for (int i = 0; i < movers.count; i++) {
    Mover &m = *movers[i];
    if (!m.moves()) continue;
    Body &b = scene[m.body]; V3 way = (m.velocity + m.shift) * STEP, x = toWorld(b.cf, m.middle), turning = m.spin + m.twist;
    m.shift = m.twist = {};
    float l = length(way), thin = fminf(b.half.x, fminf(b.half.y, b.half.z));
    if (l > thin && b.solid) {   // fast: look ahead, so that it cannot jump through a floor
      Hit h; struct Skip { Scene *s; int root; } skip = { &scene, b.root };
      if (raycast(x, way, h, [](int id, void *d) { Skip &k = *(Skip *)d; Body &o = (*k.s)[id]; return o.solid && o.root != k.root; }, &skip)) way = way * clampf((h.distance - thin * 0.5f) / l, 0, 1);
    }
    x += way;
    float w = length(m.spin);
    if (w > 40) { m.spin = m.spin * (40 / w); w = 40; }
    w = length(turning);
    CF c = w > 1e-4f ? orthonormal(fromAxisAngle(turning, w * STEP) * CF{ { b.cf.r[0], b.cf.r[1], b.cf.r[2], b.cf.r[3], b.cf.r[4], b.cf.r[5], b.cf.r[6], b.cf.r[7], b.cf.r[8] }, {} }) : b.cf;
    c.p = x - rotate(c, m.middle);
    b.cf = c; moved(m.body);
    if (m.flying > 0) m.flying -= STEP;
    m.velocity = m.velocity * 0.9995f; m.spin = m.spin * 0.992f;
    for (int k = 0; k < m.parts.count; k++) scene.setMotion(m.parts[k], m.velocity, m.spin);
    // Falls asleep when it has been quiet for half a second. Sleeping parts cost almost nothing
    m.calm = dot(m.velocity, m.velocity) < 0.25f && dot(m.spin, m.spin) < 0.25f ? m.calm + (m.squeezed ? STEP * 0.5f : STEP) : 0;   // squeezed parts first get time to move apart, but not for ever: some cannot
    m.squeezed = false;
    if (m.calm > 0.5f) { m.sleep(b.cf); m.velocity = m.spin = {}; for (int k = 0; k < m.parts.count; k++) scene.still(m.parts[k]); }
  }
  remember();
}

}
