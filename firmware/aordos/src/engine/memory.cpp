#include "memory.h"
#include <string.h>
#include "../hw/hw.h"

namespace engine {
static const size_t LIMIT = 3 * 1024 * 1024;   // from the memory budget in docs/roblox-plan.md
static size_t used = 0;
void *take(size_t size) {
  if (used + size > LIMIT) return nullptr;
  void *p = hw::slowAlloc(size);
  if (p) { used += size; memset(p, 0, size); }
  return p;
}
void giveBack(void *p, size_t size) { if (p) { used -= size; hw::slowFree(p); } }
size_t memoryUsed() { return used; }
}
