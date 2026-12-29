#pragma GCC optimize("O2")
// Loose parts: they fall, tumble, bounce, slide, push each other and come to rest. Parts that are joined move as one.
// Each step looks for the points where shapes touch, and then changes the speeds a little, several times in a row,
// until no point moves into another shape any more ("sequential impulses").
#include "physics.h"
#include "touch.h"

namespace engine {

static const float HEAVY = 0.7f;            // mass of one cubic stud, like Roblox's plastic
static const float FRICTION = 0.45f, BOUNCE = 0.3f, NEAR = 0.05f, AHEAD = 0.25f;   // looks this far ahead, for parts that others push during the step

static V3 turn(const float *m, V3 v) { return { m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z }; }
static V3 easeOf(const Mover &m, const CF &c, V3 v) { return rotate(c, turn(m.ease, unrotate(c, v))); }

// ---- What moves together ----
void Physics::arrange() {
  int top = scene.top();
  for (int i = 0; i < top; i++) { Body &b = scene[i]; if (b.used) b.root = b.anchored ? i : -1; }
  for (int i = 0; i < walkers.count; i++) if (walkers[i]->body >= 0) scene[walkers[i]->body].root = walkers[i]->body;
  chain.count = 0; jointsMoved = true;
  auto spread = [&] {   // from the bodies that lead, along the joints, to all others
    for (bool more = true; more;) {
      more = false;
      for (int i = 0; i < joints.count; i++) {
        Joint &j = *joints[i];
        if (!j.on || j.a < 0 || j.b < 0) continue;
        Body &a = scene[j.a], &b = scene[j.b];
        if (a.root >= 0 && b.root < 0) { b.root = a.root; chain.add({ &j, false }); more = true; }
        else if (b.root >= 0 && a.root < 0) { a.root = b.root; chain.add({ &j, true }); more = true; }
      }
    }
  };
  spread();
  for (;;) {   // of joined parts that hang on nothing, the largest leads
    int best = -1; float size = -1;
    for (int i = 0; i < joints.count; i++) { Joint &j = *joints[i]; if (!j.on || j.a < 0 || j.b < 0) continue; for (int k = 0; k < 2; k++) { int id = k ? j.b : j.a; Body &b = scene[id]; float v = b.half.x * b.half.y * b.half.z; if (b.root < 0 && v > size) { size = v; best = id; } } }
    if (best < 0) break;
    scene[best].root = best;
    spread();
  }
  for (int i = 0; i < movers.count; i++) movers[i]->keep = false;
  for (int i = 0; i < top; i++) {
    Body &b = scene[i];
    if (!b.used) { b.mover = nullptr; continue; }
    if (b.root < 0) b.root = i;
    if (b.mover && b.mover->body != i) b.mover = nullptr;
    if (b.root != i || b.anchored || b.group) { b.mover = nullptr; continue; }
    if (!b.mover) {
      Mover *m = make<Mover>();
      if (!m || !movers.add(m)) { drop(m); continue; }
      m->body = i; m->velocity = b.velocity; m->spin = b.spin; m->before = b.cf; b.mover = m;
    }
    b.mover->keep = true; b.mover->parts.count = 0;
  }
  for (int i = movers.count - 1; i >= 0; i--) if (!movers[i]->keep) { drop(movers[i]); movers.removeFast(i); }
  if (!movers.count) return;
  for (int i = 0; i < top; i++) { Body &b = scene[i]; if (b.used && !b.anchored) { b.mover = scene[b.root].mover; if (b.mover) b.mover->parts.add(i); } }
  for (int i = 0; i < movers.count; i++) weigh(*movers[i]);
}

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

// ---- Pushing and waking ----
void Physics::wake(int id) { if (Mover *m = scene[id].mover) { m->asleep = false; m->calm = 0; } }
void Physics::push(int id, V3 impulse, V3 at) {
  Mover *m = scene[id].mover;
  if (!m) return;
  const CF &c = scene[m->body].cf;
  m->velocity += impulse * (1 / m->mass);
  m->spin += easeOf(*m, c, cross(at - toWorld(c, m->middle), impulse));
  wake(id);
}
void Physics::setMotion(int id, V3 velocity, V3 spin) {
  Body &b = scene[id]; b.velocity = velocity; b.spin = spin;
  if (b.mover) { b.mover->velocity = velocity; b.mover->spin = spin; wake(id); }
}

// ---- Where shapes touch ----
void Physics::findHits(int ia, int ib) {
  Body &a = scene[ia], &b = scene[ib];
  Mover *other = b.mover && !b.mover->asleep ? b.mover : nullptr;
  // Fast parts look further ahead, so they are stopped at the surface and never end up inside
  V3 speed = other ? a.mover->velocity - other->velocity : a.mover->velocity, n; TouchPoint p[4];
  int count = touchPoints(a, b, AHEAD + length(speed) * STEP, n, p); bool touching = false;
  for (int i = 0; i < count && hits.count < 400; i++) {
    Contact c = {}; c.ia = ia; c.ib = ib; c.a = a.mover; c.b = other; c.at = p[i].at; c.n = n; c.depth = -p[i].gap;
    hits.add(c);
    if (p[i].gap < NEAR) touching = true;
  }
  if (touching && a.touchable && b.touchable) looseTouch.add({ ia, ib, true });
}

// ---- Changing the speeds so that nothing moves into anything ----
void Physics::solve() {
  auto speedAt = [&](const Contact &c) { V3 v = c.a->velocity + cross(c.a->spin, c.ra); return c.b ? v - c.b->velocity - cross(c.b->spin, c.rb) : v; };
  auto apply = [&](const Contact &c, V3 j) {
    c.a->velocity += j * (1 / c.a->mass); c.a->spin += easeOf(*c.a, scene[c.a->body].cf, cross(c.ra, j));
    if (c.b) { c.b->velocity += j * (-1 / c.b->mass); c.b->spin += easeOf(*c.b, scene[c.b->body].cf, cross(c.rb, -j)); }
  };
  auto shift = [&](const Contact &c, V3 j) {
    c.a->shift += j * (1 / c.a->mass); c.a->twist += easeOf(*c.a, scene[c.a->body].cf, cross(c.ra, j));
    if (c.b) { c.b->shift += j * (-1 / c.b->mass); c.b->twist += easeOf(*c.b, scene[c.b->body].cf, cross(c.rb, -j)); }
  };
  for (int i = 0; i < hits.count; i++) {
    Contact &c = hits[i];
    c.ra = c.at - toWorld(scene[c.a->body].cf, c.a->middle);
    if (c.b) c.rb = c.at - toWorld(scene[c.b->body].cf, c.b->middle);
    c.t1 = unit(fabsf(c.n.x) > 0.7f ? cross(c.n, { 0, 1, 0 }) : cross(c.n, { 1, 0, 0 })); c.t2 = cross(c.n, c.t1);
    auto massAlong = [&](V3 d) {
      float k = 1 / c.a->mass + dot(cross(easeOf(*c.a, scene[c.a->body].cf, cross(c.ra, d)), c.ra), d);
      if (c.b) k += 1 / c.b->mass + dot(cross(easeOf(*c.b, scene[c.b->body].cf, cross(c.rb, d)), c.rb), d);
      return 1 / k;
    };
    c.massN = massAlong(c.n); c.mass1 = massAlong(c.t1); c.mass2 = massAlong(c.t2);
    float v = dot(speedAt(c), c.n);
    // Start from the answer of the last step. That is what makes towers stand still
    for (int k = 0; k < lastHits.count; k++) {
      Contact &p = lastHits[k]; V3 d = p.at - c.at;
      if (p.sumN > 0 && ((p.ia == c.ia && p.ib == c.ib) || (p.ia == c.ib && p.ib == c.ia)) && dot(d, d) < 0.04f) { c.sumN = p.sumN; V3 f = (p.t1 * p.sum1 + p.t2 * p.sum2) * (p.ia == c.ia ? 1.0f : -1.0f); c.sum1 = dot(f, c.t1); c.sum2 = dot(f, c.t2); p.sumN = 0; break; }   // each old answer counts once
    }
    // Still apart: it may come as close as it is. Fast: bounce. Overlapping: move apart a little in every step
    c.wanted = c.depth < 0 ? c.depth / STEP : 0;
    c.apart = fminf(fmaxf(c.depth - 0.01f, 0) * 15, 12);
    if (c.depth > 0.05f) { c.a->squeezed = true; if (c.b) c.b->squeezed = true; }
    if (v < -8 && c.depth > v * STEP) c.wanted = fmaxf(c.wanted, -v * BOUNCE);
  }
  for (int i = 0; i < hits.count; i++) { const Contact &c = hits[i]; if (c.sumN > 0) apply(c, c.n * c.sumN + c.t1 * c.sum1 + c.t2 * c.sum2); }
  for (int round = 0; round < 10; round++)
    for (int k = 0; k < hits.count; k++) {
      Contact &c = hits[round & 1 ? hits.count - 1 - k : k];   // back and forth, so that no side is preferred
      V3 v = speedAt(c);
      float old = c.sum1, most = FRICTION * c.sumN;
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

void Physics::moveLoose() {
  looseTouch.count = 0;
  { List<Contact> t; t.data = lastHits.data; t.count = lastHits.count; t.room = lastHits.room;   // the last contacts become the old ones
    lastHits.data = hits.data; lastHits.count = hits.count; lastHits.room = hits.room;
    hits.data = t.data; hits.count = 0; hits.room = t.room;
    t.data = nullptr; t.count = t.room = 0; }
  if (!movers.count) { disturbed.count = 0; return; }
  for (int i = 0; i < disturbed.count; i++) {   // something moved: wake what sleeps close to it
    Body &d = scene[disturbed[i]];
    if (!d.used) continue;
    for (int k = 0; k < movers.count; k++) if (movers[k]->asleep) { V3 g = scene[movers[k]->body].cf.p - d.cf.p; float r = scene[movers[k]->body].radius + d.radius + 0.5f; if (dot(g, g) < r * r) { movers[k]->asleep = false; movers[k]->calm = 0; } }
  }
  disturbed.count = 0;
  List<int> bumped;
  bool any = false;
  for (int i = 0; i < movers.count; i++) { Mover &m = *movers[i]; m.before = scene[m.body].cf; if (!m.asleep) { m.velocity.y -= gravity * STEP; any = true; } }
  if (!any) return;

  for (int i = 0; i < movers.count; i++) {
    Mover &m = *movers[i];
    if (m.asleep) continue;
    for (int k = 0; k < m.parts.count; k++) {
      int id = m.parts[k]; Body &b = scene[id]; int close[40], n = 0; float r = b.radius + 0.1f + AHEAD + length(m.velocity) * STEP;
      if (!b.solid && !b.touchable) continue;
      near(b.cf.p.x - r, b.cf.p.z - r, b.cf.p.x + r, b.cf.p.z + r, [&](int o) {
        Body &q = scene[o];
        if (o == id || n == 40 || q.root == b.root) return;
        if (q.mover && !q.mover->asleep && q.mover < &m) return;   // that pair was already looked at from the other side
        V3 d = q.cf.p - b.cf.p; float s = q.radius + r;
        if (dot(d, d) < s * s) close[n++] = o;
      });
      for (int j = 0; j < n; j++) {
        Body &q = scene[close[j]];
        if (b.solid && q.solid) {
          findHits(id, close[j]);
          if (q.mover && q.mover->asleep) {   // a bump wakes it, but only for the next step: in this one it still counts as standing still
            V3 v = m.velocity; v.y += gravity * STEP;
            if (dot(v, v) > 1 && overlap(id, close[j], 0.1f)) bumped.add(close[j]);
          }
        } else if (b.touchable && q.touchable && overlap(id, close[j], 0.02f)) looseTouch.add({ id, close[j], true });
      }
    }
  }
  if (hits.count) solve();

  for (int i = 0; i < movers.count; i++) {
    Mover &m = *movers[i];
    if (m.asleep) continue;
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
    m.velocity = m.velocity * 0.9995f; m.spin = m.spin * 0.992f;
    for (int k = 0; k < m.parts.count; k++) { Body &p = scene[m.parts[k]]; p.velocity = m.velocity; p.spin = m.spin; }
    // Falls asleep when it has been quiet for half a second. Sleeping parts cost almost nothing
    m.calm = dot(m.velocity, m.velocity) < 0.25f && dot(m.spin, m.spin) < 0.25f ? m.calm + (m.squeezed ? STEP * 0.1f : STEP) : 0;   // squeezed parts first get time to move apart
    m.squeezed = false;
    if (m.calm > 0.5f) { m.asleep = true; m.velocity = m.spin = {}; for (int k = 0; k < m.parts.count; k++) scene[m.parts[k]].velocity = scene[m.parts[k]].spin = {}; b.drawn = b.cf; }
  }
  for (int i = 0; i < bumped.count; i++) wake(bumped[i]);
}

}
