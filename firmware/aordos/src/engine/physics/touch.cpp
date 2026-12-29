#pragma GCC optimize("O2")
#include "touch.h"
#include "../scene/shapes.h"
#include "shape.h"

namespace engine {

static bool round(const Body &b) { return b.shape == BALL || b.shape == CYLINDER; }

// How far a shape reaches in a direction, from its middle
static float reach(const Body &b, V3 dir) {
  V3 d = unrotate(b.cf, dir), h = b.half;
  switch (b.shape) {
    case BOX: return fabsf(d.x) * h.x + fabsf(d.y) * h.y + fabsf(d.z) * h.z;
    case BALL: return h.x * length(d);
    case CYLINDER: return fabsf(d.x) * h.x + h.y * sqrtf(d.y * d.y + d.z * d.z);
    default: { const Mesh &m = meshOf(b.shape); float best = -1e9f; for (int i = 0; i < m.cornerCount; i++) { V3 c = m.corners[i]; best = fmaxf(best, d.x * c.x * h.x + d.y * c.y * h.y + d.z * c.z * h.z); } return best; }
  }
}

struct Side { V3 p[12]; int n; V3 normal; };   // 1 point for a ball, 2 for the side of a cylinder, otherwise a flat face
static Side sideToward(const Body &b, V3 dir) {
  Side s; V3 d = unrotate(b.cf, dir), h = b.half; s.n = 0;
  auto add = [&](V3 v) { s.p[s.n++] = toWorld(b.cf, v); };
  if (b.shape == BOX) {
    float x = fabsf(d.x), y = fabsf(d.y), z = fabsf(d.z);
    if (x >= y && x >= z) { float e = d.x < 0 ? -1 : 1; s.normal = { e, 0, 0 }; add({ e * h.x, -h.y, -e * h.z }); add({ e * h.x, h.y, -e * h.z }); add({ e * h.x, h.y, e * h.z }); add({ e * h.x, -h.y, e * h.z }); }
    else if (y >= z) { float e = d.y < 0 ? -1 : 1; s.normal = { 0, e, 0 }; add({ -e * h.x, e * h.y, -h.z }); add({ -e * h.x, e * h.y, h.z }); add({ e * h.x, e * h.y, h.z }); add({ e * h.x, e * h.y, -h.z }); }
    else { float e = d.z < 0 ? -1 : 1; s.normal = { 0, 0, e }; add({ -h.x, -e * h.y, e * h.z }); add({ h.x, -e * h.y, e * h.z }); add({ h.x, e * h.y, e * h.z }); add({ -h.x, e * h.y, e * h.z }); }
  } else if (b.shape == BALL) { s.normal = unit(d); add(s.normal * h.x); }
  else if (b.shape == CYLINDER) {
    float l = sqrtf(d.y * d.y + d.z * d.z), e = d.x < 0 ? -1 : 1;
    if (fabsf(d.x) > l * 3) { s.normal = { e, 0, 0 }; for (int i = 0; i < 8; i++) { float a = i * (float)M_PI / 4 * e; add({ e * h.x, h.y * cosf(a), h.y * sinf(a) }); } }
    else { s.normal = { 0, d.y / l, d.z / l }; V3 r = s.normal * h.y; add({ -h.x, r.y, r.z }); add({ h.x, r.y, r.z }); }
  } else {
    const Mesh &m = meshOf(b.shape); float best = -1e9f; const Face *f = nullptr;
    for (int i = 0; i < m.faceCount; i++) { V3 n = m.faces[i].normal; n = unit({ n.x / h.x, n.y / h.y, n.z / h.z }); float v = dot(n, d); if (v > best) { best = v; f = &m.faces[i]; s.normal = n; } }
    for (int i = 0; i < f->count; i++) { V3 c = m.corners[f->corner[i]]; add({ c.x * h.x, c.y * h.y, c.z * h.z }); }
  }
  s.normal = rotate(b.cf, s.normal);
  return s;
}

// The parts of one side that lie over the other: cuts it along each edge
static int cut(const Side &what, const Side &by, V3 *out) {
  V3 list[24]; int n = what.n;
  for (int i = 0; i < n; i++) out[i] = what.p[i];
  for (int e = 0; e < by.n && n; e++) {
    V3 a = by.p[e], in = cross(by.normal, by.p[(e + 1) % by.n] - a); int k = 0;
    if (n == 1) { if (dot(out[0] - a, in) < -0.02f * length(in)) n = 0; continue; }
    for (int i = 0; i < (n == 2 ? 1 : n) && k < 22; i++) {
      V3 p = out[i], q = out[(i + 1) % n]; float dp = dot(p - a, in), dq = dot(q - a, in);
      if (dp >= 0) list[k++] = p;
      if ((dp >= 0) != (dq >= 0)) list[k++] = lerp(p, q, dp / (dp - dq));
      if (n == 2 && dq >= 0) list[k++] = q;
    }
    n = k; for (int i = 0; i < n; i++) out[i] = list[i];
  }
  return n;
}

int touchPoints(const Body &a, const Body &b, float margin, V3 &n, TouchPoint out[4]) {
  V3 between = a.cf.p - b.cf.p; float best = -1e9f; bool flat = true;
  auto look = [&](V3 d, float bonus, bool isFlat) {   // d: unit, from B to A
    float gap = dot(d, between) - reach(b, d) - reach(a, -d);
    if (gap > best + bonus) { best = gap; n = d; flat = isFlat; }
    return gap <= margin;
  };
  auto axes = [&](const Body &s, V3 *o) { o[0] = s.cf.right(); o[1] = s.cf.up(); o[2] = s.cf.back(); };
  // Directions worth trying: the faces of both, towards the nearest point for round shapes, and across pairs of edges
  for (int k = 0; k < 2; k++) {
    const Body &s = k ? a : b, &o = k ? b : a; float sign = k ? -1 : 1;
    if (s.shape == BOX || s.shape == CYLINDER) {
      V3 x[3]; axes(s, x);
      for (int i = 0; i < (s.shape == BOX ? 3 : 1); i++) if (!look(dot(x[i], between) < 0 ? -x[i] : x[i], 0, true)) return 0;
    } else if (s.shape != BALL) {
      const Mesh &m = meshOf(s.shape); V3 h = s.half;
      for (int i = 0; i < m.faceCount; i++) { V3 f = m.faces[i].normal; if (!look(rotate(s.cf, unit({ f.x / h.x, f.y / h.y, f.z / h.z })) * sign, 0, true)) return 0; }
    }
    if (round(s)) {   // from the other shape's surface to the middle of this round one
      V3 m; distanceTo(o, toObject(o.cf, s.cf.p), m);
      if (!look(rotate(o.cf, m) * -sign, 0, true)) return 0;
      if (s.shape == CYLINDER && o.shape != BALL) {
        V3 x[3], own = s.cf.right(); axes(o, x);
        for (int i = 0; i < (o.shape == CYLINDER ? 1 : 3); i++) { V3 c = cross(own, x[i]); float l = length(c); if (l < 0.05f) continue; c = c * (1 / l); if (!look(dot(c, between) < 0 ? -c : c, 0.005f, o.shape == CYLINDER)) return 0; }
      }
    }
  }
  if (!round(a) && !round(b)) {
    V3 x[3], y[3]; axes(a, x); axes(b, y);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { V3 c = cross(x[i], y[j]); float l = length(c); if (l < 0.05f) continue; c = c * (1 / l); if (!look(dot(c, between) < 0 ? -c : c, 0.01f, false)) return 0; }
  }

  Side sa = sideToward(a, -n), sb = sideToward(b, n);
  if (!flat && sa.n >= 3 && sb.n >= 3 && dot(sa.normal, n) > -0.98f && dot(sb.normal, n) < 0.98f) {
    // Two edges cross: they touch in one point. Take the edge of each side that lies deepest
    auto edge = [&](const Side &s, V3 d, V3 &p, V3 &q) { float deep = -1e9f; for (int i = 0; i < s.n; i++) { V3 u = s.p[i], v = s.p[(i + 1) % s.n]; float w = dot(u + v, d); if (w > deep) { deep = w; p = u; q = v; } } };
    V3 p = {}, q = {}, r = {}, s = {}; edge(sa, -n, p, q); edge(sb, n, r, s);
    V3 u = q - p, v = s - r, w = p - r; float uu = dot(u, u), uv = dot(u, v), vv = dot(v, v), uw = dot(u, w), vw = dot(v, w), den = uu * vv - uv * uv;
    float t = den > 1e-6f ? clampf((uv * vw - vv * uw) / den, 0, 1) : 0.5f, k = clampf((uv * t + vw) / vv, 0, 1);
    out[0] = { (p + u * t + r + v * k) * 0.5f, best };
    return 1;
  }
  // The flatter side is the table, the other one lies on it
  bool onB = sb.n >= 3 && (sa.n < 3 || dot(sb.normal, n) >= -dot(sa.normal, n) - 0.01f);
  const Side &table = onB ? sb : sa, &lies = onB ? sa : sb;
  V3 p[24]; int k = 0; TouchPoint all[24]; int count = 0;
  if (table.n >= 3) {
    k = cut(lies, table, p);
    if (dot(table.normal, n) * (onB ? 1 : -1) > 0.9f) n = table.normal * (onB ? 1.0f : -1.0f);
    for (int i = 0; i < k; i++) { float gap = dot(p[i] - table.p[0], table.normal); bool twice = false; V3 q = p[i] - table.normal * (gap * 0.5f);
      for (int j = 0; j < count && !twice; j++) { V3 d = all[j].at - q; twice = dot(d, d) < 0.0025f; }
      if (gap < margin && !twice) all[count++] = { q, gap }; }
  }
  if (!count) {   // two round shapes, or sides that do not lie over each other
    V3 mid = {}; for (int i = 0; i < lies.n; i++) mid += lies.p[i] * (1.0f / lies.n);
    if (lies.n == 2 && table.n == 2) {   // two cylinders: where their lines come closest
      V3 u = lies.p[1] - lies.p[0], v = table.p[1] - table.p[0], w = lies.p[0] - table.p[0]; float uu = dot(u, u), uv = dot(u, v), vv = dot(v, v), den = uu * vv - uv * uv;
      mid = lies.p[0] + u * (den > 1e-4f ? clampf((uv * dot(v, w) - vv * dot(u, w)) / den, 0, 1) : 0.5f);
    }
    out[0] = { mid, best };
    return 1;
  }
  if (count <= 4) { for (int i = 0; i < count; i++) out[i] = all[i]; return count; }
  // Four points are enough to stand on: the deepest, the one farthest from it, and the farthest on both sides of that line
  int i0 = 0, i1 = 0, i2 = 0, i3 = 0; float far = -1, most = 0, least = 0;
  for (int i = 1; i < count; i++) if (all[i].gap < all[i0].gap) i0 = i;
  for (int i = 0; i < count; i++) { V3 d = all[i].at - all[i0].at; float l = dot(d, d); if (l > far) { far = l; i1 = i; } }
  V3 across = cross(n, all[i1].at - all[i0].at);
  for (int i = 0; i < count; i++) { float s = dot(all[i].at - all[i0].at, across); if (s > most) { most = s; i2 = i; } if (s < least) { least = s; i3 = i; } }
  int c = 0; out[c++] = all[i0]; out[c++] = all[i1]; if (most > 0) out[c++] = all[i2]; if (least < 0) out[c++] = all[i3];
  return c;
}

}
