#include <LuauCompiler.h>
#include <new>
#include "../hw/hw.h"
#include "compiler.h"

// While the compiler runs, its memory comes from the slow memory, up to a limit.
// Everything else in Aordos keeps using the fast memory. See LuauCompiler.h.
static const size_t LIMIT = 3 * 1024 * 1024;
static const size_t STACK = 1024 * 1024;   // enough for the deepest nesting Luau allows, measured in prototypes/compiler-test
static size_t before = 0;

extern "C" {
void *__real__Znwj(size_t); void *__real__Znaj(size_t); void __real__ZdlPv(void *); void __real__ZdaPv(void *);
static void *slowNew(size_t n) {
  void *p = hw::slowUsed() - before + n > LIMIT ? nullptr : hw::slowAlloc(n);
  if (!p) throw std::bad_alloc();
  return p;
}
void *__wrap__Znwj(size_t n) { return hw::inTask() ? slowNew(n) : __real__Znwj(n); }
void *__wrap__Znaj(size_t n) { return hw::inTask() ? slowNew(n) : __real__Znaj(n); }
void __wrap__ZdlPv(void *p) { if (hw::isSlow(p)) hw::slowFree(p); else __real__ZdlPv(p); }
void __wrap__ZdaPv(void *p) { if (hw::isSlow(p)) hw::slowFree(p); else __real__ZdaPv(p); }
void *luau_compiler_malloc(size_t n) { return hw::slowAlloc(n); }
void __wrap__ZdlPvj(void *p, size_t) { __wrap__ZdlPv(p); }
void __wrap__ZdaPvj(void *p, size_t) { __wrap__ZdaPv(p); }
}

namespace compiler {

static struct { const char *source; size_t size; char *out; size_t outSize; bool forGame; } job;

static void work() {
  lua_CompileOptions o = {};
  o.optimizationLevel = 1; o.debugLevel = 1;
  // Otherwise Luau looks up workspace.Map only once, when the script loads, and keeps using the old map after a new one came
  static const char *const CHANGING[] = { "Game", "Workspace", "_G", "game", "plugin", "script", "shared", "workspace", nullptr };
  if (job.forGame) { o.mutableGlobals = CHANGING; o.vectorLib = "Vector3"; o.vectorCtor = "new"; o.vectorType = "Vector3"; }
  try { job.out = luau_compile(job.source, job.size, &o, &job.outSize); } catch (const std::bad_alloc &) { job.out = nullptr; }
}

void release(char *code) { hw::slowFree(code); }
char *compile(const char *source, size_t size, size_t *outSize, const char **error, bool forGame) {
  job = { source, size, nullptr, 0, forGame };
  before = hw::slowUsed();
  bool started = hw::runWithStack(work, STACK);
  if (!job.out) *error = started ? "This script is too big to compile." : "There is not enough free memory to compile this script.";
  *outSize = job.outSize;
  return job.out;
}

}
