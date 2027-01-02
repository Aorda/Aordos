// The world around the engine, for tests on the PC: memory, time, a picture, and the log. Built for 32 bits, so that every
// structure is as large as on the GIGA
#include <windows.h>
#include <dbghelp.h>
#undef small
#undef near
#undef far
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <chrono>
#include <map>
#include <string>
#include <thread>
#include <vector>
#include "luacode.h"
#include "hw/hw.h"
#include "core/compiler.h"
#include "core/vm.h"
#include "engine/game.h"
#include "core/events.h"
#include "core/files.h"
#include "engine/place/source.h"
#include "engine/render/render.h"
#include "engine/script/scripts.h"
static bool quiet = false;
static double fake = 0;   // time runs with the pictures, so results are the same every time

// ---- Crashes: says where, with the names of the functions ----
static LONG WINAPI caught(EXCEPTION_POINTERS *e) {
  const EXCEPTION_RECORD &r = *e->ExceptionRecord; printf("\nCRASH %08lx, address %p\n", r.ExceptionCode, r.NumberParameters > 1 ? (void *)r.ExceptionInformation[1] : 0);
  HANDLE p = GetCurrentProcess(); SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME); SymInitialize(p, 0, TRUE);
  CONTEXT c = *e->ContextRecord; STACKFRAME64 s = {}; s.AddrPC.Offset = c.Eip; s.AddrFrame.Offset = c.Ebp; s.AddrStack.Offset = c.Esp; s.AddrPC.Mode = s.AddrFrame.Mode = s.AddrStack.Mode = AddrModeFlat;
  for (int i = 0; i < 20 && StackWalk64(IMAGE_FILE_MACHINE_I386, p, GetCurrentThread(), &s, &c, 0, SymFunctionTableAccess64, SymGetModuleBase64, 0); i++) {
    const DWORD64 at = s.AddrPC.Offset - (i ? 1 : 0); DWORD64 in = 0; DWORD col = 0; static union { SYMBOL_INFO info; char room[sizeof(SYMBOL_INFO) + 400]; } y; y.info.SizeOfStruct = sizeof(SYMBOL_INFO); y.info.MaxNameLen = 399; IMAGEHLP_LINE64 l = { sizeof l };
    const bool named = SymFromAddr(p, at, &in, &y.info), lined = SymGetLineFromAddr64(p, at, &col, &l); const char *file = lined ? strrchr(l.FileName, '\\') : 0;
    printf("  %s %s:%lu\n", named ? y.info.Name : "?", file ? file + 1 : "?", lined ? l.LineNumber : 0);
  }
  fflush(stdout); ExitProcess(3);
}

// ---- Memory ----
// With GUARD=1, every piece ends right before a forbidden page, and freed memory becomes forbidden too. Slow, but whoever
// reads or writes where he should not is caught in the act. Places are used again as late as possible
static const size_t PAGE = 4096; static const int PAGES = 480000; static char *arena = nullptr; static std::vector<uint32_t> pageSize, pageBusy;
static void *guarded(size_t n) {
  static int next = 0; const int k = (int)((n + PAGE - 1) / PAGE); int run = 0;
  for (int looked = 0; looked < 2 * PAGES; looked++, next++) {
    if (next == PAGES) next = run = 0;
    if (pageBusy[next]) { run = 0; continue; }
    if (++run <= k) continue;   // one more than it needs, for the forbidden page
    const int at = next - k; if (!VirtualAlloc(arena + at * PAGE, k * PAGE, MEM_COMMIT, PAGE_READWRITE)) return nullptr;
    for (int i = at; i <= next; i++) pageBusy[i] = 1;
    pageSize[at] = n; next++; return arena + (at + k) * PAGE - (n + 7) / 8 * 8;
  }
  puts("GUARD: no more room"); return nullptr;
}
static void freeGuarded(void *q) {
  const int at = (int)(((char *)q - arena) / PAGE), k = (int)((pageSize[at] + PAGE - 1) / PAGE);
  VirtualFree(arena + at * PAGE, k * PAGE, MEM_DECOMMIT); for (int i = at; i <= at + k; i++) pageBusy[i] = 0;
}
struct Use {
  size_t now = 0, most = 0, pieces = 0, heads = 0, mostWithHeads = 0;   // heads: what the heap of the GIGA adds to every piece
  static size_t head(size_t n) { return ((n + 7) & ~(size_t)7) + 8 - n; }
  void add(size_t n) { now += n; pieces++; heads += head(n); if (now > most) most = now; if (now + heads > mostWithHeads) mostWithHeads = now + heads; } void take(size_t n) { now -= n; pieces--; heads -= head(n); }
};
static Use all, engineUse, rest;   // rest: nearly all of it is Luau's
static size_t largest = ~(size_t)0, refused = 0;   // requests of the engine above the first get nothing, and those of exactly the second from anyone
static bool forEngine = false; static long calls = 0, failAt = -1; static bool failOn = false;   // the request that gets nothing, and perhaps all after it
namespace hw {
void *slowAlloc(size_t n) {   // in front of every piece: its size, and who has it
  if ((forEngine && n > largest) || n == refused) return 0;
  size_t *p = (size_t *)(arena ? guarded(n + 8) : malloc(n + 8)); if (!p) return 0;
  p[0] = n; p[1] = forEngine; all.add(n); (forEngine ? engineUse : rest).add(n); if (!arena) memset(p + 2, 0xCD, n); return p + 2;
}
void slowFree(void *q) { if (!q) return; size_t *p = (size_t *)q - 2; const size_t n = p[0]; all.take(n); (p[1] ? engineUse : rest).take(n); if (arena) { freeGuarded(p); return; } memset(p, 0xDD, n + 8); free(p); }
bool isSlow(const void *) { return true; } size_t slowUsed() { return all.now; }
void *fastAlloc(size_t n) { return malloc(n); } void fastFree(void *p) { free(p); }
void *pictureMemory() { static uint64_t pics[24576]; return pics; } void pictureMode(bool) {}
uint16_t *picture3d() { return (uint16_t *)0x30000000; } uint16_t *frame() { static uint16_t f[384000]; return f; } void show3d() {} uint32_t waited() { return 0; }
void sendStrip(int, const uint16_t *) {} void sendWideStrip(int, const uint16_t *) {} void carryOn() {} void finishStrips() {} void runTight(void (*t)()) { t(); }
uint32_t micros() { return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
uint32_t millis() { return micros() / 1000; } double seconds() { return fake; } int64_t clock() { return 1798800000 + (int64_t)fake; }
void alive() {} void every100ms(void (*task)()) { std::thread([task] { for (;;) { Sleep(100); task(); } }).detach(); } void setPace(int) {} void show() {}
}
// The engine's own memory.cpp, with a take() in front that can fail on purpose
#define take realTake
#include "engine/memory.cpp"
#undef take
namespace engine { void *take(size_t n) { const long k = calls++; if (failAt >= 0 && (k == failAt || (failOn && k > failAt))) return nullptr; forEngine = true; void *p = realTake(n); forEngine = false; return p; } }

namespace shell { void log(const char *f, ...) { if (quiet) return; va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); } }
namespace compiler {
void release(char *c) { free(c); }
char *compile(const char *s, size_t n, size_t *out, const char **, bool g) { lua_CompileOptions o = {}; o.optimizationLevel = 1; o.debugLevel = 1; static const char *const CHANGING[] = { "Game", "Workspace", "_G", "game", "plugin", "script", "shared", "workspace", nullptr }; if (g) { o.mutableGlobals = CHANGING; o.vectorLib = "Vector3"; o.vectorCtor = "new"; o.vectorType = "Vector3"; } return luau_compile(s, n, &o, out); }
}
static void save(const char *name) {
  const uint16_t *p = hw::picture3d(); const int w = 400, h = 240; FILE *f = fopen(name, "wb"); if (!f) { printf("cannot write %s\n", name); return; } uint8_t head[54] = { 'B', 'M' }; int row = w * 3; *(int *)(head + 2) = 54 + row * h; *(int *)(head + 10) = 54; *(int *)(head + 14) = 40; *(int *)(head + 18) = w; *(int *)(head + 22) = h; *(short *)(head + 26) = 1; *(short *)(head + 28) = 24; fwrite(head, 1, 54, f);
  for (int y = h - 1; y >= 0; y--) for (int x = 0; x < w; x++) { uint16_t c = p[x * h + h - 1 - y]; fputc((c & 31) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c >> 11) * 255 / 31, f); } fclose(f);
}
static std::vector<char> load(const char *n) { std::vector<char> v; FILE *f = fopen(n, "rb"); if (!f) { printf("there is no %s\n", n); exit(2); } fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); fread(v.data(), 1, v.size(), f); fclose(f); return v; }
static int kb(const char *name, int other) { const char *s = getenv(name); return s ? atoi(s) : other; }

// Drawing seems to take PACE microseconds for each part, and NOISE percent more or less. Without PACE there is time for everything, however slow the PC is
static void draw(float times = 1) {
  static uint32_t seed = 1; seed = seed * 1664525 + 1013904223; static const float per = getenv("PACE") ? atof(getenv("PACE")) : 0.001f, noise = getenv("NOISE") ? atof(getenv("NOISE")) / 100 : 0;
  engine::render::pace = per * times * (1 + noise * ((seed >> 8 & 0xFFFF) / 32768.0f - 1)); engine::game::render();
}
// ---- Files: the real ones of the PC, as far as the engine needs them. They count as undamaged ----
namespace files {
struct File { FILE *f; size_t size; };
static const char *reason = "";
File *open(const char *name) { FILE *f = fopen(name, "rb"); if (!f) { reason = "there is no such file"; return nullptr; } fseek(f, 0, SEEK_END); return new File{ f, (size_t)ftell(f) }; }
size_t size(const File *f) { return f->size; }
size_t read(File *f, size_t at, void *to, size_t n) { fseek(f->f, (long)at, SEEK_SET); return fread(to, 1, n, f->f); }
bool close(File *f) { fclose(f->f); delete f; return true; }
bool check(const char *name, uint32_t &sum) { File *f = open(name); sum = 0; return f && close(f); }
const char *why() { return reason; }
}
// A file in the memory that is read with copies, as from the chip, and gives nothing any more after so many times
struct Ending : engine::place::InMemory { using InMemory::InMemory; long left = -1; bool read(size_t at, void *to, size_t n) override { const uint8_t *p = left ? InMemory::look(at, n) : nullptr; if (left > 0) left--; if (p) memcpy(to, p, n); return p; } const uint8_t *look(size_t, size_t) override { return nullptr; } };

static std::vector<char> place, extra; static char error[300]; static const char *fileName;
static bool isPlace() { return place.size() > 8 && (!memcmp(place.data(), "<roblox!", 8) || !memcmp(place.data(), "AORZ", 4)); }
static bool open() {
  if (!isPlace()) return engine::game::open("test", place.data(), place.size() - 1, error, sizeof error);
  engine::place::InMemory memory(place.data(), place.size() - 1); engine::place::OnChip chip; static const bool fromChip = getenv("CHIP") != 0;
  if (fromChip && !chip.open(fileName)) { snprintf(error, sizeof error, "%s", files::why()); return false; }
  return engine::game::open("test", extra.data(), extra.size() - 1, error, sizeof error, fromChip ? (engine::place::Source *)&chip : &memory);
}
// One picture after the other. With WEAPONS=1 it takes every tool in turn and taps into the middle of the screen with it, as a finger would
struct Player {
  const bool weapons = getenv("WEAPONS") != 0; int weapon = -1, taps = 0; float nextTap = 1, holdUntil = 0; bool onlyHold = false;   // jet boots need seconds to recover from a short tap
  static void finger(Event::Kind kind) { Event e = {}; e.kind = kind; e.finger = 1; e.x = 400; e.y = 196; engine::game::input(e); }
  void step(float t) {
    if (holdUntil > 0 && t >= holdUntil) { holdUntil = 0; finger(Event::TOUCH_UP); }
    if (weapons && t >= nextTap) {
      if (taps == 0) { char name[40]; bool held; if (engine::game::tool(++weapon, name, sizeof name, held)) { if (!quiet) printf("WEAPON %s\n", name); engine::game::equip(weapon); onlyHold = strstr(name, "Boots") || strstr(name, "Ghost"); } else if (weapon < 50) { if (!quiet) puts("WEAPON none"); weapon = 50; } }
      else if (weapon < 50 && !(onlyHold && taps > 1)) { finger(Event::TOUCH_DOWN); if (taps == 3 || onlyHold) holdUntil = t + 2.5f; else finger(Event::TOUCH_UP); }   // the third time it stays down for a while
      taps = (taps + 1) % 4; nextTap = t + (taps == 0 ? 3.2f : 0.7f);
    }
    fake = t; engine::game::update(1 / 50.0f); if (weapons) draw();   // a tap aims through the camera of the last picture
  }
};
// See build.ps1 for what can be written behind pcl
int main(int n, char **a) {
  setvbuf(stdout, 0, _IONBF, 0); ULONG spare = 65536; SetThreadStackGuarantee(&spare); SetUnhandledExceptionFilter(caught);
  if (n < 3) { puts("see build.ps1"); return 2; }
  if (!VirtualAlloc((void *)0x20000000, 0x20000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) || !VirtualAlloc((void *)0x30000000, 0x48000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) { puts("the places of the GIGA's fast memory are taken"); return 2; }
  if (getenv("GUARD")) { arena = (char *)VirtualAlloc(0, PAGES * PAGE, MEM_RESERVE, PAGE_NOACCESS); if (!arena) { puts("no room for GUARD"); return 2; } pageSize.resize(PAGES); pageBusy.resize(PAGES); }
  engine::memoryLimit = kb("LIMIT", engine::memoryLimit >> 10) * 1024; engine::Scripts::memoryLimit = kb("LUAU", engine::Scripts::memoryLimit >> 10) * 1024; if (getenv("LIMIT") || getenv("LUAU")) engine::Scripts::memoryTogether = engine::memoryLimit + engine::Scripts::memoryLimit;
  const std::string mode = n > 3 && (!strcmp(a[3], "memory") || !strcmp(a[3], "detail")) ? a[3] : a[2]; place = load(fileName = a[1]); if (strcmp(a[2], "-") && mode != "fuzz" && mode != "pieces") extra = load(a[2]); extra.push_back(0); place.push_back(0);
  Vm::begin();
  if (mode == "fuzz") {   // damaged files: must never crash, never lose memory
    quiet = true; int opened = 0, tries = n > 3 ? atoi(a[3]) : 800; uint32_t seed = n > 4 ? atoi(a[4]) : 1; auto r = [&] { seed = seed * 1664525 + 1013904223; return seed >> 8; };
    std::map<std::string, int> reasons;
    for (int i = 0; i < tries; i++) {   // some bytes missing at the end, a few wrong, many wrong; and a good file, but there is not always a large piece of memory. All of them from the memory, with copies, and from a chip that stops answering
      std::vector<char> v(place.begin(), place.end() - 1); const int kind = i % 4, from = i / 4 % 3;
      if (kind == 0) v.resize(40 + r() % (v.size() - 40)); else if (kind < 3) for (int k = 0, m = 1 + r() % (kind == 1 ? 3 : 40); k < m; k++) v[r() % 8 ? 32 + r() % (v.size() - 32) : r() % 32] = (char)r();
      const size_t was = all.now; char *own = (char *)malloc(v.size()); memcpy(own, v.data(), v.size());   // its own piece, so that reading behind it is noticed
      engine::place::InMemory memory(own, v.size()); Ending chip(own, v.size()); if (from == 2) chip.left = r() % 200;
      if (kind == 3) { largest = 1000 + r() % (v.size() * 2); if (v[0] == 'A') { refused = v.size() - 8; if (r() % 2) memcpy(&refused, &v[4], 4); } }
      const bool ok = engine::game::open("test", "", 0, error, sizeof error, from ? (engine::place::Source *)&chip : &memory); largest = ~(size_t)0; refused = 0; free(own);
      if (ok) { opened++; for (int k = 0; k < 10; k++) { fake += 0.02; engine::game::update(0.02f); } draw(); } else reasons[error]++;
      engine::game::close();
      if (all.now != was) { printf("try %d: %zu bytes lost (%s)\n", i, all.now - was, error); return 1; }
    }
    for (auto &x : reasons) printf("%6d x %s\n", x.second, x.first.c_str());
    printf("%d damaged files, %d still opened, none crashed\n", tries, opened); return 0;
  }
  if (mode == "pieces") {   // what place/source.h finds in the file, without a world. Twice: all pieces, and then only one kind after the other
    using namespace engine::place; OnChip chip; if (!chip.open(a[1])) { puts(files::why()); return 1; }
    std::map<uint32_t, int> counts; std::map<uint32_t, const engine::Class *> classes; int pieces[2] = {}, objects = 0, values = 0, fitting = 0, parents = 0, tops = 0; uint32_t sum = 0;
    { Pieces f(chip); while (f.next()) {
      pieces[0]++;
      if (f.kind == Pieces::OBJECTS) { Objects o(f.piece); if (o.bad) return puts("damaged"), 1; counts[o.group] = o.count; classes[o.group] = classFor(o.name); objects += o.count; for (int i = 0; i < o.count; i++) sum += o.next(); }
      else if (f.kind == Pieces::PARENTS) { Parents p(f.piece); if (p.bad) return puts("damaged"), 1; for (parents = 0; parents < p.count; parents++) { int32_t c, o; p.next(c, o); tops += o == -1; } }
      else { Property p(f.piece); const engine::Class *c = classes[p.group]; const engine::Member *m = c && !p.bad ? propertyFor(*c, p.name) : nullptr; if (m && p.begin(counts[p.group])) for (int i = 0; i < counts[p.group]; i++) { engine::Value v = p.next(); values++; fitting += p.kind != Property::REF && fits(*m, p, v); } if (p.bad) return puts("damaged"), 1; }
    } if (f.problem) return puts(f.problem), 1; printf("%d pieces, %u objects by the head, %d found, sum of the numbers %u, %d values, %d fit, %d have a parent or none: %d, done %.2f\n", pieces[0], f.objects, objects, sum, values, fitting, parents, tops, f.done()); }
    for (int k : { Pieces::OBJECTS, Pieces::PROPERTY, Pieces::PARENTS }) { Pieces f(chip); while (f.next(k)) pieces[1] += f.kind == k; if (f.problem) return puts(f.problem), 1; }
    printf("one kind after the other: %d pieces, memory left %zu bytes\n", pieces[1], all.now); return pieces[0] != pieces[1] || all.now;
  }
  if (mode == "detail") {   // the same view again and again, first with much time for drawing and then with little, and the other way round. Both must end with the same picture, and it must not flicker
    quiet = true; const float seconds = n > 4 ? atof(a[4]) : 2; if (!open()) { puts(error); return 1; } Player p; for (float t = 0; t < seconds; t += 1 / 50.0f) p.step(t);
    std::vector<uint16_t> ends[2]; int changes[2] = {}, settled[2] = {}, left[2] = {}, drawn = 0;
    for (int way = 0; way < 2; way++) {
      for (int k = 0; k < 400; k++) draw(way ? 20 : 0.05f);
      for (int k = 0, was = -1; k < 1500; k++) { draw(); const int now = engine::render::stats.leftOut; if (now != was) { changes[way] += k > 600; settled[way] = k; } was = now; }
      const uint16_t *q = hw::picture3d(); ends[way].assign(q, q + 96000); left[way] = engine::render::stats.leftOut; drawn = engine::render::stats.drawn;
    }
    const bool same = ends[0] == ends[1], ok = same && !changes[0] && !changes[1];
    printf("%s drawn %d, left out %d / %d, at rest after %d / %d pictures, later changes %d / %d%s\n", ok ? "ok    " : "WRONG ", drawn, left[0], left[1], settled[0], settled[1], changes[0], changes[1], same ? "" : ", other pictures");
    int finer = 0, coarser = 0, was = engine::render::stats.step, most = was, back = 0, way = 0, late = 0, slow = 0;   // and while the game goes on: how often details come and go. back: soon after the other direction
    for (int k = 0; k < 1000; k++) {
      p.step(seconds + k / 50.0f); draw(); const auto &s = engine::render::stats; const int now = s.step; slow += engine::render::pace * (s.drawn - 0.7f * s.hidden) + s.pixels * 0.02f > 33000 && now < 24; late++; if (now == was) continue;
      (now < was ? finer : coarser)++; if ((now > was ? 1 : -1) != way && late < 50) back++;
      way = now > was ? 1 : -1; late = 0; was = now; if (now > most) most = now;
    }
    printf("       in 20 seconds of playing %d times finer, %d times coarser, %d of them soon back again, coarsest step %d; %d of 1000 pictures took more than 33 ms although something could have been left out\n", finer, coarser, back, most, slow);
    engine::game::close(); return !ok;
  }
  if (mode == "memory") {   // plays again and again, and each time another request for memory gets nothing. memory-test.ps1 goes through all of them
    quiet = true; const long first = n > 4 ? atol(a[4]) : 0, step = n > 5 ? atol(a[5]) : 1; const int pictures = n > 6 ? atoi(a[6]) : 10; failOn = n > 7 && !strcmp(a[7], "on"); int runs = 0, opened = 0, lost = 0;
    for (long i = first;; i += step) {
      const size_t was = all.now; fake = 0; calls = 0; failAt = i; printf("%ld ", i);
      if (open()) { opened++; Player p; for (int k = 0; k < pictures; k++) p.step(k / 50.0f); draw(); }
      const long used = calls; failAt = -1; engine::game::close(); runs++;
      if (all.now != was) { lost++; printf("LOST %d bytes at request %ld (%s)\n", (int)(all.now - was), i, error); }
      if (used <= i) { printf("\nEND %ld requests, %d runs, %d opened, %d lost memory\n", used, runs, opened, lost); return lost != 0; }
    }
  }
  const float seconds = n > 3 ? atof(a[3]) : 2, every = n > 4 ? atof(a[4]) : 0; const char *prefix = n > 5 ? a[5] : "pic";
  uint32_t t0 = hw::micros(); const bool ok = open();
  printf("open: %s, %.1f ms, engine %zu KB (most %zu, on the GIGA %zu), Luau and others %zu KB (most %zu), all together most %zu\n", ok ? "ok" : error, (hw::micros() - t0) / 1000.0, engineUse.now / 1024, engineUse.most / 1024, engineUse.mostWithHeads / 1024, rest.now / 1024, rest.most / 1024, all.mostWithHeads / 1024);
  uint32_t most = 0; double sum = 0; int count = 0, shot = 0; bool stopped = false;
  Player player;
  if (ok) for (float t = 0; t < seconds; t += 1 / 50.0f, count++) {
    uint32_t b = hw::micros(); player.step(t); uint32_t d = hw::micros() - b; sum += d; if (d > most) most = d;
    if (engine::game::failure()) { printf("stopped: %s\n", engine::game::failure()); stopped = true; break; }
    if (every < 0 && count % 100 == 0) { auto k = engine::game::numbers(); printf("  %.0f s: parts %d, objects %d, luau %zu KB, engine %zu KB\n", t, k.parts, k.objects, k.luauMemory / 1024, k.engineMemory / 1024); }
    if (every > 0 && t >= shot * every) { draw(); if (getenv("STATS")) printf("  drawn %d, small ones left out %d, hidden %d, faces %d, pixels %u\n", engine::render::stats.drawn, engine::render::stats.leftOut, engine::render::stats.hidden, engine::render::stats.faces, engine::render::stats.pixels); char name[300]; snprintf(name, sizeof name, "%s%02d.bmp", prefix, shot++); save(name); }
  }
  if (ok) {
    draw(); auto k = engine::game::numbers(); printf("parts %d, objects %d, drawn %d | one step on the PC %.2f ms, most %.1f\n", k.parts, k.objects, k.drawn, sum / (count ? count : 1) / 1000, most / 1000.0);
    const auto c = engine::game::costs(); printf("arranged %d times, %.2f ms on the PC; %d of %d loose pieces move\n", c.arranged, c.arrange, c.awake, c.pieces);
    printf("engine now %zu KB, most %zu, %zu pieces (on the GIGA now %zu, most %zu) | Luau now %zu KB, most %zu | both, most %zu\n", engineUse.now / 1024, engineUse.most / 1024, engineUse.pieces, (engineUse.now + engineUse.heads) / 1024, engineUse.mostWithHeads / 1024, rest.now / 1024, rest.most / 1024, all.mostWithHeads / 1024);
  }
  engine::game::close(); printf("closed, memory left %zu bytes\n", all.now);
  return !ok || stopped || all.now ? 1 : 0;
}
