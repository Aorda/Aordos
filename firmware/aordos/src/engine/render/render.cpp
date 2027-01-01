// Without the second option GCC would turn simple loops back into calls of memset and memcpy, which are slow here:
// Arduino's versions go byte by byte.
#pragma GCC optimize("O3", "no-tree-loop-distribute-patterns", "no-strict-aliasing", "no-math-errno", "no-trapping-math")
#include "render.h"
#include <algorithm>
#include <string.h>
#include "../../hw/hw.h"
#include "../scene/photo.h"
#include "../scene/shapes.h"

namespace engine {
namespace render {

// The picture is stored in the screen's order: one line in memory is one column of the picture, from
// bottom to top. So "along" a line means up on the screen, and "across" lines means to the right.
static int LINE = hw::H3, LINES = hw::W3;     // size of the part that is being drawn
static int first3 = 0, across3 = hw::W3;       // it may be a strip of a wider picture: where it begins, and how wide the whole is
static const float NEAR = 0.5f;
struct Corner { float along, across, near; };   // near: front / distance, 1 at the very front
static float front = NEAR;                     // small pictures are taken from far away; then depth starts closer to the parts, or it would be too coarse
static const int DEPTH_SIZE = hw::H3 * hw::W3;

static uint16_t *depth = nullptr, *picture = nullptr;
static uint16_t *gameDepth = nullptr;          // for the 400x240 picture

// Sharp pictures are drawn in two steps. First all faces are worked out once and noted down, in the order they have
// to be drawn. Then each strip draws the ones that touch it. What is needed all the time lies in the tight memory,
// because the slow memory is busy with copying strips to the screen by then.
struct Note { uint16_t color; uint8_t count, solid; uint16_t soft, scenery; Corner corners[1]; };   // as many corners as count says
struct Ref { uint16_t note, next; };           // note: where it begins, in steps of 4 bytes
static const int MAX_FACES = 700, MAX_REFS = 4900; static const uint16_t LAST = 0xFFFF;
struct Tight { V3 points[MAX_CORNERS]; Ref refs[MAX_REFS]; uint16_t depth[hw::STRIP * hw::H]; uint8_t seen[MAX_FACES]; };
static_assert(sizeof(Tight) <= hw::TIGHT_SIZE, "does not fit into the tight memory");
static Tight &tight = *(Tight *)hw::tight();
static uint32_t *const notes = (uint32_t *)hw::spareBank(); static size_t noteRoom = hw::SPARE_SIZE / 4, noteSize = 0;   // in steps of 4 bytes
static uint16_t *const strips = (uint16_t *)hw::pictureMemory(); static int sharpUsers = 0;   // two of them
static int refCount = 0; static uint16_t firstRef[hw::STRIPS], lastRef[hw::STRIPS];
Stats stats;
// What is in view. In games, small things know which tiles of 16 x 16 pixels they can touch (x, y, and perhaps the next
// ones), and how near they come. So nobody has to look at their bodies again to see whether they are hidden
struct Item { float key; uint16_t id, near; uint8_t step, x, y, more; };
static_assert(sizeof(Item) == 12 && Scene::BLOCK * Scene::MAX_BLOCKS <= 65536, "there are thousands of these");
static Item *items = nullptr; static int itemRoom = 0;

// ---- How many details there is time for ----
// A large level can have thousands of parts in view, and most of them are tiny. Parts below 5 pixels get a step for their
// size: 0 is a radius of 0.6 pixels, and every 8 steps are twice as much. After each picture it is known how long the large
// ones took, and for every step how many small ones were not hidden, drawn or not. So the time for each step can be worked out,
// and the next picture leaves out those that do not fit. That hardly depends on what was left out before, so the same view ends
// with the same picture, wherever one comes from. And it must not flicker when the time varies a little: while the camera
// stands still, the average counts, and details go only after 12 pictures that say so, and come back after 25. If far too much
// comes into view, they go at once
static const int LARGE = 24, TILE = 16;
// Microseconds for a picture. Together with everything else that Aordos does for it, it should be on the screen after two
// refreshes, which are 39.3 ms: 25.5 pictures a second. When the rest alone takes too long for that, three will do
static float others = 0; static bool slower = false;     // others: what the rest takes, or 0 if nobody said so, as on the PC
static float aim() { return others > 0 ? clampf(hw::REFRESH_US * (slower ? 3 : 2) * 0.92f - others, 12000, 32000) : 27000; }   // 0.92: below what keepPace in shell.cpp wants to see before it goes faster again
void restTook(float us) {
  static float mean = 0; us = fminf(us, 45000);           // once in a while the physics takes much longer
  mean = others > 0 ? mean + (us - mean) * 0.06f : us;
  if (fabsf(mean - others) < 1000) return;                // small changes must not make details come and go
  others = mean; slower = others > (slower ? 20000 : 23000);
}
static const float SMALL_US = 14, COVERED = 0.3f;        // what a small part takes on the GIGA, until it was measured; and how much of that it still takes when it is hidden
// The average of up to 128 pictures, and a new one when something really changed. Of two pictures in a row the quicker one
// counts, because anything may hold up a single one
struct Mean {
  float value, before; int n;
  void add(float now, bool anew) { const float x = fminf(now, before); before = now; n = anew || fabsf(x - value) > value * 0.15f ? 1 : std::min(n + 1, 128); value += (x - value) / n; }
};
struct Detail {
  int shown = 0, late = 0, early = 0, barred = -1, tried = -1, rest = 0;   // tried: the step it went to last when it had time to spare. shown: the smallest step that is drawn. barred: this step took too long here. rest: for how many pictures nothing has changed
  float many[LARGE + 1];                                  // how many small parts can be seen that have at least this step. Hidden ones count a little
  int seen = 0; float cost = 0, rough = 0;                // for how many pictures it has been barred, up to 5; and how long it would have taken then, and the large ones alone
  Mean took = { 0, 1e9f, 0 }, each = { SMALL_US, 1e9f, 0 };    // microseconds for all but the small parts, and for each of those
  V3 eye = {}, way = {};
  float time(int step) const { return took.value + each.value * many[step]; }
  int least(float aim) const { int k = 0; while (k < LARGE && time(k) > aim) k++; return k; }
  float timed = 0;                                        // microseconds for a small part in this picture, or 0 if there were too few
  void choose(float us, V3 eye, V3 way);
};
static Detail detail;
void Detail::choose(float us, V3 e, V3 w) {
  const bool still = length(e - eye) < 0.05f && dot(w, way) > 0.99999f; eye = e; way = w;
  if (timed > 0) each.add(timed, false); else if (barred < 0) each.value += (SMALL_US - each.value) * 0.02f;   // nothing to go by: slowly back to the guess. But if that was just seen to be wrong here, trying again would only flicker
  took.add(us - each.value * many[shown], !still);
  // What was too slow once stays barred until there is another view, or clearly less to do in this one. To work out its time
  // is not enough: what came back in front of the rest may have cost more than usual
  if (!still) barred = tried = -1;
  if (barred >= 0) { if (seen < 5) { seen++; cost = time(barred); rough = took.value; } else if (time(barred) < cost * 0.9f || took.value < rough * 0.75f) barred = -1; }
  if (took.n == 1) rest = 0; else rest++;
  const float slack = rest > 250 ? 0.02f : 0;             // what has settled stays, even if it is just at the limit
  const float AIM = aim(); const int fits = least(AIM * (1 + slack)), surely = least(AIM * (still ? 1 - slack : 0.9f));
  late = fits > shown ? late + 1 : 0; early = surely < shown && shown - 1 > barred ? early + 1 : 0;
  if (late >= 12 || (fits > shown && time(shown) > AIM * 1.15f)) { if (late >= 12 || shown == tried) { barred = shown; seen = 0; } shown = fits; tried = -1; late = rest = 0; }
  if (early >= 25) { tried = --shown; early = 20; rest = 0; }
}
float pace = 0;
static uint32_t clockAt(int parts) { return pace > 0 ? (uint32_t)(pace * (parts - stats.hidden * (1 - COVERED)) + stats.pixels * 0.02f) : hw::micros(); }   // parts: how many were drawn until now

void begin() { prepareShapes(); gameDepth = (uint16_t *)hw::pictureMemory(); detail = Detail(); }
static void forgetItems() { if (gameDepth || sharpUsers) return; giveBack(items, itemRoom * sizeof(Item)); items = nullptr; itemRoom = 0; }
void end() { gameDepth = nullptr; forgetItems(); }

void beginSharp() {
  prepareShapes();
  if (sharpUsers++ == 0) hw::pictureMode(true);
}
void endSharp() {
  if (--sharpUsers) return;
  hw::pictureMode(false);
  forgetItems();
}

static const int LARGEST_LINES = hw::W3;
#define TWO_DEPTHS(name) uint32_t name = z >> 16; z += step; name |= z & 0xFFFF0000; z += step
// Near things are drawn first, so the pixels of later ones are often hidden. Two at a time: both seen, both hidden, or one of them
static inline uint32_t hiddenHalves(uint32_t old, uint32_t a) {   // 0xFFFF in each half where the old pixel is at least as near
#ifdef __ARM_FEATURE_SIMD32
  uint32_t r; asm("usub16 %0, %1, %2\n\tsel %0, %3, %4" : "=&r"(r) : "r"(old), "r"(a), "r"(0xFFFFFFFF), "r"(0) : "cc"); return r;
#else
  return ((old & 0xFFFF) >= (a & 0xFFFF) ? 0xFFFF : 0) | (old >> 16 >= a >> 16 ? 0xFFFF0000 : 0);
#endif
}
static inline void runBehind(uint16_t *d, uint16_t *q, int n, uint32_t z, int32_t step, uint16_t color) {
  if ((uintptr_t)d & 2) { if ((z >> 16) > *d) { *d = z >> 16; *q = color; } d++; q++; z += step; n--; }
  const uint32_t two = color | color << 16;
  for (; n >= 2; n -= 2, d += 2, q += 2) {
    TWO_DEPTHS(a);
    const uint32_t h = hiddenHalves(*(uint32_t *)d, a);
    if (!h) { *(uint32_t *)d = a; *(uint32_t *)q = two; }
    else if (!(h & 0xFFFF)) { *d = a; *q = color; }
    else if (!(h >> 16)) { d[1] = a >> 16; q[1] = color; }
  }
  if (n > 0 && (z >> 16) > *d) { *d = z >> 16; *q = color; }
}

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
  // Where each line begins and ends. Going around a face, every line is crossed once on the way there and once on the way back
  static float cross[2][LARGEST_LINES];
  for (int i = 0; i < n; i++) {
    const Corner *a = &p[i], *b = &p[i + 1 == n ? 0 : i + 1];
    const int back = a->across > b->across;
    if (back) std::swap(a, b);   // the same way for both faces at this edge, so that no gap is left between them
    const int l0 = std::max(first, (int)ceilf(a->across - 0.5f)), l1 = std::min(last, (int)ceilf(b->across - 0.5f) - 1);
    if (l0 > l1) continue;
    const float slope = (b->along - a->along) / (b->across - a->across), x0 = a->along + (0.5f - a->across) * slope;
    for (int l = l0; l <= l1; l++) cross[back][l] = x0 + l * slope;
  }
  const float corner = bz - bx * (p[0].along - 0.5f) - by * (p[0].across - 0.5f);
  for (int l = first; l <= last; l++) {
    const float x0 = cross[0][l], x1 = cross[1][l];
    const int from = std::max(0, (int)ceilf(std::min(x0, x1) - 0.5f)), to = std::min(LINE - 1, (int)ceilf(std::max(x0, x1) - 0.5f) - 1), k = to - from + 1;
    if (k <= 0) continue;
    stats.pixels += k;
    runBehind(depth + l * LINE + from, picture + l * LINE + from, k, (uint32_t)clampf((corner + bx * from + by * l) * SCALE, 0, 4.29e9f), step, color);
  }
}

static inline uint16_t blend(uint16_t back, uint16_t front, int a) {   // a: 0 to 32
  uint32_t b = (back | back << 16) & 0x07E0F81F, f = (front | front << 16) & 0x07E0F81F, m = (b + (((f - b) * a) >> 5)) & 0x07E0F81F;
  return m | m >> 16;
}
static const uint32_t ALL_EDGES = 0xFFFF;
static bool smooth = false;      // soft edges, for sharp pictures. Needs everything to be drawn from far to near
static int solid = 32;           // how solid the part is, 0 to 32
static bool scenery = false;     // it is drawn before all others
static inline void fetchSoon(const void *p) {   // tells the cache what will be needed next
#ifdef __GNUC__
  __builtin_prefetch(p);
#endif
}
static void copyLine(uint16_t *to, const uint16_t *from, int n) {
  if (n & 3) { for (int i = 0; i < n; i++) to[i] = from[i]; return; }   // only small pictures; 8 bytes at once need an even place
  uint64_t *a = (uint64_t *)to; const uint64_t *b = (const uint64_t *)from; for (int i = n / 4; i > 0; i--) *a++ = *b++;
}
// From the slow memory, where it helps to ask for the next pixels before they are needed
static void copyFar(uint16_t *to, const uint16_t *from, int n) {
  uint32_t *a = (uint32_t *)to; const uint32_t *b = (const uint32_t *)from;
  for (int i = n / 16; i > 0; i--, a += 8, b += 8) {
    fetchSoon(b + 24);
    uint32_t c = b[0], d = b[1], e = b[2], f = b[3]; a[0] = c; a[1] = d; a[2] = e; a[3] = f;
    c = b[4]; d = b[5]; e = b[6]; f = b[7]; a[4] = c; a[5] = d; a[6] = e; a[7] = f;
  }
}
static void zero(uint16_t *p, int n) { uint64_t *a = (uint64_t *)p; for (int i = (n + 3) / 4; i > 0; i--) *a++ = 0; }

// True when both halves of a are at least as large as those of b
static inline bool bothReach(uint32_t a, uint32_t b) {
#ifdef __ARM_FEATURE_SIMD32
  uint32_t r; asm("usub16 %0, %1, %2\n\tsel %0, %3, %4" : "=&r"(r) : "r"(a), "r"(b), "r"(0), "r"(1) : "cc"); return r == 0;
#else
  return (a & 0xFFFF) >= (b & 0xFFFF) && a >> 16 >= b >> 16;
#endif
}
// Every write to the strip takes about the same time, whether for one pixel or for four. So: one to reach an even place,
// two to reach a place that can be divided by eight, then four at a time, and the rest.
static inline void one(uint16_t *d, uint16_t *q, uint32_t z, uint16_t color) { if ((z >> 16) >= *d) { *d = z >> 16; *q = color; } }
static inline void pair(uint16_t *d, uint16_t *q, uint32_t a, uint32_t two) {
  uint32_t old = *(uint32_t *)d;
  if (bothReach(a, old)) { *(uint32_t *)d = a; *(uint32_t *)q = two; return; }   // nearly always
  if ((a & 0xFFFF) >= (old & 0xFFFF)) { d[0] = a; q[0] = two; }
  if (a >> 16 >= old >> 16) { d[1] = a >> 16; q[1] = two; }
}
static void run(uint16_t *d, uint16_t *q, int n, uint32_t z, int32_t step, uint16_t color) {
  const uint32_t two = color | color << 16;
  if ((uintptr_t)q & 2) { one(d++, q++, z, color); z += step; n--; }
  if (n >= 2 && (uintptr_t)q & 4) { TWO_DEPTHS(a); pair(d, q, a, two); d += 2; q += 2; n -= 2; }
  const uint64_t four = two | (uint64_t)two << 32;
  for (; n >= 4; n -= 4, d += 4, q += 4) {
    TWO_DEPTHS(a); TWO_DEPTHS(b);
    uint32_t *deep = (uint32_t *)d;
    if (bothReach(a, deep[0]) && bothReach(b, deep[1])) { deep[0] = a; deep[1] = b; *(uint64_t *)q = four; }
    else { pair(d, q, a, two); pair(d + 2, q + 2, b, two); }
  }
  if (n & 2) { TWO_DEPTHS(a); pair(d, q, a, two); d += 2; q += 2; }
  if (n & 1) one(d, q, z, color);
}
// For scenery, which is drawn first: nothing can be in front of it yet
static void runFirst(uint16_t *d, uint16_t *q, int n, uint32_t z, int32_t step, uint16_t color) {
  const uint32_t two = color | color << 16;
  if ((uintptr_t)q & 2) { *d++ = z >> 16; *q++ = color; z += step; n--; }
  if (n >= 2 && (uintptr_t)q & 4) { TWO_DEPTHS(a); *(uint32_t *)d = a; *(uint32_t *)q = two; d += 2; q += 2; n -= 2; }
  const uint64_t four = two | (uint64_t)two << 32;
  for (; n >= 4; n -= 4, d += 4, q += 4) { TWO_DEPTHS(a); TWO_DEPTHS(b); ((uint32_t *)d)[0] = a; ((uint32_t *)d)[1] = b; *(uint64_t *)q = four; }
  if (n & 2) { TWO_DEPTHS(a); *(uint32_t *)d = a; *(uint32_t *)q = two; d += 2; q += 2; }
  if (n & 1) { *d = z >> 16; *q = color; }
}


// The same with soft edges. A pixel is covered as much as its middle is inside: from half a pixel outside an edge (0)
// to half a pixel inside (1). Only the outline of a part is soft (one bit per edge in 'soft'): where two faces of a
// part meet, softness would let the background shine through.
// Positions along a line are whole numbers in steps of 1/4096 pixel, which is much faster here than decimals.
struct Edge { int32_t x, slope, reach, cover; int until; };   // x: where it crosses the first line, reach: how far its soft zone goes, cover: what one pixel adds, 65536 = all, until: the line where the next edge takes over
static inline void addEdge(Edge *list, int &count, const Edge &e) { int i = count++; for (; i > 0 && list[i - 1].until > e.until; i--) list[i] = list[i - 1]; list[i] = e; }
static inline void softPixel(uint16_t *q, uint16_t *d, uint32_t z, int v, int solid, uint16_t color, uint16_t deepest, uint16_t nearest) {
  int s = (v * solid + 32768) >> 16;
  if (s <= 0) return;
  uint16_t near = z >> 16; if (near < deepest) near = deepest; if (near > nearest) near = nearest;   // it lies a little outside of the face
  if (near < *d) return;
  *q = blend(*q, color, s);
  if (s > 20) *d = near;
}
static void fillSoft(const Corner *p, int n, uint16_t color, uint32_t soft, bool scenery) {
  float a0 = p[0].across, a1 = a0, l0 = p[0].along, l1 = l0, n0 = p[0].near, n1 = n0, area = 0, bx = 0, by = 0, best = 0;
  for (int i = 1; i < n; i++) {
    const Corner &q = p[i];
    if (q.across < a0) a0 = q.across; if (q.across > a1) a1 = q.across;
    if (q.along < l0) l0 = q.along; if (q.along > l1) l1 = q.along;
    if (q.near < n0) n0 = q.near; if (q.near > n1) n1 = q.near;
    if (i + 1 == n) break;
    const Corner &r = p[i + 1];
    float ux = q.along - p[0].along, uy = q.across - p[0].across, uz = q.near - p[0].near;
    float vx = r.along - p[0].along, vy = r.across - p[0].across, vz = r.near - p[0].near, d = ux * vy - vx * uy;
    area += d;
    if (fabsf(d) > fabsf(best)) { best = d; bx = uz * vy - vz * uy; by = vz * ux - uz * vx; }
  }
  if (fabsf(best) < 1e-3f) return;
  best = 1 / best; bx *= best; by *= best;
  const int from = std::max(first3, (int)floorf(a0)), to = std::min(first3 + LINES, (int)ceilf(a1));
  if (from >= to) return;
  Edge low[10], high[10], spare[2]; int lows = 0, highs = 0; bool hasSpare[2] = {};
  struct { float b, c; bool soft; } flat[4]; int flats = 0;   // edges that run along the lines
  int wholeFrom = from, wholeTo = to;                          // between these lines the flat edges do not matter
  float turn = area > 0 ? 1 : -1;
  for (int i = 0; i < n; i++) {
    const Corner &q = p[i], &r = p[i + 1 == n ? 0 : i + 1];
    float ux = r.along - q.along, uy = r.across - q.across, len2 = ux * ux + uy * uy;
    if (len2 < 1e-6f) continue;
    bool s = soft >> i & 1, below = uy * turn < 0; float rise = 1;
    int starts = (int)ceilf(std::min(q.across, r.across) - 0.5f), until = (int)ceilf(std::max(q.across, r.across) - 0.5f);
    bool tiny = starts == until;   // it lies between the middles of two lines
    if (s || tiny) {
      float k = turn / sqrtf(len2); rise = fabsf(uy * k);
      if (tiny ? fabsf(ux) > 4 * fabsf(uy) : rise < 1e-3f) {   // (nearly) along the lines: it covers whole lines more or less
        if (flats == 4) continue;
        float b = ux * k, e = -b * (q.across + r.across) * 0.5f, at = ((s ? 0.5f : 0) - e) / b;   // completely covered on one side of 'at'
        flat[flats++] = { b, e, s };
        if (b > 0) wholeFrom = std::max(wholeFrom, (int)ceilf(at - 0.5f)); else wholeTo = std::min(wholeTo, (int)floorf(at - 0.5f) + 1);
        continue;
      }
    }
    // Two faces that share an edge must get exactly the same numbers for it, or single pixels between them stay empty.
    // So always start from the same end, and at the first line of the strip instead of the first line of the face.
    const Corner &s0 = q.across < r.across ? q : r, &s1 = q.across < r.across ? r : q;
    float slope = (s1.along - s0.along) / (s1.across - s0.across);
    Edge e;
    e.slope = (int32_t)(slope * 4096); e.until = until;
    e.x = (int32_t)(clampf(s0.along + (first3 + 0.5f - s0.across) * slope - 0.5f, -2e5f, 2e5f) * 4096) + e.slope * (from - first3);
    e.reach = s ? (int32_t)(2048 / rise) : 0; e.cover = s ? (int32_t)(rise * 65536) : 0;
    if (tiny) { spare[below] = e; hasSpare[below] = true; }   // counts only when there is no other
    else if (below) addEdge(low, lows, e); else addEdge(high, highs, e);
  }
  if (!lows && hasSpare[1]) low[lows++] = spare[1];
  if (!highs && hasSpare[0]) high[highs++] = spare[0];
  if (!lows || !highs) return;
  const float SCALE = 65535.0f * 65536.0f;
  const int32_t step = (int32_t)clampf(bx * SCALE, -2.1e9f, 2.1e9f), stepLine = (int32_t)clampf(by * SCALE, -2.1e9f, 2.1e9f);
  // Depth at the left end of the line. It may run over, but at the pixels of the face it is right again
  uint32_t zLine = (uint32_t)clampf(n0 * SCALE, 0, 4.29e9f);
  { const Corner *b = p; for (int i = 1; i < n; i++) if (p[i].near < b->near) b = p + i;
    zLine += (uint32_t)(int64_t)((by * (from + 0.5f - b->across) + bx * (0.5f - b->along)) * SCALE); }
  const uint16_t deepest = (uint16_t)(n0 * 65535), nearest = (uint16_t)(n1 * 65535);
  const int32_t lowest = (int32_t)((l0 - 1) * 4096), highest = (int32_t)(l1 * 4096);
  const int LENGTH = LINE, solidness = solid; uint32_t pixels = 0;
  uint16_t *d = depth + (from - first3) * LENGTH, *q = picture + (from - first3) * LENGTH;
  stats.lines += to - from;
  for (int l = from, i = 0, j = 0; l < to;) {
    // Until one of them ends, the same two edges are the borders
    while (i + 1 < lows && l >= low[i].until) i++;
    while (j + 1 < highs && l >= high[j].until) j++;
    int end = to;
    if (i + 1 < lows && low[i].until < end) end = low[i].until;
    if (j + 1 < highs && high[j].until < end) end = high[j].until;
    const Edge &a = low[i], &b = high[j];
    const int32_t aSlope = a.slope, bSlope = b.slope, aReach = a.reach, bReach = b.reach, aCover = a.cover >> 4, bCover = b.cover >> 4;
    int32_t ax = a.x + aSlope * (l - from), bx = b.x + bSlope * (l - from);
    for (; l < end; l++, d += LENGTH, q += LENGTH, zLine += stepLine, ax += aSlope, bx += bSlope) {
      int32_t out = ax - aReach, out2 = bx + bReach;
      if (out < lowest) out = lowest; if (out2 > highest) out2 = highest;
      int x0 = (out + 4095) >> 12, x1 = (out2 + 4095) >> 12;
      if (x0 < 0) x0 = 0; if (x1 > LENGTH) x1 = LENGTH;
      if (x0 >= x1) continue;
      int f0 = (ax + aReach + 4095) >> 12, f1 = (bx - bReach + 4095) >> 12;   // f0 to f1 is covered completely
      if (f0 < x0) f0 = x0; if (f1 > x1) f1 = x1;
      // How much of a pixel is covered, seen from each border
      auto fromLow = [&](int x) { return aReach ? 32768 + ((((x << 12) - ax) >> 4) * aCover >> 4) : 65536; };
      auto fromHigh = [&](int x) { return bReach ? 32768 + (((bx - (x << 12)) >> 4) * bCover >> 4) : 65536; };
      if (l < wholeFrom || l >= wholeTo || f0 >= f1) {   // everything is soft: the first and last line, and thin faces
        float v = 1, c = l + 0.5f;
        for (int k = 0; k < flats; k++) { float w = flat[k].b * c + flat[k].c; w = flat[k].soft ? w + 0.5f : w > 0 ? 1.0f : 0.0f; if (w < v) v = w; }
        int whole = (int)(v * 65536);
        if (whole < 1300) continue;
        pixels += x1 - x0;
        uint32_t z = zLine + (uint32_t)step * x0;
        for (int x = x0; x < x1; x++, z += step) {
          int v = fromLow(x), w = fromHigh(x); if (w < v) v = w; if (v > whole) v = whole;
          if (v > 0) softPixel(q + x, d + x, z, v, solidness, color, deepest, nearest);
        }
        continue;
      }
      pixels += x1 - x0;
      if (x0 < f0) { uint32_t z = zLine + (uint32_t)step * x0; int v = fromLow(x0); for (int x = x0; x < f0; x++, z += step, v += a.cover) if (v > 0) softPixel(q + x, d + x, z, v, solidness, color, deepest, nearest); }
      uint32_t z = zLine + (uint32_t)step * f0;
      if (scenery) runFirst(d + f0, q + f0, f1 - f0, z, step, color);
      else if (solidness == 32) run(d + f0, q + f0, f1 - f0, z, step, color);
      else for (int x = f0; x < f1; x++, z += step) if ((z >> 16) >= d[x]) q[x] = blend(q[x], color, solidness);
      if (f1 < x1) { uint32_t z = zLine + (uint32_t)step * f1; int v = fromHigh(f1); for (int x = f1; x < x1; x++, z += step, v -= b.cover) if (v > 0) softPixel(q + x, d + x, z, v, solidness, color, deepest, nearest); }
    }
  }
  stats.pixels += pixels;
}

static bool quickly = false;     // only every second column
static float focus, focusX;   // how many pixels one stud is at distance 1. focusX: from left to right, half as many in quick pictures
static inline Corner toScreen(V3 v) { float near = 1 / v.z; return { LINE * 0.5f + v.y * focus * near, across3 * 0.5f + v.x * focusX * near, near * front }; }
static void note(const Corner *p, int n, uint16_t color, uint32_t soft) {
  float a0 = 1e9f, a1 = -1e9f, l0 = 1e9f, l1 = -1e9f;
  for (int i = 0; i < n; i++) { a0 = std::min(a0, p[i].across); a1 = std::max(a1, p[i].across); l0 = std::min(l0, p[i].along); l1 = std::max(l1, p[i].along); }
  if (a1 < -0.5f || a0 > across3 + 0.5f || l1 < -0.5f || l0 > LINE + 0.5f) return;
  int from = (int)clampf(floorf((a0 - 0.5f) / LINES), 0, across3 / LINES - 1), to = (int)clampf(floorf((a1 + 0.5f) / LINES), from, across3 / LINES - 1);
  size_t size = (sizeof(Note) + (n - 1) * sizeof(Corner)) / 4;
  if (noteSize + size > noteRoom || refCount + to - from >= MAX_REFS) { stats.missed++; return; }
  Note &t = *(Note *)(notes + noteSize);
  t.color = color; t.count = n; t.solid = solid; t.soft = soft; t.scenery = scenery; memcpy(t.corners, p, n * sizeof(Corner));
  for (int k = from; k <= to; k++) {
    tight.refs[refCount] = { (uint16_t)noteSize, LAST };
    if (firstRef[k] == LAST) firstRef[k] = refCount; else tight.refs[lastRef[k]].next = refCount;
    lastRef[k] = refCount++;
  }
  noteSize += size;
}
// A photo is noted with count 0 and these numbers behind it
struct PhotoNote { Note head; const Photo *photo; float along, across, near, uAlong, uAcross, uNear, vAlong, vAcross, vNear; };   // where its bottom left corner is, and what changes with every pixel of it, to the right (u) and up (v)
static int gray = 0;             // 0 to 32
void setGray(float amount) { gray = (int)(clampf(amount, 0, 1) * 32 + 0.5f); }
static inline uint16_t grayOf(int l) { return l << 11 | (l << 1 | l >> 4) << 5 | l; }   // l: 0 to 31
static inline uint16_t toned(uint16_t c) { return blend(c, grayOf(((c >> 11) * 77 + (c >> 6 & 31) * 150 + (c & 31) * 29 + 128) >> 8), gray); }

static void notePhoto(const Photo *p, V3 c, V3 x, V3 y) {
  if (c.z < NEAR * 2) return;
  Corner o = toScreen(c - x - y), r = toScreen(c + x - y), t = toScreen(c - x + y);
  // Use a smaller version when it is far away, or it would flicker
  float size = sqrtf((t.along - o.along) * (t.along - o.along) + (t.across - o.across) * (t.across - o.across));
  while (p->smaller && p->smaller->smaller && size < p->h * 0.7f) p = p->smaller;
  PhotoNote n = {};
  n.photo = p; n.along = o.along; n.across = o.across; n.near = o.near;
  n.uAlong = (r.along - o.along) / p->w; n.uAcross = (r.across - o.across) / p->w; n.vAlong = (t.along - o.along) / p->h; n.vAcross = (t.across - o.across) / p->h; n.uNear = (r.near - o.near) / p->w; n.vNear = (t.near - o.near) / p->h;
  // Upright and nearly at its own size: exactly at its own size, on whole pixels, is sharper
  if (fabsf(n.uAlong) < 0.002f && fabsf(n.vAcross) < 0.002f && fabsf(n.vAlong - 1) < 0.03f) { n.uAlong = n.vAcross = 0; n.along = roundf(n.along); n.vAlong = 1; n.uAcross = quickly ? 0.5f : 1; n.across = quickly ? roundf(n.across * 2) / 2 : roundf(n.across); }
  float a0 = n.across + std::min(0.0f, n.uAcross * p->w) + std::min(0.0f, n.vAcross * p->h), a1 = n.across + std::max(0.0f, n.uAcross * p->w) + std::max(0.0f, n.vAcross * p->h);
  if (a1 < 0 || a0 > across3) return;
  int from = (int)clampf(floorf(a0 / LINES), 0, across3 / LINES - 1), to = (int)clampf(floorf(a1 / LINES), from, across3 / LINES - 1); size_t room = sizeof(PhotoNote) / 4;
  if (noteSize + room > noteRoom || refCount + to - from >= MAX_REFS) { stats.missed++; return; }
  n.head.solid = solid; memcpy(notes + noteSize, &n, sizeof n);
  for (int k = from; k <= to; k++) {
    tight.refs[refCount] = { (uint16_t)noteSize, LAST };
    if (firstRef[k] == LAST) firstRef[k] = refCount; else tight.refs[lastRef[k]].next = refCount;
    lastRef[k] = refCount++;
  }
  noteSize += room; stats.faces++;
}
static void drawPhoto(const PhotoNote &n) {
  const Photo &p = *n.photo; const int solidness = n.head.solid;
  float det = n.uAlong * n.vAcross - n.uAcross * n.vAlong;
  if (fabsf(det) < 1e-6f) return;
  const float du = n.vAcross / det, dv = -n.uAcross / det;   // how the place in the photo changes with every pixel along a line
  for (int l = 0; l < LINES; l++) {
    float dy = first3 + l + 0.5f - n.across, u0 = ((0.5f - n.along) * n.vAcross - dy * n.vAlong) / det, v0 = (dy * n.uAlong - (0.5f - n.along) * n.uAcross) / det, from = 0, to = LINE;
    auto inside = [&](float s, float d, float size) {   // the part of the line where 0 <= s + d * x < size
      if (fabsf(d) < 1e-6f) { if (s < 0 || s >= size) to = 0; return; }
      float a = -s / d, b = (size - s) / d; from = std::max(from, std::min(a, b)); to = std::min(to, std::max(a, b));
    };
    inside(u0, du, p.w); inside(v0, dv, p.h);
    int x = (int)ceilf(from), end = (int)ceilf(to);
    if (x >= end) continue;
    int32_t u = (int32_t)((u0 + du * x) * 65536), v = (int32_t)((v0 + dv * x) * 65536); const int32_t stepU = (int32_t)(du * 65536), stepV = (int32_t)(dv * 65536);
    uint16_t *d = depth + l * LINE, *q = picture + l * LINE;
    int32_t z = (int32_t)((n.near + n.uNear * (u0 + du * x) + n.vNear * (v0 + dv * x)) * 65535 * 256); const int32_t stepZ = (int32_t)((n.uNear * du + n.vNear * dv) * 65535 * 256);
    if (!stepU && stepV == 65536 && !stepZ && p.solid && solidness == 32) {   // upright and at its own size: four pixels at a time, most are completely solid or empty
      const uint16_t near = z >> 8; const uint32_t nears = near | near << 16; const size_t place = (size_t)(u >> 16) * p.h + (v >> 16);
      const uint16_t *c = p.color + place; const uint8_t *s = p.solid + place;
      for (; x + 4 <= end; x += 4, c += 4, s += 4) {
        if (!(x & 12)) fetchSoon(c + 24);
        uint32_t four; memcpy(&four, s, 4);
        if (!four) continue;
        uint32_t a, b; memcpy(&a, d + x, 4); memcpy(&b, d + x + 2, 4);
        if (four == 0xFFFFFFFF && bothReach(nears, a) && bothReach(nears, b)) {
          memcpy(d + x, &nears, 4); memcpy(d + x + 2, &nears, 4);
          if (gray) for (int k = 0; k < 4; k++) q[x + k] = toned(c[k]); else { memcpy(&a, c, 4); memcpy(&b, c + 2, 4); memcpy(q + x, &a, 4); memcpy(q + x + 2, &b, 4); }
          continue;
        }
        for (int k = 0; k < 4; k++) if (s[k] > 4 && near >= d[x + k]) { uint16_t o = gray ? toned(c[k]) : c[k]; q[x + k] = s[k] > 250 ? o : blend(q[x + k], o, (s[k] + 4) >> 3); if (s[k] > 127) d[x + k] = near; }
      }
      u = (int32_t)(u0 * 65536); v = (int32_t)((v0 + dv * x) * 65536);
    }
    for (; x < end; x++, u += stepU, v += stepV, z += stepZ) {
      unsigned i = u >> 16, j = v >> 16; const uint16_t near = z >> 8;
      if (i >= (unsigned)p.w || j >= (unsigned)p.h || near < d[x]) continue;
      size_t place = i * p.h + j; int a = p.solid ? (p.solid[place] * solidness + 127) >> 8 : solidness;
      if (a <= 0) continue;
      uint16_t c = p.color[place]; if (gray) c = toned(c);
      if (a >= 31) q[x] = c; else q[x] = blend(q[x], c, a);
      if (a > 16) d[x] = near;
    }
  }
}
static void drawNotes(int k) {
  for (uint16_t r = firstRef[k]; r != LAST; r = tight.refs[r].next) { hw::carryOn(); const Note &t = *(const Note *)(notes + tight.refs[r].note); if (!t.count) { drawPhoto(*(const PhotoNote *)&t); continue; } solid = t.solid; fillSoft(t.corners, t.count, t.color, t.soft, t.scenery); }
}
static inline void show(const Corner *p, int n, uint16_t color, uint32_t soft) { if (smooth) note(p, n, color, soft); else fill(p, n, color); stats.faces++; }

// A face that may reach behind the camera. Points are in camera space, with z pointing away from the viewer.
static void face(const V3 *v, int n, uint16_t color, uint32_t soft) {
  Corner out[10]; int k = 0;
  for (int i = 0; i < n; i++) {
    const V3 &a = v[i], &b = v[i + 1 == n ? 0 : i + 1];
    bool in = a.z >= NEAR;
    if (in) out[k++] = toScreen(a); else soft = 0;   // a cut face has other edges
    if (in != (b.z >= NEAR)) out[k++] = toScreen(lerp(a, b, (NEAR - a.z) / (b.z - a.z)));
  }
  if (k >= 3) show(out, k, color, soft);
}

static V3 sun, ambient, bright;
static inline uint16_t shade(Rgb c, float toSun, bool glows) {
  if (glows) { uint16_t o = (c.r >> 3) << 11 | (c.g >> 2) << 5 | c.b >> 3; return gray && smooth ? toned(o) : o; }
  float s = std::max(0.0f, toSun);
  int r = std::min(255.0f, c.r * (ambient.x + bright.x * s)), g = std::min(255.0f, c.g * (ambient.y + bright.y * s)), b = std::min(255.0f, c.b * (ambient.z + bright.z * s));
  uint16_t o = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
  return gray && smooth ? toned(o) : o;
}

static void drawBox(const Body &b, V3 c, V3 x, V3 y, V3 z) {   // centre and half edges in camera space
  static const uint8_t SIDE[6][4] = { { 1, 3, 7, 5 }, { 0, 4, 6, 2 }, { 2, 6, 7, 3 }, { 0, 1, 5, 4 }, { 4, 5, 7, 6 }, { 0, 2, 3, 1 } };
  V3 p[8], low = c - z, high = c + z, xy = x + y, yx = x - y;
  p[0] = low - xy; p[1] = low + yx; p[2] = low - yx; p[3] = low + xy; p[4] = high - xy; p[5] = high + yx; p[6] = high - yx; p[7] = high + xy;
  Corner s[8]; bool whole = true;
  for (V3 &v : p) if (v.z < NEAR) { whole = false; break; }
  if (whole) for (int i = 0; i < 8; i++) s[i] = toScreen(p[i]);
  const V3 *axes[3] = { &x, &y, &z };
  const CF &at = b.shownAt(); const V3 world[3] = { at.right(), at.up(), at.back() };
  int seen[3]; uint8_t near[8] = {};   // near: for every corner, which of the seen sides touch it
  for (int i = 0; i < 3; i++) {
    float toward = dot(*axes[i], c), own = dot(*axes[i], *axes[i]);
    seen[i] = toward + own < 0 ? 0 : own - toward < 0 ? 1 : -1;   // at most one of two opposite sides can be seen
    if (seen[i] >= 0) for (int k = 0; k < 4; k++) near[SIDE[i * 2 + seen[i]][k]] |= 1 << i;
  }
  for (int i = 0; i < 3; i++) {
    if (seen[i] < 0) continue;
    float light = dot(world[i], sun);
    const uint8_t *q = SIDE[i * 2 + seen[i]];
    uint16_t color = shade(b.color, seen[i] ? -light : light, b.glows);
    uint32_t soft = 0;   // an edge belongs to the outline if no other side that is seen shares it
    for (int k = 0; k < 4; k++) if (!(near[q[k]] & near[q[(k + 1) & 3]] & ~(1 << i))) soft |= 1 << k;
    if (whole) { Corner f[4] = { s[q[0]], s[q[1]], s[q[2]], s[q[3]] }; show(f, 4, color, soft); }
    else { V3 f[4] = { p[q[0]], p[q[1]], p[q[2]], p[q[3]] }; face(f, 4, color, soft); }
  }
}

// The face that every Roblox head has, in a few flat pieces. They count as a hundredth nearer than they are, so that the
// head does not cover them
static void drawFace(const Body &b, V3 c, V3 x, V3 y, V3 z) {
  const V3 front3 = c - z;   // the front of a part looks along its -z
  if (dot(z, front3) < 0 || front3.z < 1.5f || (LINE * 0.5f) * b.half.y / front3.z < 1.2f) return;   // turned away, too close, or smaller than a few pixels
  static const float PIECES[][4] = { { -0.3f, 0.2f, 0.1f, 0.2f }, { 0.3f, 0.2f, 0.1f, 0.2f }, { 0, -0.42f, 0.34f, 0.07f }, { -0.4f, -0.3f, 0.08f, 0.09f }, { 0.4f, -0.3f, 0.08f, 0.09f } };   // middle and half size; the head reaches from -1 to 1
  for (auto &p : PIECES) {
    const V3 m = front3 + x * p[0] + y * p[1], u = x * p[2], v = y * p[3]; const V3 at[4] = { m - u - v, m + u - v, m + u + v, m - u + v };
    Corner k[4]; for (int i = 0; i < 4; i++) { k[i] = toScreen(at[i]); k[i].near *= 1.01f; }
    show(k, 4, 0x18C5, 0);
  }
}

static void drawMesh(const Body &b, V3 c, V3 x, V3 y, V3 z) {
  const Mesh *own = b.mesh(); const Mesh &m = own ? *own : b.shape == BALL && b.radius * 0.58f * focus < (smooth ? 40 : 16) * c.z ? smallBall() : meshOf(b.shape);
  const CF &at = b.shownAt(); V3 *p = tight.points;
  for (int i = 0; i < m.cornerCount; i++) p[i] = c + x * m.corners[i].x + y * m.corners[i].y + z * m.corners[i].z;
  V3 per = { 1 / b.half.x, 1 / b.half.y, 1 / b.half.z };   // stretching a shape turns its faces the other way
  uint8_t *const seen = tight.seen;
  for (int i = 0; i < m.faceCount; i++) {   // z is mirrored here, so a face seen from behind has a negative product
    const Face &f = m.faces[i]; V3 a = p[f.corner[0]];
    seen[i] = dot(cross(p[f.corner[1]] - a, p[f.corner[2]] - a), a) > 0;
  }
  for (int i = 0; i < m.faceCount; i++) {
    if (!seen[i]) continue;
    const Face &f = m.faces[i];
    V3 v[8]; uint32_t soft = 0;
    for (int k = 0; k < f.count; k++) { v[k] = p[f.corner[k]]; uint16_t o = m.beside[i * 8 + k]; if (o == NO_FACE || !seen[o]) soft |= 1 << k; }
    V3 n = unit({ f.normal.x * per.x, f.normal.y * per.y, f.normal.z * per.z });
    face(v, f.count, shade(m.colors ? m.colors[i] : b.color, dot(rotate(at, n), sun), b.glows), soft);
  }
}

static void clear(const Light &light, bool again = false) {   // again: with the same light and size as the last time
  // The screen has only 32 steps of red and blue, which shows as stripes in a soft sky. So for sharp pictures four
  // slightly different columns take turns, which the eye mixes.
  alignas(8) static uint16_t line[4][hw::H];
  static const float MIX[4][4] = { { 0.06f, 0.56f, 0.19f, 0.69f }, { 0.81f, 0.31f, 0.94f, 0.44f }, { 0.25f, 0.75f, 0.13f, 0.63f }, { 1, 0.5f, 0.88f, 0.38f } };
  int kinds = smooth ? 4 : 1;
  if (!again) for (int k = 0; k < kinds; k++) for (int i = 0; i < LINE; i++) {
    float t = (float)i / LINE, e = smooth ? MIX[k][i & 3] : 0;   // from the bottom up
    float r = light.skyBottom.r + (light.skyTop.r - light.skyBottom.r) * t, g = light.skyBottom.g + (light.skyTop.g - light.skyBottom.g) * t, b = light.skyBottom.b + (light.skyTop.b - light.skyBottom.b) * t;
    if (gray && smooth) { float m = r * 0.3f + g * 0.59f + b * 0.11f, w = gray / 32.0f; r += (m - r) * w; g += (m - g) * w; b += (m - b) * w; if (gray == 32) { line[k][i] = grayOf(std::min(31, (int)(m / 8 + e))); continue; } }
    line[k][i] = std::min(31, (int)(r / 8 + e)) << 11 | std::min(63, (int)(g / 4 + e)) << 5 | std::min(31, (int)(b / 8 + e));
  }
  for (int l = 0; l < LINES; l++) copyLine(picture + l * LINE, line[l & (kinds - 1)], LINE);
  zero(depth, LINE * LINES);
}

static float focusOf(const View &v, float height) { return height * 0.5f / tanf(v.fov * (float)M_PI / 360); }

// ---- Leaving out what is hidden ----
// Behind a wall there is often half of the world. Once the nearest things are drawn, 'wall' holds for each tile of
// 16 x 16 pixels the farthest depth in it. A part that lies behind all tiles it could touch does not have to be drawn.
static uint16_t wall[hw::W3 / TILE][hw::H3 / TILE]; static bool walls = false;
static inline uint32_t farther(uint32_t a, uint32_t b) {   // the smaller one, for both halves
#ifdef __ARM_FEATURE_SIMD32
  uint32_t r; asm("usub16 %0, %1, %2\n\tsel %0, %2, %1" : "=&r"(r) : "r"(a), "r"(b) : "cc"); return r;
#else
  return std::min(a & 0xFFFF, b & 0xFFFF) | std::min(a >> 16, b >> 16) << 16;
#endif
}
static void findWalls() {
  for (int x = 0; x < hw::W3 / TILE; x++) for (int y = 0; y < hw::H3 / TILE; y++) {
    const uint32_t *d = (const uint32_t *)(depth + x * TILE * LINE + y * TILE); uint32_t m = 0xFFFFFFFF;
    for (int l = 0; l < TILE && m; l++, d += LINE / 2) for (int i = 0; i < TILE / 2; i++) m = farther(m, d[i]);
    wall[x][y] = std::min(m & 0xFFFF, m >> 16);
  }
  walls = true;
}
static bool hidden(V3 c, V3 x, V3 y, V3 z) {   // centre and half edges in camera space
  const V3 e = { fabsf(x.x) + fabsf(y.x) + fabsf(z.x), fabsf(x.y) + fabsf(y.y) + fabsf(z.y), fabsf(x.z) + fabsf(y.z) + fabsf(z.z) };
  const float z0 = c.z - e.z, z1 = c.z + e.z;
  if (z0 <= NEAR) return false;
  const float near = 1 / z0, far = 1 / z1; const uint32_t nearest = (uint32_t)(near * front * 65535) + 2;
  auto low = [&](float v) { return v * focus * (v > 0 ? far : near); }; auto high = [&](float v) { return v * focus * (v > 0 ? near : far); };
  const int x0 = std::max(0, (int)(LINES * 0.5f + low(c.x - e.x) - 1)) / TILE, x1 = std::min(LINES - 1, std::max(0, (int)(LINES * 0.5f + high(c.x + e.x) + 1))) / TILE;
  const int y0 = std::max(0, (int)(LINE * 0.5f + low(c.y - e.y) - 1)) / TILE, y1 = std::min(LINE - 1, std::max(0, (int)(LINE * 0.5f + high(c.y + e.y) + 1))) / TILE;
  for (int i = x0; i <= x1; i++) for (int k = y0; k <= y1; k++) if (wall[i][k] < nearest) return false;
  return true;
}

static V3 right, up, ahead;
static int count = 0, inView = 0;    // the first ones are drawn, in this order; behind them lies what is left out
// Finds out what can be seen, and sorts it
static void prepare(Scene &scene) {
  stats = {}; count = inView = 0;
  focus = focusOf(scene.view, LINE); focusX = quickly ? focus / 2 : focus;
  sun = unit(scene.light.sun); ambient = scene.light.ambient; bright = scene.light.bright;

  if (itemRoom < scene.count()) {
    giveBack(items, itemRoom * sizeof(Item));
    itemRoom = scene.count() + 64;
    items = (Item *)take(itemRoom * sizeof(Item));
    if (!items) { itemRoom = 0; return; }
  }
  const CF &cam = scene.view.cf;
  right = cam.right(); up = cam.up(); ahead = -cam.back();
  float sideX = across3 * 0.5f / focusX, sideY = LINE * 0.5f / focus;   // slopes of the edges of the view
  float wideX = sqrtf(1 + sideX * sideX), wideY = sqrtf(1 + sideY * sideY);
  int n = 0; float closest = 1e6f;
  for (int id = 0, top = scene.top(); id < top; id++) {
    Body &b = scene[id];
    if (!b.used || !b.visible || b.transparency > 250) continue;
    V3 d = b.shownAt().p - cam.p;
    float z = dot(d, ahead), r = b.radius;
    if (z < -r || fabsf(dot(d, right)) > z * sideX + r * wideX || fabsf(dot(d, up)) > z * sideY + r * wideY) continue;
    if (z > r && r * focus < z * (smooth ? 0.3f : 0.6f)) continue;   // smaller than a pixel
    closest = std::min(closest, z - r);
    Item &t = items[n++]; t.key = r > 40 || b.mesh() ? 1e6f + z : z; t.id = id; t.step = LARGE;    // near things first; floors last, because most of them is hidden
    if (smooth || z <= r || b.group) continue;   // characters always stay
    union { float f; int32_t i; } size = { r * focus / (z * 0.6f) }; const int step = std::max(0, (int)(size.i - 0x3F800000) >> 20);   // a float is nearly a logarithm already
    if (step >= LARGE) continue;
    const float per = focus / z;
    auto tile = [](float middle, int size, uint8_t &first) { const int a = (int)clampf(middle - 7, 0, size - 1) / TILE, b = (int)clampf(middle + 7, 0, size - 1) / TILE; first = a; return b > a; };
    t.step = step; t.more = tile(across3 * 0.5f + dot(d, right) * per, LINES, t.x) | tile(LINE * 0.5f + dot(d, up) * per, LINE, t.y) << 1;
    t.near = (uint16_t)std::min(65535.0f, NEAR * 65535 / (z - r) + 2);
  }
  inView = n;
  if (!smooth && detail.shown) for (int i = 0; i < n;) if (items[i].step < detail.shown) std::swap(items[i], items[--n]); else i++;
  if (smooth) std::sort(items, items + n, [](const Item &a, const Item &b) { return a.key > b.key; });
  else std::sort(items, items + n, [](const Item &a, const Item &b) { return a.key < b.key; });
  count = stats.drawn = n; stats.leftOut = inView - n; stats.step = detail.shown;
  front = smooth ? std::max(NEAR, closest * 0.95f) : NEAR;
}
static void drawItems(Scene &scene) {
  const V3 eye = scene.view.cf.p;
  walls = false;
  const bool many = !smooth && count >= 60;   // looking for walls takes 0.3 ms
  // Reading the clock takes as long as drawing a tenth of a part. So only rows of small things are timed, not single ones
  int rowEnd = 0, hiddenThen = 0; uint32_t rowBegan = 0; float us = 0, parts = 0;
  auto endRow = [&](int i) { if (!rowBegan) return; us += clockAt(i) - rowBegan + 1; parts -= (stats.hidden - hiddenThen) * (1 - COVERED); rowBegan = 0; };
  for (int i = 0; i < count; i++) {
    const bool look = many && (i == count / 5 || i == count / 2);
    if (look || (many && i >= rowEnd)) {
      endRow(i); if (look) findWalls();
      rowEnd = i; while (rowEnd < count && items[rowEnd].step < LARGE) rowEnd++;
      if (rowEnd - i >= 8) { rowBegan = clockAt(i) + 1; hiddenThen = stats.hidden; parts += rowEnd - i; } else if (rowEnd == i) rowEnd++;
    }
    const Body &b = scene[items[i].id];
    const CF &at = b.shownAt(); V3 d = at.p - eye;
    solid = 32 - (b.transparency * 32 + 127) / 255; scenery = b.mesh() && solid == 32;
    auto see = [&](V3 v) { return V3{ dot(v, right), dot(v, up), dot(v, ahead) }; };
    V3 c = see(d), x = see(at.right()) * b.half.x, y = see(at.up()) * b.half.y, z = see(at.back()) * b.half.z;
    if (walls && hidden(c, x, y, z)) { stats.hidden++; continue; }
    if (b.isPhoto) { if (smooth) notePhoto(b.photo(), c, x, y); }
    else if (b.shape == BOX && !b.special) { drawBox(b, c, x, y, z); if (b.face) drawFace(b, c, x, y, z); } else drawMesh(b, c, x, y, z);
  }
  endRow(count);
  if (!smooth) detail.timed = parts >= 24 ? us / parts : 0;
}
// What will there be time for in the next picture?
static void plan(const Scene &scene, uint32_t began) {
  static float own = 0; const uint32_t start = hw::micros();   // planning takes time too, up to 2 ms. That of the last picture is close enough
  for (float &k : detail.many) k = 0;
  if (inView >= 60) findWalls(); else walls = false;
  for (int i = 0; i < inView; i++) {
    const Item &t = items[i]; const int x1 = t.x + (t.more & 1), y1 = t.y + (t.more >> 1);
    if (t.step < LARGE) detail.many[t.step] += walls && wall[t.x][t.y] >= t.near && wall[x1][t.y] >= t.near && wall[t.x][y1] >= t.near && wall[x1][y1] >= t.near ? COVERED : 1;
  }
  for (int k = LARGE; k > 0; k--) detail.many[k - 1] += detail.many[k];
  const float us = pace > 0 ? (float)clockAt(count) : (float)(start - began) + own;
  detail.choose(us, scene.view.cf.p, ahead);
  own = (float)(hw::micros() - start);
}

void draw(Scene &scene) {
  uint32_t t0 = hw::micros();
  LINE = hw::H3; LINES = across3 = hw::W3; first3 = 0; smooth = false;
  picture = hw::picture3d(); depth = gameDepth;
  prepare(scene);
  clear(scene.light);
  uint32_t t1 = hw::micros();
  drawItems(scene);
  plan(scene, t0);
  stats.sortUs = t1 - t0; stats.drawUs = hw::micros() - t1;
}

static void prepareNotes(Scene &scene) {
  smooth = true; depth = tight.depth;
  noteSize = 0; refCount = 0;
  for (int k = 0; k < hw::STRIPS; k++) firstRef[k] = LAST;
  prepare(scene);
  drawItems(scene);
}

static Scene *toDraw = nullptr;
static const uint16_t *backdrop = nullptr; static uint16_t *backdropOut = nullptr;   // the one in use; and where to draw a new one
// Quick pictures use a copy with half as many pixels each way. It lies behind the notes, in the same memory bank, because
// the slow memory cannot deliver the large one fast enough while the finished strips are written to it.
static const size_t HALF_AT = 64000; static uint16_t *const halfBackdrop = (uint16_t *)hw::spareBank() + HALF_AT / 2;
void useBackdrop(const uint16_t *pixels) { backdrop = pixels; noteRoom = (pixels ? HALF_AT : hw::SPARE_SIZE) / 4; }
void drawSharp(Scene &scene, bool quick) { toDraw = &scene; quickly = quick; hw::runTight([] {
  Scene &scene = *toDraw;
  uint32_t t0 = hw::micros();
  const int strips3 = quickly ? hw::STRIPS / 2 : hw::STRIPS;
  LINE = hw::H; LINES = hw::STRIP; across3 = strips3 * hw::STRIP;
  prepareNotes(scene);
  uint32_t t1 = hw::micros(), waited = hw::waited();
  for (int k = 0; k < strips3; k++) {
    picture = strips + (k & 1) * hw::STRIP * hw::H; first3 = k * hw::STRIP;
    if (backdrop && !backdropOut && !quickly && firstRef[k] == LAST) {   // nothing in front of the backdrop here: the graphics unit can do it alone
      uint32_t c = hw::micros(); hw::sendStrip(k, backdrop + first3 * LINE); stats.copyUs += hw::micros() - c;
      continue;
    }
    uint32_t a = hw::micros();
    if (backdrop && !backdropOut) {   // a finished picture instead of the sky
      if (quickly) {
        const uint16_t *from = halfBackdrop + first3 * (LINE / 2); uint32_t *to = (uint32_t *)picture;
        for (int i = LINES * LINE / 2; i > 0; i--) { uint32_t c = *from++; *to++ = c | c << 16; }
      } else for (int l = 0; l < LINES; l++) copyFar(picture + l * LINE, backdrop + (first3 + l) * LINE, LINE);
      zero(depth, LINE * LINES);
    } else clear(scene.light, k > 0);
    uint32_t b = hw::micros();
    drawNotes(k);
    uint32_t c = hw::micros();
    if (backdropOut) copyLine(backdropOut + first3 * LINE, picture, LINE * LINES);
    else if (quickly) hw::sendWideStrip(k, picture); else hw::sendStrip(k, picture);   // waits for the one before
    stats.clearUs += b - a; stats.copyUs += hw::micros() - c;
  }
  uint32_t c = hw::micros();
  if (!backdropOut) hw::finishStrips();
  waited = hw::waited() - waited;
  stats.copyUs += hw::micros() - c - waited;
  stats.sortUs = t1 - t0; stats.drawUs = hw::micros() - t1 - waited;
  quickly = false;
}); }

void drawBackdrop(Scene &scene, uint16_t *out) {
  noteRoom = hw::SPARE_SIZE / 4;
  backdropOut = out; drawSharp(scene); backdropOut = nullptr;
  uint16_t *to = halfBackdrop;
  for (int x = 0; x < hw::W; x += 2) {
    const uint16_t *a = out + x * hw::H, *b = a + hw::H;
    for (int y = 0; y < hw::H; y += 2, a += 2, b += 2) {   // the average of four pixels
      uint32_t s = 0, g = 0; for (uint16_t c : { a[0], a[1], b[0], b[1] }) { s += (uint32_t)(c >> 11) << 16 | (c & 31); g += c >> 5 & 63; }
      *to++ = (s >> 18) << 11 | (g >> 2) << 5 | (s & 0xFFFF) >> 2;
    }
  }
}

void drawSmall(Scene &scene, uint16_t *out, int size) {
  prepareShapes();
  int times = 1;   // drawn larger, then shrunk
  while ((times + 1) * size <= LARGEST) times++;
  LINE = LINES = across3 = size * times; first3 = 0;
  picture = strips;
  prepareNotes(scene);
  clear(scene.light);
  drawNotes(0);
  for (int l = 0; l < size; l++) for (int i = 0; i < size; i++) {
    int r = 0, g = 0, b = 0;
    for (int m = 0; m < times; m++) for (int k = 0; k < times; k++) { uint16_t c = picture[(l * times + m) * LINE + i * times + k]; r += c >> 11; g += c >> 5 & 63; b += c & 31; }
    int n = times * times, h = n / 2;
    *out++ = (r + h) / n << 11 | (g + h) / n << 5 | (b + h) / n;
  }
  forgetItems();
}

bool project(const View &view, V3 point, float &x, float &y, float &dist) {
  V3 d = point - view.cf.p;
  float f = focusOf(view, hw::H), z = -dot(d, view.cf.back());
  dist = z;
  if (z < 0.01f) return false;
  x = hw::W * 0.5f + dot(d, view.cf.right()) * f / z; y = hw::H * 0.5f - dot(d, view.cf.up()) * f / z;
  return true;
}
V3 ray(const View &view, float x, float y) {
  float f = focusOf(view, hw::H);
  return unit(view.cf.right() * ((x - hw::W * 0.5f) / f) + view.cf.up() * ((hw::H * 0.5f - y) / f) - view.cf.back());
}

}
}
