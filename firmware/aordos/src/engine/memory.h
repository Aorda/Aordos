// Slow memory for the engine, with a limit and a counter, so nothing can get lost unnoticed.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <new>

namespace engine {
void *take(size_t size);        // zeroed; nullptr when a limit is reached
void giveBack(void *p, size_t size);
size_t memoryUsed();            // with the 8 bytes that the slow memory needs for every piece
extern size_t memoryLimit;      // the tests on the PC lift it
extern bool refused;            // take() had to say no. Whoever can make room does so, and sets it back
extern bool (*luauAgrees)(size_t used);   // may the engine use so much, next to the game's Luau? nullptr without a game
template <class T, class... A> T *make(A &... a) { void *p = take(sizeof(T)); return p ? ::new (p) T(a...) : nullptr; }
template <class T> void drop(T *p) { if (p) { p->~T(); giveBack(p, sizeof(T)); } }

// A list that grows. Adding returns false when memory runs out.
template <class T> class List {
public:
  T *data = nullptr; int count = 0, room = 0;
  ~List() { clear(); }
  bool reserve(int n) {          // after this, adding cannot fail until there are n
    if (n <= room) return true;
    int more = room < 64 ? (room ? room * 2 : 8) : room + room / 4; if (more < n) more = n;
    T *d = (T *)take(more * sizeof(T));
    if (!d) return false;
    for (int i = 0; i < count; i++) d[i] = data[i];
    giveBack(data, room * sizeof(T));
    data = d; room = more;
    return true;
  }
  bool add(const T &v) { if (!reserve(count + 1)) return false; data[count++] = v; return true; }
  void swap(List &o) { T *d = data; int c = count, r = room; data = o.data; count = o.count; room = o.room; o.data = d; o.count = c; o.room = r; }
  void removeAt(int i) { for (; i < count - 1; i++) data[i] = data[i + 1]; count--; }          // keeps the order
  void removeFast(int i) { data[i] = data[--count]; }
  int find(const T &v) const { for (int i = 0; i < count; i++) if (data[i] == v) return i; return -1; }
  void clear() { giveBack(data, room * sizeof(T)); data = nullptr; count = room = 0; }
  T &operator[](int i) { return data[i]; }
  const T &operator[](int i) const { return data[i]; }
};

// The same for pointers, in 4 bytes, because most objects have no child or just one. That one is kept in the list itself.
// Two and more lie in a block, and the lowest bit of its address is set
template <class T> class Few {
  struct Block { int count, room; T data[1]; };
  union { T one; uintptr_t bits; };
  Block *block() const { return bits & 1 ? (Block *)(bits - 1) : nullptr; }
  static size_t sizeFor(int room) { return offsetof(Block, data) + room * sizeof(T); }
public:
  Few() : bits(0) {}
  Few(const Few &) = delete;
  ~Few() { clear(); }
  int n() const { const Block *b = block(); return b ? b->count : bits != 0; }
  T &operator[](int i) { Block *b = block(); return b ? b->data[i] : one; }
  const T &operator[](int i) const { const Block *b = block(); return b ? b->data[i] : one; }
  bool reserve(int most) {        // after this, adding cannot fail until there are so many
    Block *b = block(); const int room = b ? b->room : 1, k = n();
    if (most <= room) return true;
    int more = b ? room + room / 4 + 2 : 2; if (more < most) more = most;
    Block *c = (Block *)take(sizeFor(more));
    if (!c) return false;
    c->room = more; c->count = k;
    for (int i = 0; i < k; i++) c->data[i] = (*this)[i];
    giveBack(b, sizeFor(room)); bits = (uintptr_t)c | 1;
    return true;
  }
  bool add(T x) { const int k = n(); if (!reserve(k + 1)) return false; if (Block *b = block()) b->data[b->count++] = x; else one = x; return true; }
  void removeAt(int i) {          // keeps the order
    Block *b = block(); if (!b) { bits = 0; return; }
    for (; i < b->count - 1; i++) b->data[i] = b->data[i + 1];
    if (!--b->count) clear();
  }
  T pop() { const int last = n() - 1; T x = (*this)[last]; removeAt(last); return x; }
  int find(T x) const { for (int i = 0, k = n(); i < k; i++) if ((*this)[i] == x) return i; return -1; }
  void clear() { if (Block *b = block()) giveBack(b, sizeFor(b->room)); bits = 0; }
};
}
