// What would textures, lamps, see-through parts and meshes cost on the GIGA?
// Draws the same courtyard in several ways, with the memory layout of Aordos's engine, and measures each.
// Over USB: any text line gives the results, "shot N" gives picture N (400x240, 16-bit colour, screen order).
#pragma GCC optimize("O3", "no-tree-loop-distribute-patterns", "no-strict-aliasing", "no-math-errno", "no-trapping-math")
#include <Arduino.h>
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "dsi.h"
#undef abs
#undef round
#undef min
#undef max
#include <algorithm>
#include <math.h>

Arduino_H7_Video Display(480, 800, GigaDisplayShield);
static const int W = 400, H = 240;
static uint16_t *const pic = (uint16_t *)0x30000000;      // second fast bank, as in Aordos
alignas(32) static uint16_t depth[W * H];                 // main fast memory, as in Aordos
static char results[40][150]; static int lines = 0;
#define NOTE(...) snprintf(results[lines++], 150, __VA_ARGS__)

struct V { float x, y, z; };
static inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline V operator*(V a, float f) { return { a.x * f, a.y * f, a.z * f }; }
static inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static inline V unit(V a) { return a * (1 / sqrtf(dot(a, a))); }

// ---- Textures: 64 x 64, with smaller copies for far away ----
struct Texture { uint16_t *level[7]; };
enum { STUDS, BRICK, WOOD, GRASS, PICTURE, KINDS };
static Texture slowTex[KINDS], fastTex[KINDS]; static uint16_t fastRoom[2][5462];
static uint32_t seed = 7; static float noise() { seed = seed * 1664525 + 1013904223; return (seed >> 16) / 65536.0f; }
static uint16_t rgb(float r, float g, float b) { auto c = [](float v) { return std::max(0.0f, std::min(1.0f, v)); }; return (int)(c(r) * 31.9f) << 11 | (int)(c(g) * 63.9f) << 5 | (int)(c(b) * 31.9f); }
static void makeTexture(int kind, Texture &t, uint16_t *room) {
  static float px[64 * 64][3]; seed = 7 + kind;
  for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
    float l = 0.8f, *o = px[y * 64 + x], r = 1, g = 1, b = 1;
    if (kind == STUDS) { float dx = (x & 31) - 15.5f, dy = (y & 31) - 15.5f, d = sqrtf(dx * dx + dy * dy); l = d < 9 ? 0.86f : d < 11 ? (dx - dy < 0 ? 0.98f : 0.6f) : 0.78f; }
    if (kind == BRICK) { int row = y / 16, sx = (x + (row & 1) * 16) & 31; bool gap = (y & 15) < 2 || sx < 2; l = gap ? 0.55f : 0.72f + 0.18f * sinf(row * 7.3f + ((x + (row & 1) * 16) / 32 & 1) * 2.1f) * 0.5f + noise() * 0.12f; if (gap) r = g = b = 1.0f; else { g = 0.72f; b = 0.62f; } }
    if (kind == WOOD) { bool gap = (x & 15) < 1; l = gap ? 0.4f : 0.72f + 0.14f * sinf(x * 1.9f + sinf(y * 0.13f) * 2) + noise() * 0.06f; g = 0.78f; b = 0.55f; }
    if (kind == GRASS) { l = 0.62f + noise() * 0.34f; r = 0.75f; b = 0.6f; }
    if (kind == PICTURE) { float dx = x - 31.5f, dy = y - 31.5f, d = sqrtf(dx * dx + dy * dy); r = 0.15f; g = 0.35f; b = 0.8f; l = 1; if (d < 26) { r = 1; g = 0.82f; b = 0.1f; } if (d < 26 && ((fabsf(dx) > 7 && fabsf(dx) < 12 && dy > 3 && dy < 13) || (d > 15 && d < 19 && dy < -3))) { r = g = b = 0.1f; } }
    o[0] = r * l; o[1] = g * l; o[2] = b * l;
  }
  int n = 64;
  for (int k = 0; k < 7; k++, n /= 2) {
    t.level[k] = room; for (int i = 0; i < n * n; i++) *room++ = rgb(px[i][0], px[i][1], px[i][2]);
    for (int y = 0; y < n / 2; y++) for (int x = 0; x < n / 2; x++) for (int c = 0; c < 3; c++) { const int a = y * 2 * n + x * 2; const float m = (px[a][c] + px[a + 1][c] + px[a + n][c] + px[a + n + 1][c]) / 4; px[y * n / 2 + x][c] = m; }
  }
}

// ---- Drawing ----
template <int BITS> static inline uint32_t usat(int32_t x) { uint32_t r; asm("usat %0, %1, %2" : "=r"(r) : "I"(BITS), "r"(x)); return r; }
struct Corner { float along, across, near; };
struct Lamp { V at; float r, g, b, reach; };   // in camera space while drawing
static Lamp lamps[8]; static int lampCount = 0;
static const float FOCUS = 120 / 0.7002f, NEAR = 0.5f;      // 70 degrees, as in Roblox
static uint32_t pixels, faces; static float cross2[2][W];
static V sunSeen; static const V SUN = { 0.37f, 0.84f, 0.4f };

static int edges(const Corner *p, int n, int &first, int &last) {
  float a0 = 1e9f, a1 = -1e9f;
  for (int i = 0; i < n; i++) { a0 = std::min(a0, p[i].across); a1 = std::max(a1, p[i].across); }
  first = std::max(0, (int)ceilf(a0 - 0.5f)); last = std::min(W - 1, (int)ceilf(a1 - 0.5f) - 1);
  for (int i = 0; i < n; i++) {
    const Corner *a = &p[i], *b = &p[i + 1 == n ? 0 : i + 1]; const int back = a->across > b->across; if (back) std::swap(a, b);
    const int l0 = std::max(first, (int)ceilf(a->across - 0.5f)), l1 = std::min(last, (int)ceilf(b->across - 0.5f) - 1); if (l0 > l1) continue;
    const float slope = (b->along - a->along) / (b->across - a->across), x0 = a->along + (0.5f - a->across) * slope;
    for (int l = l0; l <= l1; l++) cross2[back][l] = x0 + l * slope;
  }
  return first <= last;
}
static inline uint32_t hiddenHalves(uint32_t old, uint32_t a) { uint32_t r; asm("usub16 %0, %1, %2\n\tsel %0, %3, %4" : "=&r"(r) : "r"(old), "r"(a), "r"(0xFFFFFFFF), "r"(0) : "cc"); return r; }
// The engine's own loop for flat faces, for comparison
static inline void runFlat(uint16_t *d, uint16_t *q, int n, uint32_t z, int32_t step, uint16_t color) {
  if ((uintptr_t)d & 2) { if ((z >> 16) > *d) { *d = z >> 16; *q = color; } d++; q++; z += step; n--; }
  const uint32_t two = color | color << 16;
  for (; n >= 2; n -= 2, d += 2, q += 2) {
    uint32_t a = z >> 16; z += step; a |= z & 0xFFFF0000; z += step; const uint32_t h = hiddenHalves(*(uint32_t *)d, a);
    if (!h) { *(uint32_t *)d = a; *(uint32_t *)q = two; } else if (!(h & 0xFFFF)) { *d = a; *q = color; } else if (!(h >> 16)) { d[1] = a >> 16; q[1] = color; }
  }
  if (n > 0 && (z >> 16) > *d) { *d = z >> 16; *q = color; }
}
static uint32_t toDepth(float v) { return (uint32_t)std::max(0.0f, std::min(4.29e9f, v * 65535.0f * 65536.0f)); }
static inline Corner toScreen(V v) { const float n = 1 / v.z; return { H * 0.5f + v.y * FOCUS * n, W * 0.5f + v.x * FOCUS * n, n * NEAR }; }

// A flat face in camera space. tex: with a texture, whose directions u and v are given in texels per stud.
// lamps: light is worked out every 16 pixels and blended in between. alpha: 32 = solid
struct Look { const Texture *tex; V u, v, from; float r, g, b; bool lamps; int alpha; };
static void drawFace(const V *v, int count, V normal, const Look &k) {
  Corner p[10]; int n = 0;
  for (int i = 0; i < count; i++) { const V &a = v[i], &b = v[i + 1 == count ? 0 : i + 1]; const bool in = a.z >= NEAR; if (in) p[n++] = toScreen(a); if (in != (b.z >= NEAR)) p[n++] = toScreen(a + (b - a) * ((NEAR - a.z) / (b.z - a.z))); }
  int first, last; if (n < 3 || !edges(p, n, first, last)) return;
  faces++;
  const float away = dot(normal, v[0]); if (away >= -1e-4f) return;
  // 1 / distance along the screen: (normal . direction) / away
  const V m = normal * (1 / away); const float stepNear = m.y / FOCUS;
  const float toSun = std::max(0.0f, dot(normal, sunSeen)), base = k.lamps ? 0.34f + 0.16f * toSun : 0.55f + 0.5f * toSun;   // it is evening when the lamps are on
  const float r0 = k.r * base, g0 = k.g * base, b0 = k.b * base;
  uint16_t flat = rgb(r0, g0, b0);
  struct Near { V at; float high, r, g, b, per; } close[8]; int closeCount = 0;
  if (k.lamps) for (int i = 0; i < lampCount; i++) { const float h = dot(normal, lamps[i].at - v[0]); if (h > 0 && h < lamps[i].reach) close[closeCount++] = { lamps[i].at, h, lamps[i].r * k.r, lamps[i].g * k.g, lamps[i].b * k.b, 1 / (lamps[i].reach * lamps[i].reach) }; }
  const float uo = dot(k.u, k.from), vo = dot(k.v, k.from);
  for (int l = first; l <= last; l++) {
    const float x0 = cross2[0][l], x1 = cross2[1][l]; const int a = std::max(0, (int)ceilf(std::min(x0, x1) - 0.5f)), b = std::min(H - 1, (int)ceilf(std::max(x0, x1) - 0.5f) - 1);
    if (b < a) continue;
    pixels += b - a + 1;
    const float X = (l + 0.5f - W * 0.5f) / FOCUS, near0 = m.x * X + m.z + m.y * (0.5f - H * 0.5f) / FOCUS;
    uint16_t *d = depth + l * H + a, *q = pic + l * H + a;
    const int32_t dz = (int32_t)(stepNear * NEAR * 65535.0f * 65536.0f);
    if (!k.tex && !closeCount && k.alpha == 32) { runFlat(d, q, b - a + 1, toDepth((near0 + stepNear * a) * NEAR), dz, flat); continue; }
    struct At { int32_t u, v; int r, g, b; };
    auto at = [&](int i) {
      const float z = 1 / (near0 + stepNear * i); const V P = { X * z, (i + 0.5f - H * 0.5f) / FOCUS * z, z }; At o; float r = r0, g = g0, bl = b0;
      o.u = k.tex ? (int32_t)((dot(k.u, P) - uo) * 65536) : 0; o.v = k.tex ? (int32_t)((dot(k.v, P) - vo) * 65536) : 0;
      for (int c = 0; c < closeCount; c++) { const Near &s = close[c]; const V to = s.at - P; const float q2 = dot(to, to), f = 1 - q2 * s.per; if (f > 0) { const float e = f * f * s.high / sqrtf(q2); r += s.r * e; g += s.g * e; bl += s.b * e; } }
      o.r = (int)(std::min(r, 2.0f) * 65536); o.g = (int)(std::min(g, 2.0f) * 65536); o.b = (int)(std::min(bl, 2.0f) * 65536); return o;   // 65536 = the texture as it is
    };
    At s = at(a);
    for (int i = a; i <= b;) {
      const int e = std::min(i + 16, b), span = std::max(1, e - i), run = e == b ? b - i + 1 : 16;
      // all hidden? Then nothing has to be worked out
      const uint32_t z0 = toDepth((near0 + stepNear * i) * NEAR); uint32_t z = z0;
      const At t = at(e); static const int PART[17] = { 0, 65536, 32768, 21845, 16384, 13107, 10922, 9362, 8192, 7281, 6553, 5957, 5461, 5041, 4681, 4369, 4096 };
      const int f = PART[span]; auto part = [f](int32_t x) { return (int32_t)((int64_t)x * f >> 16); };
      const int32_t du = part(t.u - s.u), dv = part(t.v - s.v); int r = s.r, g = s.g, bl = s.b; const int dr = part(t.r - s.r), dg = part(t.g - s.g), db = part(t.b - s.b);
      int32_t u = s.u, w = s.v;
      if (k.tex) {
        const uint32_t big = std::max(std::abs(du), std::abs(dv)) >> 16; const int lv = big ? std::min(6, 32 - __builtin_clz(big)) : 0, mask = 63 >> lv, row = 6 - lv, sh = 16 + lv; const uint16_t *tx = k.tex->level[lv];
        if (k.alpha == 32) {
          if (!closeCount) { const uint32_t rl = r >> 8, gl = g >> 8, lb = bl >> 8; for (int c = 0; c < run; c++, z += dz, u += du, w += dv) if ((z >> 16) > d[c]) { d[c] = z >> 16; const uint32_t x = tx[(w >> sh & mask) << row | (u >> sh & mask)]; q[c] = usat<5>((x >> 11) * rl >> 8) << 11 | usat<6>((x >> 5 & 63) * gl >> 8) << 5 | usat<5>((x & 31) * lb >> 8); } }
          else for (int c = 0; c < run; c++, z += dz, u += du, w += dv, r += dr, g += dg, bl += db) if ((z >> 16) > d[c]) { d[c] = z >> 16; const uint32_t x = tx[(w >> sh & mask) << row | (u >> sh & mask)]; q[c] = usat<5>((x >> 11) * (r >> 8) >> 8) << 11 | usat<6>((x >> 5 & 63) * (g >> 8) >> 8) << 5 | usat<5>((x & 31) * (bl >> 8) >> 8); }
        }
      } else if (k.alpha == 32) { for (int c = 0; c < run; c++, z += dz, r += dr, g += dg, bl += db) if ((z >> 16) > d[c]) { d[c] = z >> 16; q[c] = usat<5>(r * 31 >> 16) << 11 | usat<6>(g * 63 >> 16) << 5 | usat<5>(bl * 31 >> 16); } }
      else { const uint32_t c16 = usat<5>(r * 31 >> 16) << 11 | usat<6>(g * 63 >> 16) << 5 | usat<5>(bl * 31 >> 16), fr = (c16 | c16 << 16) & 0x07E0F81F; for (int c = 0; c < run; c++, z += dz) if ((z >> 16) > d[c]) { const uint32_t o = q[c], bk = (o | o << 16) & 0x07E0F81F, y = (bk + (((fr - bk) * k.alpha) >> 5)) & 0x07E0F81F; q[c] = y | y >> 16; } }
      d += run; q += run; i += run; s = t; if (e == b) break;
    }
  }
}

// ---- The courtyard ----
static V camAt = { 14, 9.5f, 22 }, lookAt = { -3, 4.2f, -4 }, camRight, camUp, camAhead;
static V seen(V p) { return { dot(p, camRight), dot(p, camUp), dot(p, camAhead) }; }
static bool withTex, withLamps, withGlass, fromFast, bigGlass; static int meshSides = 0;
static const Texture *texture(int kind) { return kind < 0 || !withTex ? nullptr : fromFast && kind <= BRICK ? &fastTex[kind] : &slowTex[kind]; }
static void quad(V o, V a, V b, int kind, float perStud, float r, float g, float bl, int alpha = 32) {   // corner and two edges, seen from the side of a x b
  const V n = unit(cross(a, b)); if (dot(n, camAt - o) <= 0) return;
  const V c = seen(o - camAt), x = seen(a), y = seen(b), v[4] = { c, c + x, c + x + y, c + y };
  const Look k = { texture(kind), unit(x) * perStud, unit(y) * perStud, c, r, g, bl, withLamps, alpha };
  drawFace(v, 4, seen(n), k);
}
static void box(V lo, V hi, int kind, float per, float r, float g, float b, int alpha = 32) {
  const V s = hi - lo, X = { s.x, 0, 0 }, Y = { 0, s.y, 0 }, Z = { 0, 0, s.z };
  quad({ lo.x, lo.y, hi.z }, X, Y, kind, per, r, g, b, alpha); quad({ hi.x, lo.y, lo.z }, X * -1, Y, kind, per, r, g, b, alpha);
  quad(hi - Y, Z * -1, Y, kind, per, r, g, b, alpha); quad(lo, Z, Y, kind, per, r, g, b, alpha); quad({ lo.x, hi.y, hi.z }, X, Z * -1, kind, per, r, g, b, alpha);
}
// A ring as a mesh: sides * sides * 2 triangles, each with its own light
static V *ring, *ringSeen; static V *ringNormal;
static uint32_t ringDrawn;
static void drawRing(int sides, V at, float size) {
  const int rows = sides, cols = sides; ringDrawn = 0;
  for (int i = 0; i < rows * cols; i++) ringSeen[i] = seen(at + ring[i] * size - camAt);
  for (int i = 0; i < rows; i++) for (int j = 0; j < cols; j++) {
    const int a = i * cols + j, b = i * cols + (j + 1) % cols, c = (i + 1) % rows * cols + (j + 1) % cols, d = (i + 1) % rows * cols + j;
    const int T[2][3] = { { a, b, c }, { a, c, d } };
    for (auto &t : T) {
      const V &p = ringSeen[t[0]], &q = ringSeen[t[1]], &r = ringSeen[t[2]]; if (dot(seen(ringNormal[t[0]]), p) >= 0 || p.z < NEAR || q.z < NEAR || r.z < NEAR) continue;
      ringDrawn++;
      const V n = ringNormal[t[0]], w = at + ring[t[0]] * size; float light = 0.34f + 0.16f * std::max(0.0f, dot(n, SUN)), lr = light, lg = light, lb = light;
      if (!withLamps) lr = lg = lb = 0.55f + 0.5f * std::max(0.0f, dot(n, SUN));
      else for (int k = 0; k < lampCount; k++) { const V to = lamps[k].at - seen(w - camAt); const float q2 = dot(to, to), f = 1 - q2 / (lamps[k].reach * lamps[k].reach), h = dot(seen(n), to); if (f > 0 && h > 0) { const float e = f * f * h / sqrtf(q2); lr += lamps[k].r * e; lg += lamps[k].g * e; lb += lamps[k].b * e; } }
      const Corner s[3] = { toScreen(p), toScreen(q), toScreen(r) }; int first, last; if (!edges(s, 3, first, last)) continue;
      const float ux = s[1].along - s[0].along, uy = s[1].across - s[0].across, uz = s[1].near - s[0].near, vx = s[2].along - s[0].along, vy = s[2].across - s[0].across, vz = s[2].near - s[0].near, D = ux * vy - vx * uy;
      if (fabsf(D) < 1e-3f) continue;
      const float bx = (uz * vy - vz * uy) / D, by = (vz * ux - uz * vx) / D, corner = s[0].near - bx * (s[0].along - 0.5f) - by * (s[0].across - 0.5f); const uint16_t color = rgb(0.95f * lr, 0.75f * lg, 0.2f * lb);
      for (int l = first; l <= last; l++) { const float x0 = cross2[0][l], x1 = cross2[1][l]; const int from = std::max(0, (int)ceilf(std::min(x0, x1) - 0.5f)), to = std::min(H - 1, (int)ceilf(std::max(x0, x1) - 0.5f) - 1); if (to >= from) { pixels += to - from + 1; runFlat(depth + l * H + from, pic + l * H + from, to - from + 1, toDepth(corner + bx * from + by * l), (int32_t)(bx * 65535.0f * 65536.0f), color); } }
    }
  }
}
static void makeRing(int sides) {
  for (int i = 0; i < sides; i++) for (int j = 0; j < sides; j++) { const float a = i * 2 * PI / sides, b = j * 2 * PI / sides; const V n = { cosf(a) * cosf(b), sinf(a) * cosf(b), sinf(b) }; ringNormal[i * sides + j] = n; ring[i * sides + j] = V{ cosf(a), sinf(a), 0 } + n * 0.38f; }
}
static uint32_t render() {
  const uint32_t t0 = micros(); pixels = faces = 0;
  camAhead = unit(lookAt - camAt); camRight = unit(cross(camAhead, { 0, 1, 0 })); camUp = cross(camRight, camAhead); sunSeen = seen(SUN);
  static const Lamp PLACES[4] = { { { -9, 6.5f, -7 }, 1.5f, 0.95f, 0.45f, 17 }, { { 6, 6.5f, -7 }, 1.5f, 0.95f, 0.45f, 17 }, { { -11, 4, 6 }, 0.3f, 0.7f, 1.7f, 13 }, { { 4.5f, 3, 6 }, 1.5f, 0.35f, 0.9f, 11 } };
  lampCount = 4; for (int i = 0; i < 4; i++) { lamps[i] = PLACES[i]; lamps[i].at = seen(PLACES[i].at - camAt); }
  alignas(8) static uint16_t sky[H];   // one column of the sky, the same for all
  for (int i = 0; i < H; i++) { const float t = i / (float)H; sky[i] = withLamps ? rgb(0.2f - 0.12f * t, 0.16f - 0.06f * t, 0.36f - 0.12f * t) : rgb(0.82f - 0.35f * t, 0.88f - 0.2f * t, 0.97f); }
  for (int l = 0; l < W; l++) { uint64_t *q = (uint64_t *)(pic + l * H); const uint64_t *s = (const uint64_t *)sky; for (int i = 0; i < H / 4; i++) *q++ = *s++; }
  { uint64_t *d = (uint64_t *)depth; for (int i = 0; i < W * H / 4; i++) *d++ = 0; }
  // near things first, as the engine does
  box({ 8, 0, 9 }, { 11, 3, 12 }, WOOD, 21, 1, 0.9f, 0.8f); box({ 2, 0, 1 }, { 6, 4, 5 }, WOOD, 16, 1, 0.9f, 0.8f); box({ 3, 4, 2 }, { 5.5f, 6.5f, 4.5f }, WOOD, 25, 0.9f, 0.8f, 0.9f);
  if (meshSides) drawRing(meshSides, { -5, 4.2f, 0 }, 2.9f);
  box({ -7.5f, 0, -2 }, { -2.5f, 0.6f, 2 }, STUDS, 32, 0.75f, 0.75f, 0.8f);
  for (auto &l : PLACES) box(l.at - V{ 0.35f, 0.35f, 0.35f }, l.at + V{ 0.35f, 0.35f, 0.35f }, -1, 1, l.r * 2, l.g * 2, l.b * 2);
  quad({ -3, 5, -11.9f }, { 5, 0, 0 }, { 0, 5, 0 }, PICTURE, 12.8f, 1, 1, 1);
  box({ -16, 0, -13 }, { 12, 11, -12 }, BRICK, 16, 1, 0.75f, 0.7f); box({ -17, 0, -12 }, { -16, 11, 12 }, BRICK, 16, 1, 0.75f, 0.7f);
  box({ -16, -1, -12 }, { 12, 0, 14 }, STUDS, 32, 0.45f, 0.75f, 0.4f); quad({ -60, -1, 60 }, { 120, 0, 0 }, { 0, 0, -120 }, GRASS, 16, 0.5f, 0.85f, 0.45f);
  if (withGlass) { box({ -15, 0, 3 }, { -7, 6, 3.3f }, -1, 1, 0.5f, 0.85f, 1, 12); box({ -1, 0, 7 }, { 5, 6, 7.3f }, -1, 1, 0.4f, 1.1f, 0.6f, 12); box({ 5.5f, 0, 5.5f }, { 8, 5, 8 }, -1, 1, 1.1f, 0.5f, 0.5f, 14); }
  if (bigGlass) quad(camAt + camAhead * 1.5f - camRight * 3 - camUp * 3, camRight * 6, camUp * 6, -1, 1, 0.5f, 0.85f, 1, 10);   // a pane before the whole picture
  return micros() - t0;
}
static void show() {
  uint16_t *out = (uint16_t *)dsi_getCurrentFrameBuffer(); for (int x = 0; x < W; x++) { const uint16_t *s = pic + x * H; uint32_t *a = (uint32_t *)(out + x * 960), *b = a + 240; for (int y = 0; y < H; y++) { const uint32_t c = s[y] | s[y] << 16; a[y] = c; b[y] = c; } } SCB_CleanDCache();
}
static uint32_t measure(const char *name, bool tex, bool lights, bool glass, int mesh, bool fast = false) {
  withTex = tex; withLamps = lights; withGlass = glass; meshSides = mesh; fromFast = fast; if (mesh) makeRing(mesh);
  uint32_t sum = 0, most = 0; for (int i = 0; i < 20; i++) { const uint32_t t = render(); sum += t; most = std::max(most, t); }
  NOTE("%-52s %6lu us, longest %6lu | %6lu pixels, %4lu flat faces, %5lu triangles", name, sum / 20, most, pixels, faces, mesh ? ringDrawn : 0); return sum / 20;
}
static void setUp(int shot) {
  withTex = shot > 0; withLamps = shot > 1; withGlass = shot > 2; meshSides = shot > 3 ? 32 : 0; fromFast = false; if (meshSides) makeRing(meshSides); render(); show();
}
void setup() {
  __HAL_RCC_D2SRAM1_CLK_ENABLE(); __HAL_RCC_D2SRAM2_CLK_ENABLE();
  Serial.begin(115200); Display.begin(); SDRAM.begin(0); delay(300);
  for (int k = 0; k < KINDS; k++) makeTexture(k, slowTex[k], (uint16_t *)SDRAM.malloc(12000));
  for (int k = 0; k < 2; k++) makeTexture(k, fastTex[k], fastRoom[k]);
  ring = (V *)SDRAM.malloc(4096 * sizeof(V)); ringSeen = (V *)SDRAM.malloc(4096 * sizeof(V)); ringNormal = (V *)SDRAM.malloc(4096 * sizeof(V));
  measure("flat colours, as now", false, false, false, 0);
  measure("+ textures", true, false, false, 0);
  measure("+ textures, studs and brick in fast memory", true, false, false, 0, true);
  measure("flat colours + 4 lamps", false, true, false, 0);
  measure("textures + 4 lamps", true, true, false, 0);
  measure("flat colours + glass", false, false, true, 0);
  measure("textures + 4 lamps + glass", true, true, true, 0);
  measure("the same + mesh of 512 triangles", true, true, true, 16);
  measure("the same + mesh of 2,048 triangles", true, true, true, 32);
  measure("the same + mesh of 8,192 triangles", true, true, true, 64);
  measure("textures + 4 lamps + one pane before everything", true, true, bigGlass = true, 0); bigGlass = false;
  camAt = { -4, 5, -6 }; lookAt = { -3, 4.5f, -12 };   // close to the wall: the whole picture is brick
  measure("close to a wall, flat colours", false, false, false, 0);
  measure("close to a wall, textures", true, false, false, 0);
  measure("close to a wall, textures + 4 lamps", true, true, false, 0);
  camAt = { 14, 9.5f, 22 }; lookAt = { -3, 4.2f, -4 };
  setUp(4);
}
void loop() {
  static char line[40]; static int n = 0;
  while (Serial.available()) {
    const char c = Serial.read(); if (c != '\n') { if (n < 39) line[n++] = c; continue; }
    line[n] = 0; n = 0; int shot;
    if (sscanf(line, "shot %d", &shot) == 1) { setUp(shot); const uint8_t *b = (const uint8_t *)pic; for (int i = 0; i < W * H * 2; i += 100) Serial.write(b + i, 100); }
    else { for (int i = 0; i < lines; i++) Serial.println(results[i]); Serial.println("END"); }
  }
}
