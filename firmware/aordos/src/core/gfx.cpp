#pragma GCC optimize("O3")
#include <math.h>
#include <string.h>
#include "../hw/hw.h"
#include "gfx.h"

namespace gfx {

// The panel stands upright, so one column of the picture is one run of memory, from bottom to top.
// Every shape is therefore drawn column by column.
static float ax, ay;                     // where the area begins on the screen
static int bx0, by0, bx1, by1;           // the same, without clip()
static int cx0, cy0, cx1, cy1;           // its limits, in pixels of the picture that is drawn into
static int perColumn = hw::H;               // pixels in one column of that picture
static float scale = 1;                  // 0.5 while drawing into the 3D picture

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static int strength = 32;                // how solid shapes are drawn, 0 to 32
static inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

void setAlpha(float a) { strength = (int)(clamp01(a) * 32 + 0.5f); }
void area(int x, int y, int w, int h) {
  strength = 32; perColumn = hw::H; scale = 1;
  ax = x; ay = y;
  cx0 = imax(x, 0); cy0 = imax(y, 0); cx1 = imin(x + w, hw::W); cy1 = imin(y + h, hw::H);
  bx0 = cx0; by0 = cy0; bx1 = cx1; by1 = cy1;
}
void clip(float x, float y, float w, float h) { cx0 = imax(bx0, (int)(ax + x)); cy0 = imax(by0, (int)(ay + y)); cx1 = imax(cx0, imin(bx1, (int)(ax + x + w))); cy1 = imax(cy0, imin(by1, (int)(ay + y + h))); }
void noClip() { cx0 = bx0; cy0 = by0; cx1 = bx1; cy1 = by1; }

void areaIn3D() { strength = 32; perColumn = hw::H3; scale = 0.5f; ax = ay = 0; cx0 = cy0 = 0; cx1 = hw::W3; cy1 = hw::H3; }
bool isIn3D() { return scale != 1; }
static inline uint16_t *target() { return scale == 1 ? hw::frame() : hw::picture3d(); }

static inline uint16_t mix(uint16_t back, uint16_t front, int a) {   // a: 0 to 32
  uint32_t b = (back | back << 16) & 0x07E0F81F, f = (front | front << 16) & 0x07E0F81F;
  uint32_t m = (b + (((f - b) * a) >> 5)) & 0x07E0F81F;
  return m | m >> 16;
}
static inline uint16_t *at(uint16_t *fb, int x, int y) { return fb + x * perColumn + perColumn - 1 - y; }

// Fills rows y0 to y1-1 of one column
static inline void solid(uint16_t *fb, int x, int y0, int y1, Color c) {
  y0 = imax(y0, cy0); y1 = imin(y1, cy1);
  int n = y1 - y0;
  if (n <= 0) return;
  uint16_t *p = at(fb, x, y1 - 1);
  if (strength < 32) { for (; n > 0; n--, p++) *p = mix(*p, c, strength); return; }
  if ((uintptr_t)p & 2) { *p++ = c; n--; }
  uint32_t two = c | c << 16, *q = (uint32_t *)p;
  for (int i = n >> 1; i > 0; i--) *q++ = two;
  if (n & 1) *(uint16_t *)q = c;
}
static inline void blend(uint16_t *fb, int x, int y, Color c, float cover) {
  if (y < cy0 || y >= cy1) return;
  int a = (int)(cover * strength + 0.5f);
  if (a <= 0) return;
  uint16_t *p = at(fb, x, y);
  *p = a >= 32 ? c : mix(*p, c, a);
}

void clear(Color c) {
  uint16_t *fb = target();
  for (int x = cx0; x < cx1; x++) solid(fb, x, cy0, cy1, c);
}

// A column between two exact heights, for straight edges
static void column(uint16_t *fb, int x, float y0, float y1, Color c, float cover) {
  if (y1 <= y0) return;
  int a = (int)floorf(y0), b = (int)ceilf(y1);
  if (b - a <= 1) { blend(fb, x, a, c, (y1 - y0) * cover); return; }
  float first = a + 1 - y0, last = y1 - (b - 1);
  if (cover > 0.98f) {
    if (first < 0.98f) blend(fb, x, a++, c, first);
    if (last < 0.98f) blend(fb, x, --b, c, last);
    solid(fb, x, a, b, c);
  } else {
    blend(fb, x, a, c, first * cover);
    for (int y = imax(a + 1, cy0), e = imin(b - 1, cy1); y < e; y++) blend(fb, x, y, c, cover);
    blend(fb, x, b - 1, c, last * cover);
  }
}

void rect(float x, float y, float w, float h, Color c, float r) {
  if (!(w > 0) || !(h > 0)) return;
  x = (x + ax) * scale; y = (y + ay) * scale; w *= scale; h *= scale; r *= scale;
  if (x >= cx1 || x + w <= cx0 || y >= cy1 || y + h <= cy0) return;
  r = fminf(r, fminf(w, h) / 2);
  uint16_t *fb = target();
  int xa = imax((int)floorf(x), cx0), xb = imin((int)ceilf(x + w), cx1);
  for (int ix = xa; ix < xb; ix++) {
    float px = ix + 0.5f, dx = r > 0 ? fmaxf(x + r - px, px - (x + w - r)) : -1;
    if (dx <= 0) { column(fb, ix, y, y + h, c, fminf(ix + 1, x + w) - fmaxf(ix, x)); continue; }
    // This column crosses rounded corners: blend pixel by pixel until it is solid, from both ends
    float top = y + r, bottom = y + h - r, outer = (r + 0.5f) * (r + 0.5f) - dx * dx;
    if (outer <= 0) continue;
    float reach = sqrtf(outer);
    int a = imax((int)floorf(top - reach), cy0), b = imin((int)ceilf(bottom + reach), cy1);
    auto cover = [&](int iy) {
      float py = iy + 0.5f, dy = py < top ? top - py : py > bottom ? py - bottom : 0;
      return clamp01(r + 0.5f - sqrtf(dx * dx + dy * dy));
    };
    for (; a < b; a++) { float v = cover(a); if (v > 0.98f) break; blend(fb, ix, a, c, v); }
    for (; b > a; b--) { float v = cover(b - 1); if (v > 0.98f) break; blend(fb, ix, b - 1, c, v); }
    solid(fb, ix, a, b, c);
  }
}

void around(float x, float y, float r, Color c) {
  uint16_t *fb = target();
  x = (x + ax) * scale; y = (y + ay) * scale; r *= scale;
  for (int ix = cx0; ix < cx1; ix++) {
    float dx = ix + 0.5f - x, inside = r * r - dx * dx;
    if (r <= 0 || inside <= 0) { solid(fb, ix, cy0, cy1, c); continue; }
    float h = sqrtf(inside);   // the edge moves fast, so softening it up and down is enough
    column(fb, ix, cy0, y - h, c, 1); column(fb, ix, y + h, cy1, c, 1);
  }
}

void picture(const uint16_t *pixels, int size, float fx, float fy, float r, float solidness) {
  if (scale != 1) return;
  uint16_t *fb = hw::frame();
  int x = (int)lroundf(fx + ax), y = (int)lroundf(fy + ay), most = (int)(clamp01(solidness) * strength + 0.5f);
  if (most <= 0 || x >= cx1 || x + size <= cx0 || y >= cy1 || y + size <= cy0) return;
  for (int i = imax(0, cx0 - x), e = imin(size, cx1 - x); i < e; i++) {
    float dx = fmaxf(r - i - 0.5f, i + 0.5f - (size - r));
    const uint16_t *from = pixels + i * size;
    for (int row = imax(0, cy0 - y), last = imin(size, cy1 - y); row < last; row++) {
      int a = most;
      if (dx > 0) {
        float dy = fmaxf(r - row - 0.5f, row + 0.5f - (size - r));
        if (dy > 0) a = (int)(clamp01(r + 0.5f - sqrtf(dx * dx + dy * dy)) * most + 0.5f);
      }
      if (a <= 0) continue;
      uint16_t c = from[size - 1 - row], *p = at(fb, x + i, y + row);
      *p = a >= 32 ? c : mix(*p, c, a);
    }
  }
}

void circle(float x, float y, float r, Color c) { rect(x - r, y - r, r * 2, r * 2, c, r); }

void line(float x1, float y1, float x2, float y2, float thickness, Color c) {
  x1 = (x1 + ax) * scale; x2 = (x2 + ax) * scale; y1 = (y1 + ay) * scale; y2 = (y2 + ay) * scale; thickness *= scale;
  if (x1 > x2) { float t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
  float half = fmaxf(thickness, 1) / 2, dx = x2 - x1, dy = y2 - y1, len2 = dx * dx + dy * dy, len = sqrtf(len2);
  float lowest = fminf(y1, y2) - half - 1, highest = fmaxf(y1, y2) + half + 1;
  uint16_t *fb = target();
  for (int ix = imax((int)floorf(x1 - half - 1), cx0), xe = imin((int)ceilf(x2 + half + 1), cx1); ix < xe; ix++) {
    float px = ix + 0.5f, from = lowest, to = highest;
    if (dx > 0.01f) {   // only look at the part of the column near the line
      float middle = y1 + (px - x1) * dy / dx, room = (half + 1) * len / dx;
      from = fmaxf(from, middle - room); to = fminf(to, middle + room);
    }
    if (to < cy0 || from > cy1) continue;
    for (int iy = imax((int)floorf(from), cy0), ye = imin((int)ceilf(to), cy1); iy < ye; iy++) {
      float qx = px - x1, qy = iy + 0.5f - y1, t = len2 > 0 ? clamp01((qx * dx + qy * dy) / len2) : 0;
      float ex = qx - t * dx, ey = qy - t * dy, v = half + 0.5f - sqrtf(ex * ex + ey * ey);
      if (v > 0) blend(fb, ix, iy, c, fminf(v, 1));
    }
  }
}

// The sign for "home": a house with a door. cx, cy: its middle
void house(float cx, float cy, float size, Color c, Color door) {
  rect(cx - 0.35f * size, cy - 0.08f * size, 0.7f * size, 0.56f * size, c, 0.07f * size);
  rect(cx + 0.19f * size, cy - 0.44f * size, 0.13f * size, 0.3f * size, c);   // the chimney
  const float x = (cx + ax) * scale, y = (cy + ay) * scale, s = size * scale, half = 0.56f * s; uint16_t *fb = target();
  for (int ix = imax((int)floorf(x - half), cx0), xe = imin((int)ceilf(x + half), cx1); ix < xe; ix++) {
    const float d = fabsf(ix + 0.5f - x); if (d < half) column(fb, ix, y - 0.5f * s + d / half * 0.5f * s, y + 0.04f * s, c, fminf(half - d, 1));
  }
  rect(cx - 0.1f * size, cy + 0.15f * size, 0.2f * size, 0.34f * size, door, 0.04f * size);
}

// ---- Text ----
struct Glyph { uint16_t code; uint16_t offset; int8_t x, y; uint8_t w, h; };
struct Font { uint16_t count; uint8_t advance, height; const Glyph *glyphs; const uint8_t *bits; };
#include "font_data.h"
static const Font *const FONTS[] = { &FONT_SMALL, &FONT_NORMAL, &FONT_LARGE, &FONT_HUGE };

static const Glyph *find(const Font &f, uint32_t code) {
  int a = 0, b = f.count - 1;
  while (a <= b) {
    int m = (a + b) / 2;
    if (f.glyphs[m].code == code) return &f.glyphs[m];
    if (f.glyphs[m].code < code) a = m + 1; else b = m - 1;
  }
  return nullptr;
}
static uint32_t next(const char *&s, const char *end) {   // reads one UTF-8 character
  uint8_t c = *s++;
  int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  uint32_t code = more == 3 ? c & 7 : more == 2 ? c & 15 : more == 1 ? c & 31 : c;
  while (more-- && s < end && ((uint8_t)*s & 0xC0) == 0x80) code = code << 6 | (*s++ & 63);
  return code;
}

int lineHeight(Size s) { return FONTS[s]->height; }
int textWidth(const char *s, size_t n, Size size) {
  int count = 0;
  for (const char *end = s + n; s < end; count++) next(s, end);
  return count * FONTS[size]->advance;
}
void text(const char *s, size_t n, float fx, float fy, Color c, Size size) {
  const Font &f = *FONTS[size];
  uint16_t *fb = hw::frame();
  int x = (int)lroundf(fx + ax), y = (int)lroundf(fy + ay);
  if (scale != 1 || !strength || y >= cy1 || y + f.height <= cy0) return;
  for (const char *end = s + n; s < end && x < cx1; x += f.advance) {
    uint32_t code = next(s, end);
    if (x + 2 * f.advance < cx0) continue;
    const Glyph *g = find(f, code);
    if (!g && code > 32) g = find(f, '?');
    if (!g) continue;
    const uint8_t *bits = f.bits + g->offset;
    int bottom = y + g->y + g->h - 1, k = 0;
    for (int i = 0; i < g->w; i++) {
      int sx = x + g->x + i;
      if (sx < cx0 || sx >= cx1) { k += g->h; continue; }
      const int after = k + g->h, from = k + imax(0, bottom - cy1 + 1), to = after - imax(0, cy0 - (bottom - g->h + 1));   // the part of the column that can be seen
      uint16_t *p = at(fb, sx, bottom) + (from - k);
      for (k = from; k < to;) {
        int two = bits[k >> 1];
        if (!two) { int n = 2 - (k & 1); k += n; p += n; continue; }   // two empty dots
        int v = k & 1 ? two >> 4 : two & 15;
        if (v) *p = v == 15 && strength == 32 ? c : mix(*p, c, (v * 2 + 2) * strength >> 5);
        k++; p++;
      }
      k = after;
    }
  }
}
void text(const char *s, float x, float y, Color c, Size size) { text(s, strlen(s), x, y, c, size); }


}
