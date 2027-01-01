// Slow memory for the engine, with a limit and a counter, so nothing can get lost unnoticed.
#pragma once
#include <stddef.h>
#include <new>

namespace engine {
void *take(size_t size);        // zeroed; nullptr when the engine's limit is reached
void giveBack(void *p, size_t size);
size_t memoryUsed();
extern size_t memoryLimit;      // the tests on the PC lift it
template <class T, class... A> T *make(A &... a) { void *p = take(sizeof(T)); return p ? ::new (p) T(a...) : nullptr; }
template <class T> void drop(T *p) { if (p) { p->~T(); giveBack(p, sizeof(T)); } }

// A list that grows. Adding returns false when memory runs out.
template <class T> class List {
public:
  T *data = nullptr; int count = 0, room = 0;
  ~List() { clear(); }
  bool reserve(int n) {          // after this, adding cannot fail until there are n
    if (n <= room) return true;
    int more = room ? room * 2 : 8; if (more < n) more = n;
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
}
