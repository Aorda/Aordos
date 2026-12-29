#pragma GCC optimize("O2")
#include "heap.h"

namespace heap {

struct Piece {
  Piece *before;            // the piece just before this one in memory
  uint32_t size;            // without these 8 bytes; bit 0 is set while it is free
  Piece *next, *previous;   // only while it is free: others in the same list
};
static const uint32_t HEAD = 8, SMALLEST = 8, FREE = 1;
static const int FINE = 4, ROWS = 24;   // each power of two is divided into 16 lists
static Piece *lists[ROWS][1 << FINE]; static uint32_t rowMap, colMap[ROWS];
static char *first, *last; static size_t inUse;

static inline int top(uint32_t v) { return 31 - __builtin_clz(v); }
static inline uint32_t size(const Piece *p) { return p->size & ~7u; }
static inline Piece *after(Piece *p) { return (Piece *)((char *)p + HEAD + size(p)); }
static inline void where(uint32_t s, int &row, int &col) {
  if (s < 128) { row = 0; col = s / 8; return; }   // small sizes each have their own list
  int t = top(s); row = t - 6; col = (s >> (t - FINE)) & 15;
}
static void add(Piece *p) {
  int r, c; where(size(p), r, c);
  p->size |= FREE; p->previous = nullptr; p->next = lists[r][c];
  if (p->next) p->next->previous = p;
  lists[r][c] = p; rowMap |= 1u << r; colMap[r] |= 1u << c;
}
static void remove(Piece *p) {
  int r, c; where(size(p), r, c);
  if (p->previous) p->previous->next = p->next; else { lists[r][c] = p->next; if (!p->next && !(colMap[r] &= ~(1u << c))) rowMap &= ~(1u << r); }
  if (p->next) p->next->previous = p->previous;
  p->size &= ~FREE;
}

void begin(void *start, size_t bytes) {
  for (auto &r : lists) for (auto &p : r) p = nullptr;
  for (auto &c : colMap) c = 0;
  rowMap = 0; inUse = 0;
  first = (char *)(((uintptr_t)start + 7) & ~(uintptr_t)7);
  last = (char *)(((uintptr_t)start + bytes) & ~(uintptr_t)7) - HEAD;
  Piece *p = (Piece *)first, *end = (Piece *)last;
  p->before = nullptr; p->size = last - first - HEAD;
  end->before = p; end->size = 0;   // a marker that is never free
  add(p);
}

void *take(size_t bytes) {
  if (bytes > 0x7FFFFF) return nullptr;
  uint32_t s = (bytes + 7) & ~7u; if (s < SMALLEST) s = SMALLEST;
  uint32_t look = s >= 128 ? s + (1u << (top(s) - FINE)) - 1 : s;   // so that every piece in the list is large enough
  int r, c; where(look, r, c);
  if (r >= ROWS) return nullptr;
  uint32_t cols = colMap[r] & (~0u << c);
  if (!cols) {
    uint32_t rows = r + 1 < 32 ? rowMap & (~0u << (r + 1)) : 0;
    if (!rows) return nullptr;
    r = __builtin_ctz(rows); cols = colMap[r];
  }
  Piece *p = lists[r][__builtin_ctz(cols)];
  remove(p);
  if (size(p) >= s + HEAD + 24) {   // give the rest back
    Piece *rest = (Piece *)((char *)p + HEAD + s);
    rest->before = p; rest->size = size(p) - s - HEAD;
    after(rest)->before = rest;
    p->size = s;
    add(rest);
  }
  inUse += size(p) + HEAD;
  return (char *)p + HEAD;
}

void giveBack(void *q) {
  if (!q) return;
  Piece *p = (Piece *)((char *)q - HEAD);
  inUse -= size(p) + HEAD;
  Piece *n = after(p);
  if (n->size & FREE) { remove(n); p->size += HEAD + size(n); after(p)->before = p; }
  Piece *b = p->before;
  if (b && b->size & FREE) { remove(b); b->size += HEAD + size(p); after(b)->before = b; p = b; }
  add(p);
}
size_t sizeOf(const void *q) { return size((const Piece *)((const char *)q - HEAD)); }
size_t used() { return inUse; }
size_t largest() {
  if (!rowMap) return 0;
  int r = top(rowMap), c = top(colMap[r]); uint32_t best = 0;
  for (Piece *p = lists[r][c]; p; p = p->next) if (size(p) > best) best = size(p);
  // A request is rounded up to the next list, so the very last bit of a piece may not be usable
  return best >= 128 ? best & ~((1u << (top(best) - FINE)) - 1) : best;
}
bool check() {
  size_t total = 0; Piece *before = nullptr; bool wasFree = false;
  for (Piece *p = (Piece *)first; ; p = after(p)) {
    if ((char *)p < first || (char *)p > last || p->before != before) return false;
    if ((char *)p == last) break;
    bool isFree = p->size & FREE;
    if (isFree && wasFree) return false;   // two free neighbours should have been joined
    if (!isFree) total += size(p) + HEAD;
    before = p; wasFree = isFree;
  }
  return total == inUse;
}

}
