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
#include "../hw/net.h"
#include "alerts.h"
#include "apps.h"
#include "events.h"
#include "files.h"
#include "host.h"
#include "shell.h"
#include "storage.h"
#include "web.h"
#include "zone.h"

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

// Gets bytes from the PC. It sends 128 at a time and waits for a dot after each part. False when it stops sending
static bool fetch(uint8_t *to, size_t size) {
  uint32_t start = hw::millis();
  for (size_t n = 0; n < size;) {
    int c = hw::usbRead();
    hw::alive();
    if (c < 0) { if (hw::millis() - start > 3000) return false; continue; }
    to[n++] = c; start = hw::millis();
    if (n % 128 == 0 || n == size) hw::usbWrite(".", 1);
  }
  return true;
}
// Receives an app and opens it
static void receive(const char *id, size_t size) {
  char *source = size ? (char *)hw::slowAlloc(size + 1) : nullptr;
  if (!source) { say("ERR no room"); return; }
  say("READY");
  if (!fetch((uint8_t *)source, size)) { hw::slowFree(source); say("ERR timeout"); return; }
  source[size] = 0;
  if (apps::find(id)) host::close();   // it may be the app or game on the screen
  App *app = apps::install(id, source, size);
  if (!app) { hw::slowFree(source); shell::home(); say("\nERR the app list is full"); return; }
  if (!app->game) shell::open(id);
  else if (!shell::open("worlds", id)) { shell::home(); say("\nERR games need the app Worlds, and it is not on the chip"); return; }
  say("\nOK");
}

// ---- Files on the chip ----
static void sayFiles() { if (files::problem()) say("%s", files::problem()); else say("The files work. %u of %u KB used", (unsigned)(files::used() / 1024), (unsigned)(files::total() / 1024)); }
static void receiveFile(const char *name, size_t size, uint32_t expected) {
  if (files::inUse(name)) shell::reload();
  if (files::work() && size > 500 && size + 64 * 1024 > files::total() - files::used()) { say("ERR there is not enough room on the chip"); return; }
  files::File *f = files::create(name);
  if (!f) { say("ERR %s", files::why()); return; }
  say("READY");
  static uint8_t room[1024]; bool ok = true;
  for (size_t n = 0; n < size; n += sizeof room) {
    const size_t part = size - n < sizeof room ? size - n : sizeof room;
    if (!fetch(room, part)) { files::abandon(f); say("\nERR timeout"); return; }
    ok = ok && files::write(f, room, part);   // after a mistake, still listen to the rest
  }
  if (ok && files::checksum(f) != expected) { files::abandon(f); say("\nERR it did not arrive well"); return; }
  if (!ok) { const char *why = files::why(); files::abandon(f); say("\nERR %s", why); return; }
  uint32_t sum;
  if (!files::close(f) || !files::check(name, sum) || sum != expected) say("\nERR it could not be stored: %s", files::why()); else { apps::stored(name); say("\nOK"); }
}
static void listFiles(const char *folder) {   // reads every file as a whole, to see whether it is damaged
  files::Item *items = (files::Item *)hw::slowAlloc(300 * sizeof(files::Item));
  for (int i = 0, n = items ? files::list(folder, items, 300) : 0; i < n; i++) {
    char name[files::LONGEST]; uint32_t sum;
    if (snprintf(name, sizeof name, "%s/%s", folder, items[i].name) >= (int)sizeof name) continue;
    if (items[i].isFolder) { listFiles(name); continue; }
    bool good = files::check(name, sum); say("%s %u %08x %s", name, (unsigned)items[i].size, (unsigned)sum, good ? "good" : "damaged");
  }
  hw::slowFree(items);
}
// Does a restart in the middle of writing ever harm a file? Step after step, this saves A, saves B and removes B, until
// the restart comes. The number of the step survives, so afterwards it is clear what must be there. The next try begins
// with the step that was cut.
static const char A[] = "mine/trial-a.bin", B[] = "mine/trial-b.bin";
static uint32_t trialWord(uint32_t step, size_t i) { return (step * 2654435761u) ^ (i * 40503u + step); }
static size_t trialWords(uint32_t step) { return 5 + step * 7919 % 9000; }   // up to 36 KB
static uint32_t stepOf(const char *name) {   // 0 = not there, 1 = damaged or mixed
  size_t size; bool good = true; uint32_t step = 1;
  if (!files::sizeOf(name, size)) return 0;
  uint32_t *p = (uint32_t *)files::load(name, size);
  if (!p) return 1;
  for (uint32_t s = hw::kept(hw::TRIAL), k = 0; k < 4 && s > 2; k++, s--) if (p[0] == trialWord(s, 0)) step = s;
  if (size != trialWords(step) * 4) good = false; else for (size_t i = 0; i < size / 4; i++) good &= p[i] == trialWord(step, i);
  hw::slowFree(p);
  return good ? step : 1;
}
static void tryRestart(uint32_t us) {
  uint32_t *p = (uint32_t *)hw::slowAlloc(9005 * 4);
  if (!p) return;
  hw::restartIn(us);
  for (uint32_t step = hw::kept(hw::TRIAL); ; step++) {
    const size_t n = trialWords(step); for (size_t i = 0; i < n; i++) p[i] = trialWord(step, i);
    hw::keep(hw::TRIAL, step);
    if (step % 3 == 2) files::remove(B); else if (!files::save(step % 3 ? B : A, p, n * 4)) { hw::keep(hw::TRIAL, 1); for (;;) hw::alive(); }   // saving itself must never fail
  }
}
static void checkTrial() {   // now: the step that the restart cut. The one before it must be complete
  const uint32_t now = hw::kept(hw::TRIAL), a = stepOf(A), b = stepOf(B), lastA = now / 3 * 3;
  const bool goodA = a == lastA || (now % 3 == 0 && a == now - 3), goodB = now % 3 == 1 ? b == now || !b : now % 3 == 2 ? b == now - 1 || !b : !b;
  say("%s step %u cut %s | A is from step %u, B from %u", goodA && goodB && files::work() ? "good" : "BAD", (unsigned)now, now % 3 == 2 ? "removing B" : now % 3 ? "saving B" : "saving A", (unsigned)a, (unsigned)b);
}
// Many files in one folder: then LittleFS has to tidy up its list often, and that must not take long. While the radio starts, about 2.7 s
static void testMany() {
  const int MANY = 50, SAVES = 150; uint32_t last[MANY] = {}, longest = 0; unsigned bad = 0; char name[40];
  uint32_t *p = (uint32_t *)hw::slowAlloc(4000);
  auto call = [&](int i) { snprintf(name, sizeof name, "mine/trial-%d.bin", i); return name; };
  for (uint32_t k = 1; p && k <= SAVES; k++) {
    const int i = k * 17 % MANY; const size_t n = k * 379 % 1000;
    for (size_t j = 0; j < n; j++) p[j] = trialWord(k, j);
    const uint32_t waited = hw::chipWaited(); uint32_t t = hw::millis(); if (files::save(call(i), p, n * 4)) last[i] = k; else bad++;
    const int32_t took = hw::millis() - t - (hw::chipWaited() - waited); t = took > 0 ? took : 0; if (t > longest) longest = t;
  }
  for (int i = 0; i < MANY; i++) if (last[i]) {
    size_t n; uint32_t *q = (uint32_t *)files::load(call(i), n); bool good = q && n == last[i] * 379 % 1000 * 4;
    for (size_t j = 0; good && j < n / 4; j++) good = q[j] == trialWord(last[i], j);
    hw::slowFree(q); bad += !good; files::remove(name);
  }
  hw::slowFree(p);
  say("%s %d saves in %d files: %u mistakes, longest %u ms", p && !bad && longest < 3500 ? "good" : "BAD", SAVES, MANY, bad, (unsigned)longest);
}
static void measureFiles() {
  const size_t SIZE = 1024 * 1024; uint32_t seed = 7, t, sum; const char *name = "mine/trial-a.bin";
  uint8_t *p = (uint8_t *)hw::slowAlloc(SIZE); size_t n;
  if (!p) { say("ERR no memory"); return; }
  for (size_t i = 0; i < SIZE; i++) { seed = seed * 1103515245 + 12345; p[i] = seed >> 16; }
  files::times = {};
  t = hw::millis(); bool ok = files::save(name, p, SIZE); t = hw::millis() - t; hw::slowFree(p);
  if (!ok) { say("ERR %s", files::why()); return; }
  const files::Times w = files::times; files::times = {}; uint32_t whole = hw::micros();
  p = (uint8_t *)files::load(name, n); whole = hw::micros() - whole;
  uint32_t c = hw::micros(); ok = files::check(name, sum); c = hw::micros() - c;
  files::File *f = files::open(name); uint32_t step[3] = {}, longest[3] = {}, k = 0, first = hw::micros();
  if (p && f) for (size_t size : { 256u, 4096u, 65536u }) { for (int i = 0; i < 50; i++) { seed = seed * 1103515245 + 12345; uint32_t u = hw::micros(); ok &= files::read(f, (seed >> 4) % (SIZE - size), p, size) == size; u = hw::micros() - u; step[k] += u / 50; if (u > longest[k]) longest[k] = u; } k++; }
  first = hw::micros(); for (size_t at = 0; p && f && at < SIZE; at += 16384) ok &= files::read(f, at, p, 16384) == 16384; first = hw::micros() - first;
  if (f) files::close(f);
  hw::slowFree(p); files::remove(name);
  say("1 MB saved in %u ms (%u blocks erased, %.1f ms each; 4 KB written in %.1f ms) | loaded in %.1f ms, checked in %.1f ms, read in parts of 16 KB in %.1f ms | from anywhere: 256 bytes %.2f ms (longest %.2f), 4 KB %.2f (%.2f), 64 KB %.2f (%.2f)%s",
    (unsigned)t, (unsigned)w.erases, w.eraseUs / 1000.0 / (w.erases ? w.erases : 1), w.writeUs / 1000.0 / (w.written / 4096.0), whole / 1000.0, c / 1000.0, first / 1000.0, step[0] / 1000.0, longest[0] / 1000.0, step[1] / 1000.0, longest[1] / 1000.0, step[2] / 1000.0, longest[2] / 1000.0, ok ? "" : " | SOMETHING FAILED");
}
static void runFiles(const char *line) {
  char name[files::LONGEST] = ""; unsigned size, sum;
  auto answer = [](bool ok) { if (ok) say("OK"); else say("ERR %s", files::why()); };
  if (!line[0]) sayFiles();
  else if (!strcmp(line, "list")) { listFiles("system"); listFiles("mine"); say("END"); }
  else if (sscanf(line, "send %63s %u %x", name, &size, &sum) == 3) receiveFile(name, size, sum);
  else if (sscanf(line, "remove %63s", name) == 1) { if (files::inUse(name)) shell::reload(); answer(files::remove(name)); }
  else if (!strcmp(line, "done")) { shell::reload(); sayFiles(); }   // after files have changed
  else if (!strcmp(line, "setup") || !strcmp(line, "setup again")) { shell::reload(); bool ok = files::setup(line[5]); shell::reload(); answer(ok); }
  // For tests
  else if (!strcmp(line, "missing")) { say("OK"); hw::sleep(100); files::hideChip(); }   // restarts as if there were no chip, until the next restart
  else if (sscanf(line, "damage last %63s", name) == 1) answer(files::damage(name, true));
  else if (sscanf(line, "damage %63s", name) == 1) answer(files::damage(name, false));
  else if (!strcmp(line, "speed")) measureFiles();
  else if (!strcmp(line, "many")) testMany();
  else if (!strcmp(line, "others")) { uint32_t a, b; if (files::sumOfOthers(a, b)) say("The parts of Wi-Fi and Arduino: %08x before ours, %08x behind it", (unsigned)a, (unsigned)b); else say("ERR %s", files::why()); }
  else if (!strcmp(line, "trial begin")) { files::remove(A); files::remove(B); hw::keep(hw::TRIAL, 2); say("OK"); }
  else if (sscanf(line, "trial %u", &size) == 1) { say("OK"); hw::sleep(50); tryRestart(size); }
  else if (!strcmp(line, "trial")) checkTrial();
  else say("ERR what is 'files %.40s'?", line);
}

// Takes and returns random pieces of memory, writes to every one, and looks for damage
static void testMemory() {
  struct Piece { uint8_t *p; uint32_t size, mark; }; Piece *piece = (Piece *)hw::slowAlloc(600 * sizeof(Piece)); if (!piece) { say("ERR not enough memory"); return; }
  uint32_t seed = 1, longest = 0, total = 0; int bad = 0, full = 0; const int ROUNDS = 60000;
  auto roll = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
  size_t before = hw::slowUsed(), large = hw::slowLargest();
  for (int i = 0; i < 600; i++) piece[i].p = nullptr;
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
  for (int i = 0; i < 600; i++) hw::slowFree(piece[i].p);
  bool whole = heap::check() && hw::slowUsed() == before && hw::slowLargest() == large; hw::slowFree(piece);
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
static bool decode(const char *from, char *to, size_t size) {   // base64, up to the next space
  uint32_t v = 0; int bits = 0; size_t n = 0;
  for (; *from && *from != ' ' && *from != '='; from++) {
    const char c = *from; const int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (d < 0) return false;
    v = v << 6 | d; bits += 6; if (bits >= 8) { bits -= 8; if (n + 1 >= size) return false; to[n++] = (char)(v >> bits); }
  }
  to[n] = 0; return true;
}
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
  else if (!strncmp(line, "time ", 5)) { char *more; const long long t = strtoll(line + 5, &more, 10); if (*more) zone::suggest(atoi(more), t); else hw::setClock(t); say("OK"); }   // local time, and the minutes east of Greenwich
  else if (!strncmp(line, "notify ", 7)) { alerts::show(line + 7, true); say("OK"); }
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
  else if (!strcmp(line, "files")) runFiles("");
  else if (!strncmp(line, "files ", 6)) runFiles(line + 6);
  else if (!strcmp(line, "store")) say("%s", storage::state());
  else if (!strcmp(line, "store clear")) say(storage::clear() ? "OK" : "ERR");
  else if (!strcmp(line, "memtest")) testMemory();
  else if (!strcmp(line, "state")) say("%s %s", shell::appId(), shell::hasFailed() ? "failed" : "running");
  else if (!strcmp(line, "crash")) { say("OK"); hw::sleep(50); ((void (*)())0xDEAD0001)(); }   // to test the restart after a crash
  else if (!strcmp(line, "abort")) { say("OK"); hw::sleep(50); abort(); }                        // to test an error that Mbed OS itself reports
  else if (!strcmp(line, "hang")) { say("OK"); for (;;) {} }                                     // to test the watchdog
  else if (!strcmp(line, "net pause")) { net::leave(); hw::sleep(300); say("OK"); }   // before an upload. A router that is not told refuses the GIGA for half a minute afterwards
  else if (!strcmp(line, "restart")) { net::leave(); say("OK"); hw::sleep(300); hw::restart(); }
  else if (!strcmp(line, "game")) {
    engine::game::Numbers n = engine::game::numbers(); const char *why = engine::game::failure();
    say("parts %d, drawn %d, objects %d | scripts %.2f ms, physics %.2f ms, render %.2f ms, copy %.2f ms (longest %.1f) | Luau %u KB, engine %u KB%s%.*s", n.parts, n.drawn, n.objects, n.scriptMs, n.physicsMs, n.renderMs, n.copyMs, hw::longestCopy() / 1000.0, (unsigned)(n.luauMemory / 1024), (unsigned)(n.engineMemory / 1024), why ? " | stopped: " : "", why ? (int)strcspn(why, "\r\n") : 0, why ? why : "");
  }
  else if (!strcmp(line, "costs")) { const engine::game::Costs c = engine::game::costs(); say("arrange %.2f ms, prepare %.2f ms, draw %.2f ms | arranged %d times, %d of %d loose pieces move, %d small parts left out | the largest that moves: %s, %d parts, %.1f studs/s, spare %.2f", c.arrange, c.prepare, c.draw, c.arranged, c.awake, c.pieces, c.leftOut, c.name, c.parts, c.speed, c.spare); }
  else if (!strcmp(line, "stat")) {
    auto &t = host::frame;
    say("fps %.1f | input %.2f ms, update %.2f ms, draw %.2f ms, show %.2f ms | app memory %u KB | slow memory %u of %u KB, largest free %u KB | fast memory free %u KB | stack %u of %u bytes",
      t.fps, t.inputMs, t.updateMs, t.drawMs, t.showMs, (unsigned)(host::memoryUsed() / 1024), (unsigned)(hw::slowUsed() / 1024), (unsigned)(hw::slowTotal() / 1024), (unsigned)(hw::slowLargest() / 1024),
      (unsigned)(hw::fastFree() / 1024), (unsigned)hw::mainStackPeak(), (unsigned)hw::mainStackSize());
  }
  else if (sscanf(line, "peek %x %d", (unsigned *)&x, &y) == 2) { char t[390]; size_t n = 0; for (int i = 0; i < y && i < 40; i++) n += snprintf(t + n, sizeof t - n, "%08lx ", *(volatile unsigned long *)(x + i * 4)); say("%s", t); }   // for finding faults: reads the memory or registers at an address
  else if (!strncmp(line, "where", 5)) { char t[390]; net::whereIs(line[5] ? line + 6 : "", t, sizeof t); say("%s", t); }   // where a task waits: "where net"
  else if (!strcmp(line, "net")) { static char t[700]; net::describe(t, sizeof t); hw::usbWrite(t, strlen(t)); hw::usbWrite("\n", 1); }
  else if (!strncmp(line, "net join ", 9)) { char a[40], b[80]; const char *two = strchr(line + 9, ' '); const bool ok = decode(line + 9, a, sizeof a) && decode(two ? two + 1 : "", b, sizeof b) && web::useNetwork(a, b); memset(b, 0, sizeof b); memset(line, 0, strlen(line)); say(ok ? "OK" : "ERR the name or the password is too long"); }   // both in base64, see tools/wifi.ps1
  else if (!strncmp(line, "net try ", 8)) { char a[40], b[80]; const char *two = strchr(line + 8, ' '); const bool ok = decode(line + 8, a, sizeof a) && decode(two ? two + 1 : "", b, sizeof b); if (ok) net::join(a, b, true); say(ok ? "OK" : "ERR"); }   // for tests: like net join, but not remembered
  else if (!strcmp(line, "net forget")) { web::useNetwork("", ""); say("OK"); }
  else if (!strncmp(line, "claude key ", 11)) { char k[300]; const bool ok = decode(line + 11, k, sizeof k) && web::keepKey(k); memset(k, 0, sizeof k); memset(line, 0, strlen(line)); say(ok ? "OK" : "ERR it is too long"); }   // see tools/claude-key.ps1
  else if (!strncmp(line, "type ", 5)) { for (const char *s = line + 5; *s; ) { Event e = {}; e.kind = Event::TEXT; const uint8_t c = *s; const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; snprintf(e.key, sizeof e.key, "%.*s", n, s); s += strnlen(s, n); events::push(e); } say("OK"); }   // as if it was typed, up to 60 letters at once
  else if (sscanf(line, "claude pretend %3s", a) == 1) { web::pretend(!strcmp(a, "on")); say("OK"); }
  else if (!strcmp(line, "net scan")) { net::scan(); say("OK"); }
  else if (!strcmp(line, "net list")) { net::Network l[24]; const int k = net::networks(l, 24); say("%s%d networks", net::scanning() ? "still looking, " : "", k); }   // not their names: they are nobody's business
  else if (line[0]) say("ERR what is '%.40s'?", line);
}

// Lines that begin with ~ belong to the internet connection through the cable, and may come in between all others
void poll() {
  static const size_t LONG = 1600; static char *line = nullptr; static size_t n = 0;
  if (!line && !(line = (char *)hw::slowAlloc(LONG))) return;
  stepCycle(); stepProfile();
  auto next = [&] {   // is there a whole line?
    for (int c; (c = hw::usbRead()) >= 0;) {
      if (c == '\n') { line[n] = 0; n = 0; if (line[0] != '~') return true; net::cableLine(line); }
      else if (c != '\r' && n < LONG - 1) line[n++] = c;
    }
    return false;
  };
  if (next()) {
    run(line);
    for (uint32_t t = hw::millis(); holdPicture && hw::millis() - t < 300;) if (next()) { run(line); break; }
    holdPicture = false;
  }
  char out[900]; for (int i = 0; i < 8 && net::cableOut(out, sizeof out - 1); i++) { const size_t k = strlen(out); out[k] = '\n'; hw::usbWrite(out, k + 1); }
}

}
