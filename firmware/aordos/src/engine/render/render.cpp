#pragma GCC optimize("O3")
#include "render.h"
#include <algorithm>
#include <string.h>
#include "../../hw/hw.h"
#include "../scene/shapes.h"

namespace engine {
namespace render {

// The picture is stored in the screen's order: one line in memory is one column of the picture, from
// bottom to top. So "along" a line means up on the screen, and "across" lines means to the right.
static const int LINE = hw::H3, LINES = hw::W3;
static const float NEAR = 0.5f;

static uint16_t *depth = nullptr, *picture = nullptr;
Stats stats;
struct Item { float key; int id; };
static Item *items = nullptr; static int itemRoom = 0;

bool begin() {
  if (depth) return true;
  prepareShapes();
  depth = (uint16_t *)hw::fastAlloc(LINE * LINES * 2);
  return depth != nullptr;
}
void end() {
  hw::fastFree(depth); depth = nullptr;
  giveBack(items, itemRoom * sizeof(Item)); items = nullptr; itemRoom = 0;
}

struct Corner { float along, across, near; };   // near: NEAR / distance, 1 at the front

// Fills a flat face with corners in order. Depth is 1 / distance, which is exact along straight lines.
static void fill(const Corner *p, int n, uint16_t color) {
  float a0 = 1e9f, a1 = -1e9f;
  for (int i = 0; i < n; i++) { a0 = std::min(a0, p[i].across); a1 = std::max(a1, p[i].across); }
  int first = std::max(0, (int)ceilf(a0 - 0.5f)), last = std::min(LINES - 1, (int)ceilf(a1 - 0.5f) - 1);
  if (first > last) return;
  // How the depth changes along and across, from the widest of the triangles in this face
  float bx = 0, by = 0, bz = 0, best = 0;
  for (int i = 1; i + 1 < n; i++) {
    float ux = p[i].along - p[0].along, uy = p[i].across - p[0].across, uz = p[i].near - p[0].near;
    float vx = p[i + 1].along - p[0].along, vy = p[i + 1].across - p[0].across, vz = p[i + 1].near - p[0].near, d = ux * vy - vx * uy;
    if (fabsf(d) > fabsf(best)) { best = d; bx = uz * vy - vz * uy; by = vz * ux - uz * vx; }
  }
  if (fabsf(best) < 1e-3f) return;
  bx /= best; by /= best; bz = p[0].near;
  const float SCALE = 65535.0f * 65536.0f;
  int32_t step = (int32_t)clampf(bx * SCALE, -2.1e9f, 2.1e9f);
  for (int l = first; l <= last; l++) {
    float c = l + 0.5f, lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < n; i++) {
      const Corner &a = p[i], &b = p[i + 1 == n ? 0 : i + 1];
      if ((a.across <= c) != (b.across <= c)) { float x = a.along + (c - a.across) * (b.along - a.along) / (b.across - a.across); lo = std::min(lo, x); hi = std::max(hi, x); }
    }
    int from = std::max(0, (int)ceilf(lo - 0.5f)), to = std::min(LINE - 1, (int)ceilf(hi - 0.5f) - 1), k = to - from + 1;
    if (k <= 0) continue;
    stats.pixels += k;
    uint32_t z = (uint32_t)clampf((bz + bx * (from + 0.5f - p[0].along) + by * (c - p[0].across)) * SCALE, 0, 4.29e9f);
    uint16_t *d = depth + l * LINE + from, *q = picture + l * LINE + from;
    do { uint16_t near = z >> 16; if (near > *d) { *d = near; *q = color; } d++; q++; z += step; } while (--k);
  }
}

static float focus;   // how many pixels one stud is at distance 1
static inline Corner toScreen(V3 v) { float near = 1 / v.z; return { LINE * 0.5f + v.y * focus * near, LINES * 0.5f + v.x * focus * near, near * NEAR }; }

// A face that may reach behind the camera. Points are in camera space, with z pointing away from the viewer.
static void face(const V3 *v, int n, uint16_t color) {
  Corner out[10]; int k = 0;
  for (int i = 0; i < n; i++) {
    const V3 &a = v[i], &b = v[i + 1 == n ? 0 : i + 1];
    bool in = a.z >= NEAR;
    if (in) out[k++] = toScreen(a);
    if (in != (b.z >= NEAR)) out[k++] = toScreen(lerp(a, b, (NEAR - a.z) / (b.z - a.z)));
  }
  if (k >= 3) { fill(out, k, color); stats.faces++; }
}

static V3 sun, ambient, bright;
static inline uint16_t shade(Rgb c, float toSun) {
  float s = std::max(0.0f, toSun);
  int r = std::min(255.0f, c.r * (ambient.x + bright.x * s)), g = std::min(255.0f, c.g * (ambient.y + bright.y * s)), b = std::min(255.0f, c.b * (ambient.z + bright.z * s));
  return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
}

static void drawBox(const Body &b, V3 c, V3 x, V3 y, V3 z) {   // centre and half edges in camera space
  static const uint8_t SIDE[6][4] = { { 1, 3, 7, 5 }, { 0, 4, 6, 2 }, { 2, 6, 7, 3 }, { 0, 1, 5, 4 }, { 4, 5, 7, 6 }, { 0, 2, 3, 1 } };
  V3 p[8], low = c - z, high = c + z, xy = x + y, yx = x - y;
  p[0] = low - xy; p[1] = low + yx; p[2] = low - yx; p[3] = low + xy; p[4] = high - xy; p[5] = high + yx; p[6] = high - yx; p[7] = high + xy;
  Corner s[8]; bool whole = true;
  for (V3 &v : p) if (v.z < NEAR) { whole = false; break; }
  if (whole) for (int i = 0; i < 8; i++) s[i] = toScreen(p[i]);
  const V3 *axes[3] = { &x, &y, &z };
  V3 world[3] = { b.drawn.right(), b.drawn.up(), b.drawn.back() };
  for (int i = 0; i < 3; i++) {
    float toward = dot(*axes[i], c), own = dot(*axes[i], *axes[i]), light = dot(world[i], sun);
    int side = toward + own < 0 ? 0 : own - toward < 0 ? 1 : -1;   // at most one of two opposite sides can be seen
    if (side < 0) continue;
    const uint8_t *q = SIDE[i * 2 + side];
    uint16_t color = shade(b.color, side ? -light : light);
    if (whole) { Corner f[4] = { s[q[0]], s[q[1]], s[q[2]], s[q[3]] }; fill(f, 4, color); stats.faces++; }
    else { V3 f[4] = { p[q[0]], p[q[1]], p[q[2]], p[q[3]] }; face(f, 4, color); }
  }
}

static void drawMesh(const Body &b, V3 c, V3 x, V3 y, V3 z) {
  const Mesh &m = meshOf(b.shape);
  V3 p[80];
  for (int i = 0; i < m.cornerCount; i++) p[i] = c + x * m.corners[i].x + y * m.corners[i].y + z * m.corners[i].z;
  V3 per = { 1 / b.half.x, 1 / b.half.y, 1 / b.half.z };   // stretching a shape turns its faces the other way
  for (int i = 0; i < m.faceCount; i++) {
    const Face &f = m.faces[i];
    V3 v[8]; for (int k = 0; k < f.count; k++) v[k] = p[f.corner[k]];
    if (dot(cross(v[1] - v[0], v[2] - v[0]), v[0]) <= 0) continue;   // seen from behind (z is mirrored here)
    V3 n = unit({ f.normal.x * per.x, f.normal.y * per.y, f.normal.z * per.z });
    face(v, f.count, shade(b.color, dot(rotate(b.drawn, n), sun)));
  }
}

static void clear(const Light &light) {
  alignas(4) uint16_t line[LINE];
  for (int i = 0; i < LINE; i++) {
    float t = (float)i / LINE;   // from the bottom up
    int r = light.skyBottom.r + (light.skyTop.r - light.skyBottom.r) * t, g = light.skyBottom.g + (light.skyTop.g - light.skyBottom.g) * t, b = light.skyBottom.b + (light.skyTop.b - light.skyBottom.b) * t;
    line[i] = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
  }
  for (int l = 0; l < LINES; l++) memcpy(picture + l * LINE, line, sizeof line);
  memset(depth, 0, LINE * LINES * 2);
}

static float focusOf(const View &v) { return LINE * 0.5f / tanf(v.fov * (float)M_PI / 360); }

void draw(Scene &scene) {
  uint32_t t0 = hw::micros();
  picture = hw::picture3d();
  stats = {};
  clear(scene.light);
  focus = focusOf(scene.view);
  sun = unit(scene.light.sun); ambient = scene.light.ambient; bright = scene.light.bright;

  if (itemRoom < scene.count()) {
    giveBack(items, itemRoom * sizeof(Item));
    itemRoom = scene.count() + 64;
    items = (Item *)take(itemRoom * sizeof(Item));
    if (!items) { itemRoom = 0; return; }
  }
  const CF &cam = scene.view.cf;
  V3 right = cam.right(), up = cam.up(), ahead = -cam.back();
  float sideX = LINES * 0.5f / focus, sideY = LINE * 0.5f / focus;   // slopes of the edges of the view
  float wideX = sqrtf(1 + sideX * sideX), wideY = sqrtf(1 + sideY * sideY);
  int n = 0;
  for (int id = 0, top = scene.top(); id < top; id++) {
    Body &b = scene[id];
    if (!b.used || !b.visible || b.transparency > 250) continue;
    V3 d = b.drawn.p - cam.p;
    float z = dot(d, ahead), r = b.radius;
    if (z < -r || fabsf(dot(d, right)) > z * sideX + r * wideX || fabsf(dot(d, up)) > z * sideY + r * wideY) continue;
    if (z > r && r * focus < z * 0.3f) continue;   // smaller than a pixel
    items[n++] = { r > 40 ? 1e6f + z : z, id };    // near things first; floors last, because most of them is hidden
  }
  std::sort(items, items + n, [](const Item &a, const Item &b) { return a.key < b.key; });
  uint32_t t1 = hw::micros();
  for (int i = 0; i < n; i++) {
    const Body &b = scene[items[i].id];
    V3 d = b.drawn.p - cam.p;
    auto see = [&](V3 v) { return V3{ dot(v, right), dot(v, up), dot(v, ahead) }; };
    V3 c = see(d), x = see(b.drawn.right()) * b.half.x, y = see(b.drawn.up()) * b.half.y, z = see(b.drawn.back()) * b.half.z;
    if (b.shape == BOX) drawBox(b, c, x, y, z); else drawMesh(b, c, x, y, z);
  }
  stats.drawn = n; stats.sortUs = t1 - t0; stats.drawUs = hw::micros() - t1;
}

bool project(const View &view, V3 point, float &x, float &y, float &dist) {
  V3 d = point - view.cf.p;
  float f = focusOf(view) * 2, z = -dot(d, view.cf.back());
  dist = z;
  if (z < 0.01f) return false;
  x = hw::W * 0.5f + dot(d, view.cf.right()) * f / z; y = hw::H * 0.5f - dot(d, view.cf.up()) * f / z;
  return true;
}
V3 ray(const View &view, float x, float y) {
  float f = focusOf(view) * 2;
  return unit(view.cf.right() * ((x - hw::W * 0.5f) / f) + view.cf.up() * ((hw::H * 0.5f - y) / f) - view.cf.back());
}

}
}
