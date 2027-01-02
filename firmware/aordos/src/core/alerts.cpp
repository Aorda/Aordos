#include "alerts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "gfx.h"
#include "storage.h"

namespace alerts {
static const int MOST = 8, KEPT = 10;
static Timer timerList[MOST]; static int timerCount = 0, lastId = 0;
static Message *kept = nullptr; static int keptCount = 0;
static char current[120]; static float slide = 0, left = 0; static bool rings = false, woke = false;

// What is remembered: when it is due by the clock, and the text
static void remember() {
  const int64_t now = hw::clock(); uint8_t v[MOST * 68]; size_t n = 0;
  for (int i = 0; i < timerCount && now; i++) { const int64_t at = now + (int64_t)(timerList[i].due - hw::seconds()); memcpy(v + n, &at, 8); memcpy(v + n + 8, timerList[i].text, 60); n += 68; }
  storage::save("!alerts", "timers", n ? v : nullptr, n);
}
void begin() {
  kept = (Message *)hw::slowAlloc(KEPT * sizeof(Message));
  size_t n; const uint8_t *v = storage::load("!alerts", "timers", n); const int64_t now = hw::clock();
  for (size_t i = 0; v && now && i + 68 <= n && timerCount < MOST; i += 68) { int64_t at; memcpy(&at, v + i, 8); if (at < now - 3600) continue; Timer &t = timerList[timerCount++]; t.id = ++lastId; t.due = hw::seconds() + (double)(at - now); memcpy(t.text, v + i + 8, 60); t.text[59] = 0; }
}
static void popUp(const char *text, bool ring) { snprintf(current, sizeof current, "%s", text); left = ring ? 60 : 7; rings = ring; woke = true; }
void show(const char *text, bool fromPc) {
  popUp(text, false);
  if (!fromPc || !kept) return;
  if (keptCount == KEPT) keptCount--;
  memmove(kept + 1, kept, keptCount * sizeof *kept); keptCount++;
  snprintf(kept[0].text, sizeof kept[0].text, "%s", text); kept[0].at = hw::clock();
}
int timer(double seconds, const char *text) {
  if (timerCount == MOST) return 0;
  Timer &t = timerList[timerCount++]; t.id = ++lastId; t.due = hw::seconds() + seconds; memset(t.text, 0, sizeof t.text); snprintf(t.text, sizeof t.text, "%s", text); remember(); return t.id;
}
bool cancel(int id) { for (int i = 0; i < timerCount; i++) if (timerList[i].id == id) { timerList[i] = timerList[--timerCount]; remember(); return true; } return false; }
int timers(const Timer *&l) { l = timerList; return timerCount; }
int messages(const Message *&l) { l = kept; return keptCount; }
bool visible() { return slide > 0; }
bool step(float dt) {
  for (int i = 0; i < timerCount; i++) if (hw::seconds() >= timerList[i].due) { popUp(timerList[i].text[0] ? timerList[i].text : "Time is up", true); timerList[i] = timerList[--timerCount]; remember(); break; }
  if (left > 0) { left -= dt; slide = fminf(slide + dt * 6, 1); } else slide = fmaxf(slide - dt * 6, 0);
  const bool w = woke; woke = false; return w;
}
bool touch(int, int y) { if (slide < 0.5f || left <= 0 || y > 92) return false; left = 0; return true; }
void draw() {
  if (slide <= 0) return;
  gfx::area(0, 0, hw::W, hw::H);
  const float y = -84 + slide * 96, beat = rings ? fabsf(sinf(hw::millis() * 0.006f)) : 0;
  const gfx::Color paper = gfx::rgb(245, 239, 225), ink = gfx::rgb(20, 24, 40);
  gfx::setAlpha(0.35f); gfx::rect(52, y + 6, 696, 72, ink, 20); gfx::setAlpha(1);
  gfx::rect(50, y, 700, 72, rings ? gfx::rgb(232, 98, 44) : gfx::rgb(42, 85, 224), 20);
  gfx::circle(90, y + 36, 15 + beat * 5, paper);
  if (rings) { gfx::line(90, y + 36, 90, y + 27, 3, ink); gfx::line(90, y + 36, 96, y + 39, 3, ink); } else gfx::rect(88, y + 28, 4, 10, ink, 2), gfx::rect(88, y + 41, 4, 4, ink, 2);
  // One line, or two if it is long
  const int n = strlen(current), line = 48; int cut = n; if (n > line) { cut = line; while (cut > 20 && current[cut] != ' ') cut--; if (current[cut] != ' ') cut = line; }
  gfx::text(current, cut, 124, y + (cut < n ? 11 : 23), paper, gfx::SMALL);
  if (cut < n) gfx::text(current + cut + (current[cut] == ' '), n - cut > line ? line : n - cut - (current[cut] == ' '), 124, y + 36, paper, gfx::SMALL);
}
}
