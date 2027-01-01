// The world around the engine, for tests on the PC: memory, time, a picture, and the log
#include <windows.h>
#undef small
#undef near
#undef far
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <chrono>
#include <string>
#include <vector>
#include "luacode.h"
#include "hw/hw.h"
#include "core/compiler.h"
#include "core/vm.h"
#include "engine/game.h"
#include "core/events.h"
#include "engine/render/render.h"
static size_t slow = 0, peak = 0; static uint64_t pics[24576]; static bool quiet = false;
static double fake = 0;   // time runs with the pictures, so results are the same every time
// With GUARD=1, every piece of memory ends right before a forbidden page, and freed memory becomes forbidden too. Slow, but
// whoever writes where he should not is caught in the act, and the place is printed
static bool guard = false;
static void *guarded(size_t n) { size_t all = (n + 16 + 4095) / 4096 * 4096; char *b = (char *)VirtualAlloc(0, all + 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!b) return 0; DWORD old; VirtualProtect(b + all, 4096, PAGE_NOACCESS, &old); return b + all - ((n + 7) / 8 * 8); }
#include <unordered_map>
static std::unordered_map<void *, size_t> sizeOf;
static LONG WINAPI caught(EXCEPTION_POINTERS *e) {
  printf("CAUGHT %08lx at %p, address %p\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, e->ExceptionRecord->NumberParameters > 1 ? (void *)e->ExceptionRecord->ExceptionInformation[1] : 0);
  void *s[24]; int n = RtlCaptureStackBackTrace(0, 24, s, 0); HMODULE m = GetModuleHandle(0); CONTEXT c = *e->ContextRecord; printf("base %p rip %llx", m, (unsigned long long)(c.Rip - (DWORD64)m));
  for (int i = 0; i < 14; i++) { DWORD64 base; auto f = RtlLookupFunctionEntry(c.Rip, &base, 0); if (!f) break; void *h; DWORD64 est; RtlVirtualUnwind(0, base, c.Rip, f, &c, &h, &est, 0); if (!c.Rip) break; printf(" %llx", (unsigned long long)(c.Rip - (DWORD64)m)); }
  printf("\n"); return EXCEPTION_EXECUTE_HANDLER; }
namespace hw {
void *slowAlloc(size_t n) { if (guard) { void *q = guarded(n); if (q) { sizeOf[q] = n; slow += n; } return q; } size_t *p = (size_t *)malloc(n + 16); if (!p) return 0; *p = n; slow += n; if (slow > peak) peak = slow; return p + 2; }
void slowFree(void *q) { if (!q) return; if (guard) { auto i = sizeOf.find(q); if (i == sizeOf.end()) { printf("FREED TWICE or never taken: %p\n", q); *(volatile int *)0 = 0; } slow -= i->second; sizeOf.erase(i); DWORD old; VirtualProtect((void *)((size_t)q & ~4095ull), 4096, PAGE_NOACCESS, &old); return; } size_t *p = (size_t *)q - 2; slow -= *p; free(p); }
bool isSlow(const void *) { return true; } size_t slowUsed() { return slow; }
void *fastAlloc(size_t n) { return malloc(n); } void fastFree(void *p) { free(p); }
void *pictureMemory() { return pics; } void pictureMode(bool) {}
uint16_t *picture3d() { return (uint16_t *)0x30000000; } uint16_t *frame() { static uint16_t f[384000]; return f; } void show3d() {} uint32_t waited() { return 0; }
void sendStrip(int, const uint16_t *) {} void sendWideStrip(int, const uint16_t *) {} void carryOn() {} void finishStrips() {} void runTight(void (*t)()) { t(); }
uint32_t micros() { return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
uint32_t millis() { return micros() / 1000; } double seconds() { return fake; } int64_t clock() { return 1798800000 + (int64_t)fake; }
void alive() {} void every100ms(void (*)()) {} void setPace(int) {} void show() {}
}
namespace shell { void log(const char *f, ...) { if (quiet) return; va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); } }
namespace compiler {
char *compile(const char *s, size_t n, size_t *out, const char **, bool g) { lua_CompileOptions o = {}; o.optimizationLevel = 1; o.debugLevel = 1; static const char *const CHANGING[] = { "Game", "Workspace", "_G", "game", "plugin", "script", "shared", "workspace", nullptr }; if (g) { o.mutableGlobals = CHANGING; o.vectorLib = "Vector3"; o.vectorCtor = "new"; o.vectorType = "Vector3"; } return luau_compile(s, n, &o, out); }
}
static void save(const char *name) {
  const uint16_t *p = hw::picture3d(); const int w = 400, h = 240; FILE *f = fopen(name, "wb"); uint8_t head[54] = { 'B', 'M' }; int row = w * 3; *(int *)(head + 2) = 54 + row * h; *(int *)(head + 10) = 54; *(int *)(head + 14) = 40; *(int *)(head + 18) = w; *(int *)(head + 22) = h; *(short *)(head + 26) = 1; *(short *)(head + 28) = 24; fwrite(head, 1, 54, f);
  for (int y = h - 1; y >= 0; y--) for (int x = 0; x < w; x++) { uint16_t c = p[x * h + h - 1 - y]; fputc((c & 31) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c >> 11) * 255 / 31, f); } fclose(f);
}
static std::vector<char> load(const char *n) { std::vector<char> v; FILE *f = fopen(n, "rb"); if (!f) return v; fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); fread(v.data(), 1, v.size(), f); fclose(f); return v; }
// pcl place.rbxl|script.luau [extra.luau|-] seconds [picture every n seconds, prefix]
int main(int n, char **a) {
  setvbuf(stdout, 0, _IONBF, 0); SetUnhandledExceptionFilter(caught); guard = getenv("GUARD") != 0;
  VirtualAlloc((void *)0x20000000, 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); VirtualAlloc((void *)0x30000000, 0x48000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  auto place = load(a[1]), extra = n > 2 && strcmp(a[2], "-") ? load(a[2]) : std::vector<char>(); float seconds = n > 3 ? atof(a[3]) : 2, every = n > 4 ? atof(a[4]) : 0; const char *prefix = n > 5 ? a[5] : "pic";
  Vm::begin(); char error[300]; extra.push_back(0); place.push_back(0);
  if (n > 2 && !strcmp(a[2], "fuzz")) {   // damaged files: must never crash, never lose memory
    quiet = true; int opened = 0, tries = atoi(a[3]); uint32_t seed = n > 4 ? atoi(a[4]) : 1; auto r = [&] { seed = seed * 1664525 + 1013904223; return seed >> 8; };
    for (int i = 0; i < tries; i++) {
      std::vector<char> v(place.begin(), place.end() - 1); int kind = i % 3;
      if (kind == 0) v.resize(40 + r() % (v.size() - 40)); else for (int k = 0, m = 1 + r() % (kind == 1 ? 3 : 40); k < m; k++) v[32 + r() % (v.size() - 32)] = (char)r();
      size_t was = slow; char *own = (char *)malloc(v.size()); memcpy(own, v.data(), v.size());   // its own piece, so that reading behind it is noticed
      if (engine::game::open("test", "", 0, error, sizeof error, (const uint8_t *)own, v.size())) { opened++; for (int k = 0; k < 10; k++) { fake += 0.02; engine::game::update(0.02f); } engine::game::render(); }
      engine::game::close(); free(own);
      if (slow != was) { printf("try %d: %zu bytes lost (%s)\n", i, slow - was, error); return 1; }
    }
    printf("%d damaged files, %d still opened, none crashed\n", tries, opened); return 0;
  }
  bool isPlace = place.size() > 8 && !memcmp(place.data(), "<roblox!", 8);
  uint32_t t0 = hw::micros();
  bool ok = isPlace ? engine::game::open("test", extra.data(), extra.size() - 1, error, sizeof error, (const uint8_t *)place.data(), place.size() - 1) : engine::game::open("test", place.data(), place.size() - 1, error, sizeof error);
  printf("open: %s, %.1f ms, slow memory %zu KB (most %zu)\n", ok ? "ok" : error, (hw::micros() - t0) / 1000.0, slow / 1024, peak / 1024);
  if (!ok) return 1;
  uint32_t most = 0; double sum = 0; int count = 0, shot = 0;
  // With WEAPONS=1: takes every tool in turn and taps into the middle of the screen with it, as a finger would
  int weapon = -1; float nextTap = 1; const bool weapons = getenv("WEAPONS") != 0; int taps = 0; float holdUntil = 0; bool onlyHold = false;   // jet boots need seconds to recover from a short tap
  for (float t = 0; t < seconds; t += 1 / 50.0f, count++) {
    if (holdUntil > 0 && t >= holdUntil) { holdUntil = 0; Event e = {}; e.kind = Event::TOUCH_UP; e.finger = 1; e.x = 400; e.y = 196; engine::game::input(e); }
    if (weapons && t >= nextTap) {
      if (taps == 0) { char name[40]; bool held; if (engine::game::tool(++weapon, name, sizeof name, held)) { printf("WEAPON %s\n", name); engine::game::equip(weapon); onlyHold = strstr(name, "Boots") || strstr(name, "Ghost"); } else if (weapon < 50) { puts("WEAPON none"); weapon = 50; } }
      else if (weapon < 50 && !(onlyHold && taps > 1)) { Event e = {}; e.kind = Event::TOUCH_DOWN; e.finger = 1; e.x = 400; e.y = 196; engine::game::input(e); if (taps == 3 || onlyHold) holdUntil = t + 2.5f; else { e.kind = Event::TOUCH_UP; engine::game::input(e); } }   // the third time it stays down for a while
      taps = (taps + 1) % 4; nextTap = t + (taps == 0 ? 3.2f : 0.7f);
    }
    fake = t; uint32_t b = hw::micros(); engine::game::update(1 / 50.0f); if (weapons) engine::game::render();   /* a tap aims through the camera of the last picture */ uint32_t d = hw::micros() - b; sum += d; if (d > most) most = d;
    if (engine::game::failure()) { printf("stopped: %s\n", engine::game::failure()); break; }
    if (every < 0 && count % 100 == 0) { auto k = engine::game::numbers(); printf("  %.0f s: parts %d, objects %d, luau %zu KB, engine %zu KB\n", t, k.parts, k.objects, k.luauMemory / 1024, k.engineMemory / 1024); }
    if (every > 0 && t >= shot * every) { engine::game::render(); if (getenv("STATS")) printf("  drawn %d hidden %d faces %d pixels %u\n", engine::render::stats.drawn, engine::render::stats.hidden, engine::render::stats.faces, engine::render::stats.pixels); char name[200]; sprintf(name, "%s%02d.bmp", prefix, shot++); save(name); }
  }
  engine::game::render(); auto k = engine::game::numbers(); printf("parts %d, objects %d, drawn %d | one step on the PC %.2f ms, most %.1f | luau %zu KB, engine %zu KB\n", k.parts, k.objects, k.drawn, sum / count / 1000, most / 1000.0, k.luauMemory / 1024, k.engineMemory / 1024);
  engine::game::close(); printf("closed, slow memory left %zu bytes\n", slow);
}
