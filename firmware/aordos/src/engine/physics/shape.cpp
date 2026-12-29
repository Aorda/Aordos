#include "shape.h"

namespace engine {

static float sign(float v) { return v < 0 ? -1.0f : 1.0f; }

static float box(V3 h, V3 p, V3 &n) {
  V3 q = { fabsf(p.x) - h.x, fabsf(p.y) - h.y, fabsf(p.z) - h.z };
  if (q.x <= 0 && q.y <= 0 && q.z <= 0) {
    if (q.x > q.y && q.x > q.z) { n = { sign(p.x), 0, 0 }; return q.x; }
    if (q.y > q.z) { n = { 0, sign(p.y), 0 }; return q.y; }
    n = { 0, 0, sign(p.z) }; return q.z;
  }
  V3 o = { fmaxf(q.x, 0) * sign(p.x), fmaxf(q.y, 0) * sign(p.y), fmaxf(q.z, 0) * sign(p.z) };
  float d = length(o);
  n = o * (1 / d);
  return d;
}
// Joins a distance within a slice with the distance beyond the two ends of the shape
static float extrude(float d, V3 n, float beyond, V3 end, V3 &out) {
  if (d <= 0 && beyond <= 0) { if (d > beyond) { out = n; return d; } out = end; return beyond; }
  V3 o = n * fmaxf(d, 0) + end * fmaxf(beyond, 0);
  float l = length(o);
  out = o * (1 / l);
  return l;
}
static float cylinder(V3 h, V3 p, V3 &n) {
  float r = sqrtf(p.y * p.y + p.z * p.z);
  V3 side = r > 1e-5f ? V3{ 0, p.y / r, p.z / r } : V3{ 0, 1, 0 };
  return extrude(r - h.y, side, fabsf(p.x) - h.x, { sign(p.x), 0, 0 }, n);
}
static float wedge(V3 h, V3 p, V3 &n) {
  // A triangle in Y and Z: floor, back wall, and the slope from the lower front to the upper back
  const float ay[3] = { -h.y, -h.y, h.y }, az[3] = { -h.z, h.z, h.z };
  float slope = 1 / sqrtf(h.y * h.y + h.z * h.z);
  const V3 out[3] = { { 0, -1, 0 }, { 0, 0, 1 }, { 0, h.z * slope, -h.y * slope } };
  float deepest = -1e9f; int side = 0;
  for (int i = 0; i < 3; i++) { float d = out[i].y * (p.y - ay[i]) + out[i].z * (p.z - az[i]); if (d > deepest) { deepest = d; side = i; } }
  float d = deepest; V3 m = out[side];
  if (deepest > 0) {   // outside: the nearest point of the three edges
    d = 1e9f;
    for (int i = 0; i < 3; i++) {
      int j = (i + 1) % 3;
      float ey = ay[j] - ay[i], ez = az[j] - az[i], t = clampf(((p.y - ay[i]) * ey + (p.z - az[i]) * ez) / (ey * ey + ez * ez), 0, 1);
      float vy = p.y - ay[i] - ey * t, vz = p.z - az[i] - ez * t, l = sqrtf(vy * vy + vz * vz);
      if (l < d) { d = l; m = l > 1e-5f ? V3{ 0, vy / l, vz / l } : out[i]; }
    }
  }
  return extrude(d, m, fabsf(p.x) - h.x, { sign(p.x), 0, 0 }, n);
}
struct Plane { V3 n; float d; };   // inside where dot(n, p) <= d
static int planes(const Body &b, Plane *o) {
  V3 h = b.half; int k = 0;
  o[k++] = { { 0, -1, 0 }, h.y };
  if (b.shape == WEDGE) {
    o[k++] = { { -1, 0, 0 }, h.x }; o[k++] = { { 1, 0, 0 }, h.x }; o[k++] = { { 0, 0, 1 }, h.z };
    o[k++] = { unit({ 0, h.z, -h.y }), 0 };
  } else {                         // corner wedge: its high corner is at +X, -Z
    o[k++] = { { 1, 0, 0 }, h.x }; o[k++] = { { 0, 0, -1 }, h.z };
    V3 a = unit({ -h.y, h.x, 0 }), c = unit({ 0, h.z, h.y });
    o[k++] = { a, dot(a, { -h.x, -h.y, 0 }) }; o[k++] = { c, dot(c, { 0, -h.y, h.z }) };
  }
  return k;
}

float distanceTo(const Body &b, V3 p, V3 &n) {
  switch (b.shape) {
    case BALL: { float l = length(p); n = l > 1e-5f ? p * (1 / l) : V3{ 0, 1, 0 }; return l - b.half.x; }
    case CYLINDER: return cylinder(b.half, p, n);
    case WEDGE: return wedge(b.half, p, n);
    case CORNER_WEDGE: {   // exact at the faces, a little too close just outside sharp edges
      Plane s[6]; int c = planes(b, s); float d = -1e9f;
      for (int i = 0; i < c; i++) { float e = dot(s[i].n, p) - s[i].d; if (e > d) { d = e; n = s[i].n; } }
      return d;
    }
    default: return box(b.half, p, n);
  }
}

bool rayHits(const Body &b, V3 o, V3 d, float &t, V3 &normal) {
  if (b.shape == BALL) {
    float a = dot(d, d), h = dot(o, d), c = dot(o, o) - b.half.x * b.half.x, q = h * h - a * c;
    if (q < 0 || c < 0) return false;   // rays that start inside do not hit, as in Roblox
    t = (-h - sqrtf(q)) / a; normal = unit(o + d * t);
    return t >= 0 && t <= 1;
  }
  float in = -1, out = 1e9f; V3 n = {};
  auto cut = [&](V3 m, float far) {     // keeps the part of the ray behind one face
    float speed = dot(m, d), gap = far - dot(m, o);
    if (fabsf(speed) < 1e-9f) return gap >= 0;
    float at = gap / speed;
    if (speed < 0) { if (at > in) { in = at; n = m; } } else if (at < out) out = at;
    return in <= out;
  };
  if (b.shape == CYLINDER) {
    float a = d.y * d.y + d.z * d.z, h = o.y * d.y + o.z * d.z, c = o.y * o.y + o.z * o.z - b.half.y * b.half.y, q = h * h - a * c;
    if (a > 1e-12f) { if (q < 0) return false; float s = sqrtf(q); in = (-h - s) / a; out = (-h + s) / a; n = { 0, o.y + d.y * in, o.z + d.z * in }; n = unit(n); } else if (c > 0) return false;
    if (!cut({ 1, 0, 0 }, b.half.x) || !cut({ -1, 0, 0 }, b.half.x)) return false;
  } else if (b.shape == BOX) {
    if (!cut({ 1, 0, 0 }, b.half.x) || !cut({ -1, 0, 0 }, b.half.x) || !cut({ 0, 1, 0 }, b.half.y) || !cut({ 0, -1, 0 }, b.half.y) || !cut({ 0, 0, 1 }, b.half.z) || !cut({ 0, 0, -1 }, b.half.z)) return false;
  } else {
    Plane s[6]; int c = planes(b, s);
    for (int i = 0; i < c; i++) if (!cut(s[i].n, s[i].d)) return false;
  }
  if (in < 0 || in > 1 || in > out) return false;
  t = in; normal = n;
  return true;
}

}
