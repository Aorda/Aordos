// What does it cost to compile Luau scripts on the GIGA itself?
// Compiles four scripts, measures time, memory and stack, and repeats the results over USB (115200).
// Build with -DWITH_COMPILER=0 to see the storage used without the compiler.
#include <Arduino.h>
#include "SDRAM.h"
#include <Luau.h>
#include <LuauCompiler.h>
#include "scripts.h"   // made by pack-scripts.sh; also holds the scene compiled on the PC
#include <mbed.h>
#include <new>
#include <string>
#ifndef WITH_COMPILER
#define WITH_COMPILER 1
#endif

// While the compiler runs, its memory comes from the slow 8 MB memory and is counted.
// The linker sends every C++ "new" and "delete" here (see --wrap in the README).
static volatile bool toSlow = false, ranOut = false;
static size_t used = 0, peak = 0, limit = 6 * 1024 * 1024;
extern "C" {
void *__real__Znwj(size_t); void *__real__Znaj(size_t); void __real__ZdlPv(void *); void __real__ZdaPv(void *);
static void *slowNew(size_t n) {
  size_t *p = used + n > limit ? nullptr : (size_t *)SDRAM.malloc(n + 8);
  if (!p) { ranOut = true; throw std::bad_alloc(); }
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
static char results[24][240]; static int resultCount = 0;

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
  try { job.out = luau_compile(job.source, job.size, &o, &job.outSize); } catch (const std::bad_alloc &) { job.out = nullptr; }
  job.micros = micros() - t; toSlow = false;
#endif
}
static size_t compile(const char *source, size_t size, unsigned char *stack = stackMemory, int stackSize = STACK) {   // returns the stack used
  memset(stack, 0xA5, stackSize); used = peak = 0; ranOut = false; job = { source, size, nullptr, 0, 0 };
  { rtos::Thread t(osPriorityNormal, stackSize, stack, "compile"); t.start(compileJob); t.join(); }
  int i = 16; while (i < stackSize && (stack[i] == 0xA5 || stack[i] == 0xCC)) i++;
  return stackSize - i;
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

// Scripts that could upset the compiler. The stack is 2 MB of slow memory here, to see how much they would need.
static void hardCase(const char *label, const std::string &source) {
  static const int BIG = 2 * 1024 * 1024;
  unsigned char *stack = (unsigned char *)SDRAM.malloc(BIG);
  size_t stackUsed = compile(source.data(), source.size(), stack, BIG);
  SDRAM.free(stack);
  std::string message = !job.out ? "no output" : job.out[0] ? "compiled" : std::string(job.out + 1, job.outSize - 1);
  snprintf(results[resultCount++], 240, "%s: %.110s | stack %u bytes | left over %u bytes%s", label, message.c_str(), (unsigned)stackUsed, (unsigned)used, ranOut ? " | ran out of memory, caught" : "");
  free(job.out);
}
static std::string repeat(const char *s, int n) { std::string r; for (int i = 0; i < n; i++) r += s; return r; }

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
  std::string locals; for (int i = 0; i < 250; i++) locals += "local v" + std::to_string(i) + " = f()\n";
  hardCase("250 locals", locals);
  for (int n : { 100, 400, 5000 }) {
    char label[40];
    snprintf(label, 40, "%d brackets deep", n); hardCase(label, "return " + repeat("(", n) + "x" + repeat(")", n));
    snprintf(label, 40, "%d tables deep", n); hardCase(label, "return " + repeat("{", n) + repeat("}", n));
    snprintf(label, 40, "%d functions deep", n); hardCase(label, repeat("local function f() ", n) + repeat("end ", n));
  }
  limit = 300 * 1024; hardCase("chess with only 300 KB", std::string((const char *)CHESS, sizeof CHESS)); limit = 6 * 1024 * 1024;
  runScript("still working afterwards (expect 110)", "local t = {} for i = 1, 10 do t[i] = i * i end return t[10] + #t");
}
void loop() { Serial.println("--- compiler test"); for (int i = 0; i < resultCount; i++) Serial.println(results[i]); delay(2000); }
