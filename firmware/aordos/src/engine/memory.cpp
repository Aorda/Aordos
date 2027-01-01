#include "memory.h"
#include <string.h>
#include "../hw/hw.h"

namespace engine {
size_t memoryLimit = 4608 * 1024;
bool refused = false;
bool (*luauAgrees)(size_t) = nullptr;
static size_t used = 0;
static size_t whole(size_t size) { return ((size + 7) & ~(size_t)7) + 8; }   // what the heap needs for it, see hw/heap.cpp
void *take(size_t size) {
  const size_t then = used + whole(size);
  if (then > memoryLimit || (luauAgrees && !luauAgrees(then))) { refused = true; return nullptr; }
  void *p = hw::slowAlloc(size);
  if (p) { used = then; memset(p, 0, size); } else refused = true;
  return p;
}
void giveBack(void *p, size_t size) { if (p) { used -= whole(size); hw::slowFree(p); } }
size_t memoryUsed() { return used; }
}
