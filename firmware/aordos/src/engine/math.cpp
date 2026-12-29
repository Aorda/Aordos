#include "math.h"

namespace engine {

CF operator*(const CF &a, const CF &b) {
  CF o;
  for (int i = 0; i < 9; i += 3)
    for (int j = 0; j < 3; j++) o.r[i + j] = a.r[i] * b.r[j] + a.r[i + 1] * b.r[3 + j] + a.r[i + 2] * b.r[6 + j];
  o.p = toWorld(a, b.p);
  return o;
}
CF inverse(const CF &c) {
  CF o = { { c.r[0], c.r[3], c.r[6], c.r[1], c.r[4], c.r[7], c.r[2], c.r[5], c.r[8] }, {} };
  o.p = -unrotate(c, c.p);
  return o;
}
CF lookAt(V3 from, V3 to, V3 up) {
  V3 back = unit(from - to);
  if (dot(back, back) < 0.5f) return at(from);
  V3 right = cross(up, back);
  if (dot(right, right) < 1e-8f) right = cross(fabsf(back.y) > 0.9f ? V3{ 0, 0, back.y > 0 ? -1.0f : 1.0f } : V3{ 0, 1, 0 }, back);   // looking straight up or down
  right = unit(right);
  return fromAxes(right, cross(back, right), back, from);
}
CF angles(float x, float y, float z) {
  float cx = cosf(x), sx = sinf(x), cy = cosf(y), sy = sinf(y), cz = cosf(z), sz = sinf(z);
  return { { cy * cz, -cy * sz, sy, cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy, sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy }, { 0, 0, 0 } };
}
void toAngles(const CF &c, float &x, float &y, float &z) {
  y = asinf(clampf(c.r[2], -1, 1));
  if (fabsf(c.r[2]) < 0.9999f) { x = atan2f(-c.r[5], c.r[8]); z = atan2f(-c.r[1], c.r[0]); }
  else { x = atan2f(c.r[3], c.r[4]); z = 0; }
}
CF fromAxisAngle(V3 a, float angle) {
  a = unit(a);
  float c = cosf(angle), s = sinf(angle), t = 1 - c;
  return { { t * a.x * a.x + c, t * a.x * a.y - s * a.z, t * a.x * a.z + s * a.y,
             t * a.x * a.y + s * a.z, t * a.y * a.y + c, t * a.y * a.z - s * a.x,
             t * a.x * a.z - s * a.y, t * a.y * a.z + s * a.x, t * a.z * a.z + c }, { 0, 0, 0 } };
}

struct Q { float w, x, y, z; };
static Q toQ(const CF &c) {
  const float *r = c.r;
  float t = r[0] + r[4] + r[8];
  if (t > 0) { float s = sqrtf(t + 1) * 2; return { s / 4, (r[7] - r[5]) / s, (r[2] - r[6]) / s, (r[3] - r[1]) / s }; }
  if (r[0] > r[4] && r[0] > r[8]) { float s = sqrtf(1 + r[0] - r[4] - r[8]) * 2; return { (r[7] - r[5]) / s, s / 4, (r[1] + r[3]) / s, (r[2] + r[6]) / s }; }
  if (r[4] > r[8]) { float s = sqrtf(1 + r[4] - r[0] - r[8]) * 2; return { (r[2] - r[6]) / s, (r[1] + r[3]) / s, s / 4, (r[5] + r[7]) / s }; }
  float s = sqrtf(1 + r[8] - r[0] - r[4]) * 2;
  return { (r[3] - r[1]) / s, (r[2] + r[6]) / s, (r[5] + r[7]) / s, s / 4 };
}
CF mix(const CF &a, const CF &b, float t) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  Q p = toQ(a), q = toQ(b);
  float d = p.w * q.w + p.x * q.x + p.y * q.y + p.z * q.z, u = 1 - t, v = t;
  if (d < 0) { d = -d; q = { -q.w, -q.x, -q.y, -q.z }; }
  if (d < 0.9995f) { float o = acosf(d), s = 1 / sinf(o); u = sinf(u * o) * s; v = sinf(v * o) * s; }
  Q o = { p.w * u + q.w * v, p.x * u + q.x * v, p.y * u + q.y * v, p.z * u + q.z * v };
  float n = 1 / sqrtf(o.w * o.w + o.x * o.x + o.y * o.y + o.z * o.z);
  o = { o.w * n, o.x * n, o.y * n, o.z * n };
  CF c = { { 1 - 2 * (o.y * o.y + o.z * o.z), 2 * (o.x * o.y - o.w * o.z), 2 * (o.x * o.z + o.w * o.y),
             2 * (o.x * o.y + o.w * o.z), 1 - 2 * (o.x * o.x + o.z * o.z), 2 * (o.y * o.z - o.w * o.x),
             2 * (o.x * o.z - o.w * o.y), 2 * (o.y * o.z + o.w * o.x), 1 - 2 * (o.x * o.x + o.y * o.y) }, lerp(a.p, b.p, t) };
  return c;
}
CF orthonormal(const CF &c) {
  V3 z = unit(c.back()), x = unit(cross(c.up(), z));
  return fromAxes(x, cross(z, x), z, c.p);
}

}
