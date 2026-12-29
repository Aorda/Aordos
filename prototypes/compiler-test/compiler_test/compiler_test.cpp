// What does it cost to compile Luau scripts on the GIGA itself?
// Compiles four scripts, measures time, memory and stack, and repeats the results over USB (115200).
// Build with -DWITH_COMPILER=0 to see the storage used without the compiler.
#include <Arduino.h>
#include "SDRAM.h"
#include <Luau.h>
#include <LuauCompiler.h>
#include <scripts.h>
#include <mbed.h>
#include <scene_bytecode.h>   // the scene, compiled on the PC
#ifndef WITH_COMPILER
#define WITH_COMPILER 1
#endif

// While the compiler runs, its memory comes from the slow 8 MB memory and is counted.
// The linker sends every C++ "new" and "delete" here (see --wrap in the README).
static volatile bool toSlow = false, ranOut = false;
static size_t used = 0, peak = 0;
extern "C" {
void *__real__Znwj(size_t); void *__real__Znaj(size_t); void __real__ZdlPv(void *); void __real__ZdaPv(void *);
static void *slowNew(size_t n) {
  size_t *p = (size_t *)SDRAM.malloc(n + 8);
  if (!p) { ranOut = true; return nullptr; }
  p[0] = n; used += n; if (used > peak) peak = used;
  return p + 2;
}
static bool isSlow(void *p) { return (uint32_t)p >= 0x60000000 && (uint32_t)p < 0x60800000; }
static void slowDelete(void *p) { size_t *q = (size_t *)p - 2; used -= q[0]; SDRAM.free(q); }
void *__wrap__Znwj(size_t n) { return toSlow ? slowNew(n) : __real__Znwj(n); }
void *__wrap__Znaj(size_t n) { return toSlow ? slowNew(n) : __real__Znaj(n); }
void __wrap__ZdlPv(void *p) { if (isSlow(p)) slowDelete(p); else __real__ZdlPv(p); }
void __wrap__ZdaPv(void *p) { if (isSlow(p)) slowDelete(p); else __real__ZdaPv(p); }
void __wrap__ZdlPvj(void *p, size_t) { __wrap__ZdlPv(p); }
void __wrap__ZdaPvj(void *p, size_t) { __wrap__ZdaPv(p); }
}

static const int STACK = 64 * 1024;
alignas(8) static unsigned char stackMemory[STACK];
static char results[12][200]; static int resultCount = 0;

static void *vmAlloc(void *, void *p, size_t o, size_t n) {
  if (!n) { if (p) SDRAM.free(p); return nullptr; }
  void *q = SDRAM.malloc(n);
  if (q && p) { memcpy(q, p, o < n ? o : n); SDRAM.free(p); }
  return q;
}

struct Job { const char *source; size_t size; char *out; size_t outSize; uint32_t micros; } job;
static void compileJob() {
#if WITH_COMPILER
  lua_CompileOptions o = {}; o.optimizationLevel = 2; o.debugLevel = 1;
  toSlow = true; uint32_t t = micros();
  job.out = luau_compile(job.source, job.size, &o, &job.outSize);
  job.micros = micros() - t; toSlow = false;
#endif
}
static size_t compile(const char *source, size_t size) {   // returns the stack used
  memset(stackMemory, 0xA5, STACK); used = peak = 0; job = { source, size, nullptr, 0, 0 };
  { rtos::Thread t(osPriorityNormal, STACK, stackMemory, "compile"); t.start(compileJob); t.join(); }
  int i = 16; while (i < STACK && (stackMemory[i] == 0xA5 || stackMemory[i] == 0xCC)) i++;
  return STACK - i;
}

static void measure(const char *name, const unsigned char *source, size_t size) {
  int lines = 1; for (size_t i = 0; i < size; i++) lines += source[i] == '\n';
  size_t stack = compile((const char *)source, size);
  bool ok = job.out && job.outSize && job.out[0] != 0;
  snprintf(results[resultCount++], 200, "%-6s %5d lines %6u bytes | %s in %lu.%lu ms | memory peak %u KB | stack %u bytes | bytecode %u bytes%s",
    name, lines, (unsigned)size, ok ? "compiled" : "FAILED", job.micros / 1000, job.micros / 100 % 10, (unsigned)(peak / 1024), (unsigned)stack, (unsigned)job.outSize, ranOut ? " | RAN OUT OF MEMORY" : "");
  if (source == SCENE)
    snprintf(results[resultCount++], 200, "scene: same bytecode as the PC made: %s", job.outSize == sizeof BC && !memcmp(job.out, BC, sizeof BC) ? "yes" : "no");
  free(job.out);
}
static void runScript(const char *label, const char *source) {
  compile(source, strlen(source));
  lua_State *L = lua_newstate(vmAlloc, nullptr); luaL_openlibs(L);
  bool failed = !job.out || luau_load(L, "=test", job.out, job.outSize, 0) || lua_pcall(L, 0, 1, 0);
  const char *s = lua_tostring(L, -1);
  snprintf(results[resultCount++], 200, "%s: %s %s", label, failed ? "error" : "returned", s ? s : "?");
  lua_close(L); free(job.out);
}

void setup() {
  Serial.begin(115200); SDRAM.begin();
  for (uint32_t t = millis(); !Serial && millis() - t < 3000;) delay(10);
  measure("scene", SCENE, sizeof SCENE);
  measure("chess", CHESS, sizeof CHESS);
  measure("regex", REGEX, sizeof REGEX);
  measure("sql", SQL, sizeof SQL);
  measure("chess", CHESS, sizeof CHESS);   // again, to see that the times repeat
  runScript("run a good script (expect 110)", "local t = {} for i = 1, 10 do t[i] = i * i end return t[10] + #t");
  runScript("run a broken script", "local a = 1\nlocal b = = 2\n");
}
void loop() { Serial.println("--- compiler test"); for (int i = 0; i < resultCount; i++) Serial.println(results[i]); delay(2000); }
