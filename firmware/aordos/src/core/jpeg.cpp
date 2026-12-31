#pragma GCC optimize("O3")
#include "jpeg.h"
#include <math.h>
#include <string.h>

namespace jpeg {

struct Codes { uint8_t symbols[256]; int first[17], start[17], count[17]; bool there; };   // for every length: the first code, where its symbols begin, how many
struct Part { int id, wide, high, table, dc, ac, last; float block[4][64]; };              // brightness or one of the two colour parts. wide, high: blocks per unit

struct Reader {
  const uint8_t *at, *end; uint32_t bits = 0; int have = 0;
  int bit() {
    if (!have) {
      int b = at < end ? *at++ : 0;
      if (b == 0xFF) { if (at < end && *at == 0) at++; else { at--; b = 0; } }   // a marker: stay in front of it, the rest is empty
      bits = b; have = 8;
    }
    return bits >> --have & 1;
  }
  int number(int n) { int v = 0; for (int i = 0; i < n; i++) v = v << 1 | bit(); return v; }
  int signedNumber(int n) { if (!n) return 0; int v = number(n); return v < 1 << (n - 1) ? v - (1 << n) + 1 : v; }
  int symbol(const Codes &c) {
    int code = 0;
    for (int l = 1; l <= 16; l++) { code = code << 1 | bit(); int i = code - c.first[l]; if (i >= 0 && i < c.count[l]) return c.symbols[c.start[l] + i]; }
    return -1;
  }
};

struct Work { Codes codes[2][4]; float tables[4][64]; bool tableThere[4]; Part parts[3]; };
static Work w;
static float waves[8][8];   // the 8 cosine waves a block is made of

static const uint8_t ZIGZAG[64] = { 0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
  35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63 };

// One block of 8x8: numbers from the file, turned back into brightness by adding up the waves
static bool readBlock(Reader &r, Part &p, float *out) {
  const Codes &dc = w.codes[0][p.dc], &ac = w.codes[1][p.ac]; const float *table = w.tables[p.table];
  float v[64] = {}, half[64];
  int n = r.symbol(dc);
  if (n < 0 || n > 11) return false;
  p.last += r.signedNumber(n);
  v[0] = p.last * table[0];
  int rows = 1;
  for (int k = 1; k < 64; k++) {
    int s = r.symbol(ac);
    if (s < 0) return false;
    int skip = s >> 4, size = s & 15;
    if (!size) { if (skip == 15) { k += 15; continue; } break; }
    k += skip;
    if (k > 63) return false;
    int z = ZIGZAG[k]; v[z] = r.signedNumber(size) * table[k];
    if (z / 8 + 1 > rows) rows = z / 8 + 1;
  }
  for (int y = 0; y < rows; y++) for (int x = 0; x < 8; x++) { float t = 0; for (int u = 0; u < 8; u++) t += v[y * 8 + u] * waves[x][u]; half[y * 8 + x] = t; }
  for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) { float t = 128; for (int u = 0; u < rows; u++) t += half[u * 8 + x] * waves[y][u]; out[y * 8 + x] = t; }
  return true;
}

static int two(const uint8_t *p) { return p[0] << 8 | p[1]; }
// Goes through the pieces of the file. use(kind, data, length) returns nullptr to go on, "" to stop, or a problem
template <class F> static const char *pieces(const uint8_t *f, size_t length, F use) {
  if (length < 4 || f[0] != 0xFF || f[1] != 0xD8) return "it is not a JPEG file";
  for (size_t i = 2; i + 4 <= length;) {
    if (f[i] != 0xFF) return "it is damaged";
    int kind = f[i + 1];
    if (kind == 0xFF) { i++; continue; }
    int n = two(f + i + 2);
    if (n < 2 || i + 2 + n > length) return "it is cut off";
    const char *r = use(kind, f + i + 4, n - 2);
    if (r) return *r ? r : nullptr;
    i += 2 + n;
  }
  return "there is no picture in it";
}

bool size(const uint8_t *file, size_t length, int &width, int &height) {
  width = height = 0;
  pieces(file, length, [&](int kind, const uint8_t *d, int n) -> const char * { if (kind >= 0xC0 && kind <= 0xC2 && n >= 6) { height = two(d + 1); width = two(d + 3); return ""; } return nullptr; });
  return width > 0 && height > 0 && width <= 2048 && height <= 2048;
}

static inline int byte(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)v; }

const char *read(const uint8_t *file, size_t length, uint16_t *color, uint8_t *bright) {
  memset(&w, 0, sizeof w);
  for (int x = 0; x < 8; x++) for (int u = 0; u < 8; u++) waves[x][u] = (u ? 0.5f : 0.35355339f) * cosf((2 * x + 1) * u * (float)M_PI / 16);
  int width = 0, height = 0, count = 0, wide = 1, high = 1, restart = 0; const uint8_t *data = nullptr;
  const char *problem = pieces(file, length, [&](int kind, const uint8_t *d, int n) -> const char * {
    const uint8_t *end = d + n;
    if (kind == 0xDB) {
      while (d < end) { int big = *d >> 4, id = *d & 15; d++; if (id > 3 || big > 1 || d + (big ? 128 : 64) > end) return "it is damaged"; for (int i = 0; i < 64; i++) { w.tables[id][i] = big ? two(d) : *d; d += big + 1; } w.tableThere[id] = true; }
    } else if (kind == 0xC4) {
      while (d + 17 <= end) {
        int ac = *d >> 4, id = *d & 15, all = 0, code = 0; const uint8_t *counts = d + 1; d += 17;
        if (ac > 1 || id > 3) return "it is damaged";
        Codes &c = w.codes[ac][id];
        for (int l = 1; l <= 16; l++) { c.first[l] = code; c.start[l] = all; c.count[l] = counts[l - 1]; all += counts[l - 1]; code = (code + counts[l - 1]) << 1; }
        if (all > 256 || d + all > end) return "it is damaged";
        memcpy(c.symbols, d, all); d += all; c.there = true;
      }
    } else if (kind == 0xC0 || kind == 0xC1) {
      if (n < 6 || d[0] != 8) return "it has an unusual colour depth";
      height = two(d + 1); width = two(d + 3); count = d[5];
      if ((count != 1 && count != 3) || n < 6 + 3 * count || !width || !height || width > 2048 || height > 2048) return "its size or colours are not supported";
      for (int i = 0; i < count; i++) {
        Part &p = w.parts[i]; const uint8_t *q = d + 6 + 3 * i; p.id = q[0]; p.wide = q[1] >> 4; p.high = q[1] & 15; p.table = q[2] & 3;
        if (p.wide < 1 || p.wide > 2 || p.high < 1 || p.high > 2) return "its colours are stored in an unusual way";
        if (p.wide > wide) wide = p.wide; if (p.high > high) high = p.high;
      }
      if (count == 1) wide = high = w.parts[0].wide = w.parts[0].high = 1;
    } else if (kind == 0xC2) return "it is a progressive JPEG. Save it as a normal (baseline) one";
    else if (kind == 0xDD) { if (n >= 2) restart = two(d); }
    else if (kind == 0xDA) {
      if (!count || n < 1 + 2 * count || d[0] != count) return "it is stored in an unusual way";
      for (int i = 0; i < count; i++) { w.parts[i].dc = d[2 + 2 * i] >> 4 & 3; w.parts[i].ac = d[2 + 2 * i] & 3; if (!w.codes[0][w.parts[i].dc].there || !w.codes[1][w.parts[i].ac].there || !w.tableThere[w.parts[i].table]) return "it is damaged"; }
      data = d + n;
      return "";
    }
    return nullptr;
  });
  if (problem) return problem;
  if (!data) return "there is no picture in it";

  // The screen has fewer colours than the file. Neighbouring pixels round differently, so the eye sees the ones between
  static const uint8_t MIX[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
  Reader r; r.at = data; r.end = file + length;
  const int stepX = wide * 8, stepY = high * 8; int left = restart;
  for (int y0 = 0; y0 < height; y0 += stepY) for (int x0 = 0; x0 < width; x0 += stepX) {
    if (restart && left-- == 0) {   // a fresh start in the file, so damage does not spread
      r.have = 0; while (r.at + 1 < r.end && !(r.at[0] == 0xFF && r.at[1] >= 0xD0 && r.at[1] <= 0xD7)) r.at++;
      r.at += 2; left = restart - 1; for (Part &p : w.parts) p.last = 0;
    }
    for (int i = 0; i < count; i++) for (int b = 0; b < w.parts[i].wide * w.parts[i].high; b++) if (!readBlock(r, w.parts[i], w.parts[i].block[b])) return "it is damaged";
    auto at = [&](const Part &p, int x, int y) { int px = x * p.wide / wide, py = y * p.high / high; return p.block[(py >> 3) * p.wide + (px >> 3)][(py & 7) * 8 + (px & 7)]; };
    for (int x = 0; x < stepX && x0 + x < width; x++) for (int y = 0; y < stepY && y0 + y < height; y++) {
      size_t place = (size_t)(x0 + x) * height + height - 1 - y0 - y; float l = at(w.parts[0], x, y);
      if (bright) { bright[place] = byte(l + 0.5f); continue; }
      float red = l, green = l, blue = l;
      if (count == 3) { float cb = at(w.parts[1], x, y) - 128, cr = at(w.parts[2], x, y) - 128; red = l + 1.402f * cr; green = l - 0.344136f * cb - 0.714136f * cr; blue = l + 1.772f * cb; }
      float mix = MIX[(y0 + y) & 3][(x0 + x) & 3];
      color[place] = byte(red + mix * 0.5f) >> 3 << 11 | byte(green + mix * 0.25f) >> 2 << 5 | byte(blue + mix * 0.5f) >> 3;
    }
  }
  return nullptr;
}

}
