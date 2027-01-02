#include "keyboard.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "gfx.h"

namespace keyboard {
using gfx::rgb;
static const gfx::Color BACK = rgb(30, 35, 56), KEY = rgb(58, 66, 98), DARK = rgb(42, 48, 74), DOWN = rgb(92, 124, 250), PAPER = rgb(245, 239, 225), SOFT = rgb(150, 160, 190);

// Rows of texts; those of more than one letter are special keys. Widths are in tenths of a normal key
struct Key { const char *face; int width; };
static const int ROWS = 4, UNIT = 8, ROW = 56;
static const char *const PAGES[4][3] = {
  { "q w e r t y u i o p", "a s d f g h j k l", "shift z x c v b n m back" },
  { "1 2 3 4 5 6 7 8 9 0", "@ # $ _ & - + ( ) /", "more * \" ' : ; ! ? back" },
  { "~ ` | { } [ ] < > ^", "= % \\ ° € £ § « » •", "abc+ ¿ ¡ … — × ÷ ² back" },
  { "à á â ä ã å æ è é ê", "ë ì í î ï ı ò ó ô ö", "shift ù ú û ü ç ğ ş ñ back" } };
static const Key LAST[] = { { "123", 12 }, { "èğ", 9 }, { ",", 8 }, { "space", 29 }, { ".", 8 }, { "left", 8 }, { "right", 8 }, { "hide", 8 }, { "enter", 10 } };

struct Place { char face[8]; int x, y, w; };
static Place keys[48]; static int count = 0, page = 0; static bool upper = false, locked = false, wanted = false, stale = true;
static float shown = 0;                                  // 0 = away, 1 = all of it
static int pressed[hw::MAX_FINGERS] = { -1, -1, -1, -1, -1 }; static float held = 0; static int repeating = -1; static uint32_t lastShift = 0;

static void build() {
  count = 0; stale = false;
  auto add = [](const char *f, int n, int x, int y, int w) { Place &k = keys[count++]; snprintf(k.face, sizeof k.face, "%.*s", n, f); k.x = x; k.y = y; k.w = w; };
  for (int r = 0; r < 3; r++) {
    const char *s = PAGES[page][r]; int n = 0, all = 0;
    for (const char *p = s; *p; ) { const char *e = strchr(p, ' '); const int k = e ? e - p : strlen(p); all += k > 3 ? 15 : 10; n++; p += k + (e != nullptr); }
    int x = (hw::W - all * UNIT) / 2;
    for (const char *p = s; *p; ) { const char *e = strchr(p, ' '); const int k = e ? e - p : strlen(p), w = (k > 3 ? 15 : 10) * UNIT; add(p, k, x, r * ROW, w); x += w; p += k + (e != nullptr); }
  }
  int x = 0; for (const Key &k : LAST) { const char *f = k.face; if (page && !strcmp(f, "123")) f = "abc"; if (page == 3 && !strcmp(f, "èğ")) f = "123"; add(f, strlen(f), x, 3 * ROW, k.width * UNIT); x += k.width * UNIT; }
}
// Capital letters: of the alphabet, of Latin-1, and the Turkish ones
static void raise(const char *from, char *to) {
  const uint8_t a = from[0], b = from[1];
  strcpy(to, from);
  if (a >= 'a' && a <= 'z') to[0] = a - 32;
  else if (a == 0xC3 && b >= 0xA0 && b != 0xB7) to[1] = b - 32;
  else if (a == 0xC4 && b == 0x9F) to[1] = (char)0x9E; else if (a == 0xC5 && b == 0x9F) to[1] = (char)0x9E; else if (a == 0xC4 && b == 0xB1) strcpy(to, "I");
}
static void face(const Place &k, char *to) { if (upper && (page == 0 || page == 3) && strcmp(k.face, "back") && strcmp(k.face, "shift") && k.y < 3 * ROW) raise(k.face, to); else strcpy(to, k.face); }
static bool isSpecial(const Place &k) { const char *f = k.face; if (!strcmp(f, "èğ")) return true; const uint8_t a = f[0]; const int n = a < 0x80 ? 1 : a < 0xE0 ? 2 : 3; return (int)strlen(f) > n; }

static void send(Event::Kind kind, const char *key) { Event e = {}; e.kind = kind; snprintf(e.key, sizeof e.key, "%s", key); events::push(e); }
static void press(const Place &k) {
  const char *f = k.face;
  auto key = [](const char *n) { send(Event::KEY_DOWN, n); send(Event::KEY_UP, n); };
  auto turn = [](int p) { page = p; stale = true; };
  if (!isSpecial(k)) { char t[8]; face(k, t); send(Event::TEXT, t); if (upper && !locked) upper = false; return; }
  if (!strcmp(f, "back")) key("backspace"); else if (!strcmp(f, "space")) send(Event::TEXT, " "); else if (!strcmp(f, "enter") || !strcmp(f, "left") || !strcmp(f, "right")) key(f);
  else if (!strcmp(f, "shift")) { const uint32_t t = hw::millis(); if (locked) upper = locked = false; else if (upper && t - lastShift < 400) locked = true; else upper = !upper; lastShift = t; }   // twice quickly: it stays
  else if (!strcmp(f, "123")) turn(1); else if (!strcmp(f, "more")) turn(2); else if (!strcmp(f, "abc") ) turn(0); else if (!strcmp(f, "abc+")) turn(1); else if (!strcmp(f, "èğ")) turn(3);
  else if (!strcmp(f, "hide")) { wanted = false; send(Event::KEY_DOWN, "hide"); }
}
static bool repeats(const Place &k) { return !strcmp(k.face, "back") || !strcmp(k.face, "left") || !strcmp(k.face, "right"); }

void show(bool on) { if (on && !wanted) { page = 0; upper = locked = false; stale = true; } wanted = on; if (!on) for (int &p : pressed) p = -1; }
void spoil();
void reset() { spoil(); wanted = false; shown = 0; repeating = -1; for (int &p : pressed) p = -1; }
bool writing() { return wanted; }
int height() { return (int)(shown * HEIGHT + 0.5f); }
bool covers(int, int y) { return shown > 0 && y >= hw::H - height(); }
static int keyAt(int x, int y) {
  if (stale) build();
  y -= hw::H - ROWS * ROW; int best = -1, least = 1 << 30;
  for (int i = 0; i < count; i++) {                      // the nearest one in the row, so there are no gaps
    const Place &k = keys[i]; if (y / ROW != k.y / ROW) continue;
    const int d = x < k.x ? k.x - x : x >= k.x + k.w ? x - k.x - k.w + 1 : 0; if (d < least) { least = d; best = i; }
  }
  return best;
}
void touch(const Event &e) {
  int &p = pressed[e.finger];
  if (e.kind == Event::TOUCH_DOWN) {
    p = keyAt(e.x, e.y); if (p < 0) return;
    if (repeats(keys[p])) { press(keys[p]); repeating = e.finger; held = 0; }
  } else if (e.kind == Event::TOUCH_MOVE) { if (p >= 0 && !repeats(keys[p])) { const int k = keyAt(e.x, e.y < hw::H - height() ? hw::H - height() : e.y); if (k >= 0 && !repeats(keys[k])) p = k; } }   // a finger may slide to the right key
  else { const int k = p; p = -1; if (repeating == e.finger) repeating = -1; else if (k >= 0 && k < count) press(keys[k]); }
}
void step(float dt) {
  const float to = wanted ? 1 : 0; shown += fmaxf(-dt * 7, fminf(dt * 7, to - shown));
  if (repeating < 0 || pressed[repeating] < 0) return;
  held += dt; while (held > 0.42f) { press(keys[pressed[repeating]]); held -= 0.055f; }
}
static void arrow(float x, float y, float dx, float dy, gfx::Color c) {   // a small triangle's outline, pointing to (dx, dy)
  gfx::line(x - dx * 7 - dy * 8, y - dy * 7 - dx * 8, x + dx * 6, y + dy * 6, 3, c); gfx::line(x - dx * 7 + dy * 8, y - dy * 7 + dx * 8, x + dx * 6, y + dy * 6, 3, c);
}
static struct { const void *picture; uint32_t look; } done[2];   // what the two pictures of the screen hold; they take turns
static uint32_t look() { if (shown < 1) return 0; uint32_t v = 1 + page * 4 + upper * 2 + locked; for (int p : pressed) v = v * 53 + p + 2; return v | 0x80000000u; }
void spoil() { done[0].look = done[1].look = 0; }
int ready() { const void *f = hw::frame(); const uint32_t l = look(); for (auto &d : done) if (l && !stale && d.picture == f && d.look == l) return HEIGHT; return 0; }
void draw() {
  if (ready()) return;
  { const void *f = hw::frame(); auto &d = done[0].picture == f || !done[0].picture ? done[0] : done[1]; d.picture = f; d.look = look(); }
  if (shown <= 0) return;
  if (stale) build();
  const int top = hw::H - height();
  gfx::area(0, top, hw::W, hw::H - top); gfx::clear(BACK);
  for (int i = 0; i < count; i++) {
    const Place &k = keys[i]; bool down = false; for (int p : pressed) down |= p == i;
    const bool s = isSpecial(k), on = down || (!strcmp(k.face, "shift") && upper);
    gfx::rect(k.x + 3, k.y + 4, k.w - 6, ROW - 7, on ? DOWN : s && strcmp(k.face, "space") ? DARK : KEY, 9);
    const float x = k.x + k.w / 2.0f, y = k.y + ROW / 2.0f + 1; const char *f = k.face;
    if (!strcmp(f, "left")) arrow(x, y, -1, 0, PAPER); else if (!strcmp(f, "right")) arrow(x, y, 1, 0, PAPER); else if (!strcmp(f, "hide")) arrow(x, y, 0, 1, SOFT);
    else if (!strcmp(f, "shift")) { arrow(x, y - 2, 0, -1, PAPER); if (locked) gfx::rect(x - 9, y + 8, 18, 3, PAPER); }
    else if (!strcmp(f, "back")) { arrow(x - 6, y, -1, 0, PAPER); gfx::line(x - 10, y, x + 14, y, 3, PAPER); }
    else if (!strcmp(f, "enter")) { arrow(x - 6, y + 4, -1, 0, PAPER); gfx::line(x - 10, y + 4, x + 12, y + 4, 3, PAPER); gfx::line(x + 12, y + 5, x + 12, y - 9, 3, PAPER); }
    else if (!strcmp(f, "space")) gfx::line(x - 40, y + 8, x + 40, y + 8, 3, SOFT);
    else {
      char t[8]; face(k, t); const char *w = !strcmp(f, "more") ? "#+=" : !strcmp(f, "abc+") ? "123" : t; const gfx::Size z = s ? gfx::SMALL : gfx::NORMAL;
      gfx::text(w, x - gfx::textWidth(w, strlen(w), z) / 2.0f, y - gfx::lineHeight(z) / 2.0f, PAPER, z);
    }
  }
}
}
