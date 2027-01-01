#include "dev.h"
#include <stdarg.h>
#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/bench.h"
#include "../engine/game.h"
#include "../hw/heap.h"
#include "../hw/hw.h"
#include "apps.h"
#include "events.h"
#include "host.h"
#include "shell.h"
#include "storage.h"

namespace dev {

// The last lines that apps printed, kept until the PC asks for them
static char history[4096]; static size_t historySize = 0;
void log(const char *line) {
  size_t n = strlen(line) + 1;
  if (n >= sizeof history) return;
  if (historySize + n > sizeof history) {   // forget the oldest half
    size_t drop = sizeof history / 2;
    while (drop < historySize && history[drop - 1] != '\n') drop++;
    if (historySize - drop + n > sizeof history) drop = historySize;
    memmove(history, history + drop, historySize - drop); historySize -= drop;
  }
  memcpy(history + historySize, line, n - 1); history[historySize + n - 1] = '\n'; historySize += n;
}

static void say(const char *format, ...) {
  char s[400]; va_list a; va_start(a, format); int n = vsnprintf(s, sizeof s - 1, format, a); va_end(a);
  if (n > (int)sizeof s - 2) n = sizeof s - 2;
  s[n++] = '\n'; hw::usbWrite(s, n);
}

// The picture on the screen, row by row, as pairs of (how many, colour)
static void screenshot() {
  const uint16_t *fb = hw::shown();
  static uint16_t out[512]; int k = 0;
  uint32_t run = 0; uint16_t colour = 0;
  say("SHOT %d %d", hw::W, hw::H);
  auto flush = [&] { out[k++] = run; out[k++] = colour; if (k == 512) { hw::usbWrite(out, sizeof out); k = 0; } };
  for (int y = 0; y < hw::H; y++)
    for (int x = 0; x < hw::W; x++) {
      uint16_t c = fb[x * hw::H + hw::H - 1 - y];
      if (run && c == colour && run < 65535) run++;
      else { if (run) flush(); colour = c; run = 1; }
    }
  flush();
  hw::usbWrite(out, k * 2);
}

// Receives an app and opens it. The PC sends 128 bytes at a time and waits for a dot after each part.
static void receive(const char *id, size_t size) {
  char *source = size && size < 512 * 1024 ? (char *)hw::slowAlloc(size + 1) : nullptr;
  if (!source) { say("ERR no room"); return; }
  say("READY");
  uint32_t start = hw::millis();
  for (size_t n = 0; n < size;) {
    int c = hw::usbRead();
    hw::alive();
    if (c < 0) { if (hw::millis() - start > 3000) { hw::slowFree(source); say("ERR timeout"); return; } continue; }
    source[n++] = c; start = hw::millis();
    if (n % 128 == 0 || n == size) hw::usbWrite(".", 1);
  }
  source[size] = 0;
  if (apps::find(id)) host::close();   // it may be the app or game on the screen
  App *app = apps::install(id, source, size);
  if (!app) { hw::slowFree(source); shell::home(); say("\nERR the app list is full"); return; }
  if (app->game) shell::open("worlds", id); else shell::open(id);
  say("\nOK");
}

// Takes and returns random pieces of memory, writes to every one, and looks for damage
static void testMemory() {
  static struct { uint8_t *p; uint32_t size, mark; } piece[600];
  uint32_t seed = 1, longest = 0, total = 0; int bad = 0, full = 0; const int ROUNDS = 60000;
  auto roll = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
  size_t before = hw::slowUsed(), large = hw::slowLargest();
  for (auto &x : piece) x.p = nullptr;
  for (int i = 0; i < ROUNDS; i++) {
    auto &x = piece[roll() % 600];
    if (x.p) for (int j = 0; j < 3; j++) { uint32_t k = (j == 0 ? 0 : j == 1 ? x.size / 2 : x.size - 4) / 4 * 4; if (*(uint32_t *)(x.p + k) != x.mark + k) bad++; }
    uint32_t t = hw::micros();
    if (x.p) { hw::slowFree(x.p); x.p = nullptr; }
    else { uint32_t r = roll(); x.size = 4 + roll() % (r % 100 == 0 ? 200000 : r % 10 == 0 ? 20000 : 300); x.p = (uint8_t *)hw::slowAlloc(x.size); }
    t = hw::micros() - t; total += t; if (t > longest) longest = t;
    if (x.p) { if ((uintptr_t)x.p & 7) bad++; x.mark = roll(); for (int j = 0; j < 3; j++) { uint32_t k = (j == 0 ? 0 : j == 1 ? x.size / 2 : x.size - 4) / 4 * 4; *(uint32_t *)(x.p + k) = x.mark + k; } } else if (x.size > 0) full++;
    if (i % 5000 == 0) { hw::alive(); if (!heap::check()) bad += 1000; }
  }
  for (auto &x : piece) { hw::slowFree(x.p); x.p = nullptr; }
  bool whole = heap::check() && hw::slowUsed() == before && hw::slowLargest() == large;
  say("memory test: %d mistakes, %s | %.2f us each, longest %u us", bad, whole ? "everything back in one piece" : "NOT WHOLE AGAIN", (float)total / ROUNDS, (unsigned)longest);
}

// Opens and closes an app many times, to see whether memory gets lost
// The memory of the running app itself is left out, because that changes all the time.
static struct { char id[16], argument[16]; int left, wait; size_t slow, fast; bool inApp, warm; } cycle;
static void measureCycle() { cycle.slow = hw::slowUsed() - host::memoryUsed(); cycle.fast = hw::fastFree(); }
static void stepCycle() {
  if (!cycle.left) return;
  shell::stayAwake();
  if (shell::busy() || cycle.wait-- > 0) return;
  cycle.wait = 2;
  if (cycle.inApp) {
    shell::home(); cycle.inApp = false;
    if (!cycle.warm) return;   // the first round does not count: Aordos keeps the icons it had to draw
    if (--cycle.left == 0) { cycle.left = -1; cycle.wait = 4; }
  } else if (cycle.left < 0) {
    char s[160]; snprintf(s, sizeof s, "cycle %s done | slow memory %+d bytes | fast memory %+d bytes", cycle.id, (int)(hw::slowUsed() - host::memoryUsed() - cycle.slow), (int)(cycle.fast - hw::fastFree()));
    log(s); cycle.left = 0; shell::hurry = false;
  } else {
    if (!cycle.warm) { cycle.warm = cycle.slow != 0; measureCycle(); }
    shell::open(cycle.id, cycle.argument[0] ? cycle.argument : nullptr); cycle.inApp = true;
  }
}

// Collects where the processor is for some seconds, then lists the busiest places. aordos.ps1 profile turns them into names
static uint16_t *profiled = nullptr; static uint32_t profileEnd = 0;
static void stepProfile() {
  if (!profiled || (int32_t)(hw::millis() - profileEnd) < 0) return;
  hw::profile(nullptr);
  uint32_t all = 0; for (int i = 0; i < hw::PROFILE_SIZE; i++) all += profiled[i];
  say("PROFILE %u", (unsigned)all);
  for (int k = 0; k < 400; k++) {
    int best = 0; for (int i = 1; i < hw::PROFILE_SIZE; i++) if (profiled[i] > profiled[best]) best = i;
    if (profiled[best] * 2000u < all) break;
    say("%x %u", 0x08040000 + best * 32, profiled[best]); profiled[best] = 0; hw::alive();
  }
  say("END");
  hw::slowFree(profiled); profiled = nullptr;
}

static bool holdPicture = false;   // leaves a test picture on the screen long enough for a screenshot
static void run(char *line) {
  char a[24] = "", b[24] = ""; int x = 0, y = 0, f = 0;
  if (!strcmp(line, "ping")) { say("AORDOS 2.0"); return; }   // these do not wake Aordos when it rests
  if (!strcmp(line, "light")) { say(hw::lightOn() ? "on" : "off"); return; }
  if (sscanf(line, "finger %d %d", &x, &y) == 2) { events::pretend(x, y); say("OK"); return; }
  if (!strcmp(line, "rest")) { shell::rest(); say("OK"); return; }
  shell::stayAwake();
  if (!strcmp(line, "light off") || !strcmp(line, "light on")) { hw::setLight(!strcmp(line, "light on")); say("OK"); }   // off: until a finger touches the screen. Everything keeps running
  else if (!strcmp(line, "shot")) screenshot();
  else if (!strcmp(line, "log")) { hw::usbWrite(history, historySize); historySize = 0; say("END"); }
  else if (!strcmp(line, "home")) { shell::home(); say("OK"); }
  else if (sscanf(line, "open %15s %15s", a, b) >= 1) say(shell::open(a, b[0] ? b : nullptr) ? "OK" : "ERR no such app");
  else if (sscanf(line, "down %d %d %d", &f, &x, &y) == 3) { events::inject(f, x, y, true); say("OK"); }
  else if (sscanf(line, "up %d", &f) == 1) { events::inject(f, 0, 0, false); say("OK"); }
  else if (sscanf(line, "key %11s %7s", a, b) == 2) {
    Event e = {}; e.kind = !strcmp(b, "down") ? Event::KEY_DOWN : Event::KEY_UP;
    snprintf(e.key, sizeof e.key, "%s", a); events::push(e); say("OK");
  }
  else if (!strncmp(line, "time ", 5)) { hw::setClock(atoll(line + 5)); say("OK"); }
  else if (sscanf(line, "push %15s %d", a, &x) == 2) receive(a, x);
  else if (sscanf(line, "cycle %15s %d", a, &x) == 2 || sscanf(line, "cycle %15s %15s %d", a, b, &x) == 3) {
    if (!apps::find(a) || x < 1) { say("ERR"); return; }
    snprintf(cycle.id, sizeof cycle.id, "%s", a); snprintf(cycle.argument, sizeof cycle.argument, "%s", b); cycle.left = x; cycle.wait = 2; cycle.inApp = cycle.warm = false; cycle.slow = 0; shell::hurry = true; say("OK");
  }
  else if (sscanf(line, "bench3d %d %d %d", &x, &y, &f) >= 1) { char s[300]; engine::bench(x, s, sizeof s, y, f > 1 ? f : 1); say("%s", s); holdPicture = true; }
  else if (!strcmp(line, "m4")) say(hw::secondCoreStarts() ? "The second processor starts by itself. 'm4 off' stops that for good." : "The second processor stays off.");
  else if (!strcmp(line, "m4 off")) { say("OK"); hw::sleep(100); hw::keepSecondCoreOff(); }
  else if (sscanf(line, "profile %d", &x) == 1) {   // answers after x seconds
    if (profiled || !(profiled = (uint16_t *)hw::slowAlloc(hw::PROFILE_SIZE * 2))) { say("ERR"); return; }
    memset(profiled, 0, hw::PROFILE_SIZE * 2); profileEnd = hw::millis() + x * 1000; hw::profile(profiled);
  }
  else if (!strcmp(line, "store")) say("%s", storage::state());
  else if (!strcmp(line, "store clear")) say(storage::clear() ? "OK" : "ERR");
  else if (!strcmp(line, "memtest")) testMemory();
  else if (!strcmp(line, "state")) say("%s %s", shell::appId(), shell::hasFailed() ? "failed" : "running");
  else if (!strcmp(line, "crash")) { say("OK"); hw::sleep(50); ((void (*)())0xDEAD0001)(); }   // to test the restart after a crash
  else if (!strcmp(line, "hang")) { say("OK"); for (;;) {} }                                     // to test the watchdog
  else if (!strcmp(line, "restart")) { say("OK"); hw::sleep(100); hw::restart(); }
  else if (!strcmp(line, "game")) {
    engine::game::Numbers n = engine::game::numbers();
    say("parts %d, drawn %d, objects %d | scripts %.2f ms, physics %.2f ms, render %.2f ms, copy %.2f ms (longest %.1f) | Luau %u KB, engine %u KB", n.parts, n.drawn, n.objects, n.scriptMs, n.physicsMs, n.renderMs, n.copyMs, hw::longestCopy() / 1000.0, (unsigned)(n.luauMemory / 1024), (unsigned)(n.engineMemory / 1024));
  }
  else if (!strcmp(line, "stat")) {
    auto &t = host::frame;
    say("fps %.1f | input %.2f ms, update %.2f ms, draw %.2f ms, show %.2f ms | app memory %u KB | slow memory %u of %u KB, largest free %u KB | fast memory free %u KB | stack %u of %u bytes",
      t.fps, t.inputMs, t.updateMs, t.drawMs, t.showMs, (unsigned)(host::memoryUsed() / 1024), (unsigned)(hw::slowUsed() / 1024), (unsigned)(hw::slowTotal() / 1024), (unsigned)(hw::slowLargest() / 1024),
      (unsigned)(hw::fastFree() / 1024), (unsigned)hw::mainStackPeak(), (unsigned)hw::mainStackSize());
  }
  else if (line[0]) say("ERR what is '%.40s'?", line);
}

void poll() {
  static char line[100]; static size_t n = 0;
  stepCycle(); stepProfile();
  for (int c; (c = hw::usbRead()) >= 0;) {
    if (c == '\n') {
      line[n] = 0; n = 0; run(line);
      for (uint32_t t = hw::millis(); holdPicture && hw::millis() - t < 300;)
        if ((c = hw::usbRead()) == '\n') { line[n] = 0; n = 0; run(line); break; } else if (c >= 32 && n < sizeof line - 1) line[n++] = c;
      holdPicture = false;
      return;
    }
    if (c != '\r' && n < sizeof line - 1) line[n++] = c;
  }
}

}
