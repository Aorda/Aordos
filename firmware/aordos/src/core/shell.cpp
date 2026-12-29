#include "shell.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../hw/hw.h"
#include "apps.h"
#include "dev.h"
#include "events.h"
#include "gfx.h"
#include "host.h"

namespace shell {

using gfx::rgb;
static const int BAR = 52;                       // height of the status bar, about 5.5 mm
static const int HOME_WIDTH = 170;               // the part of the bar that goes home
static const gfx::Color INK = rgb(20, 24, 40), PAPER = rgb(245, 239, 225), BLUE = rgb(36, 72, 216), PRESSED = rgb(60, 68, 100);

static App *current = nullptr, *next = nullptr;
static char argument[64]; static bool hasArgument = false;
static bool failed = false;                      // the error screen is showing
static uint32_t barUntil = 0;                    // fullscreen apps: the bar is pulled down until then
static enum Owner : uint8_t { NOBODY, APP, SYSTEM } owner[hw::MAX_FINGERS];
static int pressedButton = 0;                    // 1 = home, 2 = restart
static int pressedFinger = -1, pulledFrom = -1;

void log(const char *format, ...) {
  char line[260];
  va_list a; va_start(a, format); vsnprintf(line, sizeof line, format, a); va_end(a);
  dev::log(line);
}
bool open(const char *id, const char *arg) {
  App *a = apps::find(id);
  if (a) { next = a; hasArgument = arg; snprintf(argument, sizeof argument, "%s", arg ? arg : ""); }
  return a != nullptr;
}
void home() { open("home"); }
const char *appId() { return next ? next->id : current ? current->id : ""; }
bool hasFailed() { return failed && !next; }

static bool isHome() { return current && !strcmp(current->id, "home"); }
static bool barShown() { return failed || !current->fullscreen || (int32_t)(barUntil - hw::millis()) > 0; }
static int appTop() { return current->fullscreen ? 0 : BAR; }

static char title[50], message[700];                        // what went wrong, for the error screen
static void fail() {
  failed = true;
  snprintf(title, sizeof title, "%s stopped", current->name);
  snprintf(message, sizeof message, "%s", host::error());   // closing the app clears it
  log("%s stopped: %s", current->name, message);
  host::close();
}

// Buttons of the shell. Returns 0 for none.
static int buttonAt(int x, int y) {
  if (y < BAR && x < HOME_WIDTH && barShown()) return 1;
  if (failed && y >= hw::H - 100) return x < hw::W / 2 ? 1 : 2;
  return 0;
}

static void handle(const Event &e) {
  if (e.kind >= Event::KEY_DOWN) {
    if (!strcmp(e.key, "escape")) { if (e.kind == Event::KEY_DOWN) home(); }
    else if (!failed && !host::input(e, 0)) fail();
    return;
  }
  Owner &o = owner[e.finger];
  if (e.kind == Event::TOUCH_DOWN) {
    // The shell takes fingers on its own parts first, so an app can never block the way home
    bool pull = !failed && current->fullscreen && !isHome() && e.y < 24;
    o = failed || pull || (barShown() && e.y < BAR) ? SYSTEM : APP;
    if (o == SYSTEM) {
      int b = buttonAt(e.x, e.y);
      if (b) { pressedButton = b; pressedFinger = e.finger; }
      else if (pull) pulledFrom = e.finger;
    }
  }
  if (o == SYSTEM) {
    if (pulledFrom == e.finger && e.y > 60) { barUntil = hw::millis() + 4000; pulledFrom = -1; }
    if (e.kind == Event::TOUCH_UP) {
      if (pressedFinger == e.finger) {
        if (buttonAt(e.x, e.y) == pressedButton) { if (pressedButton == 1) home(); else next = current; }
        pressedButton = 0; pressedFinger = -1;
      }
      if (pulledFrom == e.finger) pulledFrom = -1;
    }
  } else if (o == APP && !failed && !host::input(e, appTop())) fail();
  if (e.kind == Event::TOUCH_UP) o = NOBODY;
}

static void switchApp() {
  App *a = next;
  next = nullptr;
  host::close();
  hw::setActivity(a->name);
  current = a; failed = false; barUntil = 0; pressedButton = 0; pressedFinger = pulledFrom = -1;
  for (auto &o : owner) o = NOBODY;   // fingers still down belong to the old app
  if (!host::open(a, hw::W, hw::H - appTop(), hasArgument ? argument : nullptr)) fail();
}

static void drawBar() {
  gfx::area(0, 0, hw::W, BAR);
  gfx::clear(INK);
  if (pressedButton == 1) gfx::rect(6, 6, HOME_WIDTH - 12, BAR - 12, PRESSED, 10);
  gfx::text("\xE2\x86\x90 Home", 20, 10, PAPER, gfx::NORMAL);
  gfx::text(current->name, (hw::W - gfx::textWidth(current->name, strlen(current->name), gfx::NORMAL)) / 2, 10, PAPER, gfx::NORMAL);
  int64_t t = hw::clock();
  if (t) {
    char s[8]; snprintf(s, sizeof s, "%02d:%02d", (int)(t / 3600 % 24), (int)(t / 60 % 60));
    gfx::text(s, hw::W - 95, 10, PAPER, gfx::NORMAL);
  }
}

static void drawError() {
  gfx::area(0, 0, hw::W, hw::H);
  gfx::clear(PAPER);
  gfx::text(title, 40, BAR + 24, INK, gfx::LARGE);
  // The message, broken into lines
  int y = BAR + 88, perLine = 60;
  for (const char *s = message; *s && y < hw::H - 130;) {
    const char *e = strchr(s, '\n'); int n = e ? e - s : strlen(s), take = n;
    if (n > perLine) { take = perLine; while (take > 20 && s[take] != ' ') take--; if (s[take] != ' ') take = perLine; }
    gfx::text(s, take, 40, y, INK, gfx::SMALL);
    y += 28; s += take;
    while (*s == ' ') s++;
    if (take == n && *s == '\n') s++;
  }
  auto button = [](float x, const char *label, int id) {
    gfx::rect(x, hw::H - 88, 350, 64, pressedButton == id ? PRESSED : BLUE, 14);
    gfx::text(label, x + (350 - gfx::textWidth(label, strlen(label), gfx::NORMAL)) / 2, hw::H - 72, PAPER, gfx::NORMAL);
  };
  button(40, "Home", 1); button(410, "Start again", 2);
}

static uint32_t last;
static float smooth(float old, float now) { return old + (now - old) * 0.1f; }

// The screen can only show 50.9, 25.5 or 17 pictures a second. A scene that is just too heavy would keep
// jumping between two of them. So go slower after a few late pictures, and faster only when there is clear room.
static void keepPace(uint32_t workUs) {
  static int pace = 1, late = 0, early = 0;
  const float room = hw::REFRESH_US * pace, faster = hw::REFRESH_US * (pace - 1);
  if (workUs > room * 0.985f) { early = 0; if (++late >= 3 && pace < 4) { pace++; late = 0; } }
  else if (pace > 1 && workUs < faster * 0.93f) { late = 0; if (++early >= 25) { pace--; early = 0; } }
  else { early = 0; if (late > 0) late--; }
  hw::setPace(pace);
}

static void picture() {
  hw::alive();
  if (next) { switchApp(); last = hw::micros(); }
  uint32_t t0 = hw::micros();
  float dt = (t0 - last) * 1e-6f; last = t0;
  if (dt > 0.005f) {   // right after opening an app dt means nothing
    host::frame.fps = smooth(host::frame.fps, 1 / dt);
    float refreshes = dt * 1e6f / hw::REFRESH_US, whole = roundf(refreshes);
    if (whole >= 1 && fabsf(refreshes - whole) < 0.15f) dt = whole * hw::REFRESH_US * 1e-6f;   // pictures appear at exact refreshes, so motion should too
  }
  events::pollTouch();
  dev::poll();
  for (Event e; !next && events::pop(e);) handle(e);
  uint32_t t1 = hw::micros();
  if (next) return;
  if (!failed && !host::update(dt > 0.1f ? 0.1f : dt)) fail();
  uint32_t t2 = hw::micros();
  if (!failed) { gfx::area(0, appTop(), hw::W, hw::H - appTop()); if (!host::draw()) fail(); }
  if (failed) drawError();
  if (barShown()) drawBar();
  uint32_t t3 = hw::micros();
  uint32_t waited = hw::waited();
  keepPace(t3 - t0 - waited);
  hw::show();
  auto &f = host::frame;
  f.inputMs = smooth(f.inputMs, (t1 - t0) / 1000.0f); f.updateMs = smooth(f.updateMs, (t2 - t1) / 1000.0f);
  f.drawMs = smooth(f.drawMs, (t3 - t2 - waited) / 1000.0f); f.showMs = smooth(f.showMs, (hw::micros() - t3 + waited) / 1000.0f);   // show: mostly waiting for the screen
}

void runSafely() {
  auto say = [](const char *s, float y, gfx::Color c, gfx::Size size) { gfx::text(s, 40, y, c, size); };
  gfx::area(0, 0, hw::W, hw::H);
  gfx::clear(INK);
  say("Safe mode", 60, PAPER, gfx::LARGE);
  say("Aordos crashed three times in a row right after starting,", 140, PAPER, gfx::SMALL);
  say("so it stopped to avoid crashing again. The last problem was:", 168, PAPER, gfx::SMALL);
  say(hw::lastCrash() ? hw::lastCrash() : "", 212, rgb(250, 190, 90), gfx::SMALL);
  say("Press RST once to try again, or upload another version.", 256, PAPER, gfx::SMALL);
  hw::show();
  for (;;) { hw::alive(); dev::poll(); hw::sleep(20); }
}

void run() {
  if (!hw::touchWorks()) log("The touch chip does not answer");
  if (hw::secondCoreStarts()) log("Warning: the second processor runs by itself. Use the command 'm4 off' once");
  apps::begin();
  host::begin();
  home();
  if (hw::lastCrash()) {   // tell what happened before going on
    current = next; next = nullptr; failed = true;
    snprintf(title, sizeof title, "Aordos restarted");
    snprintf(message, sizeof message, "Something went wrong and the GIGA had to restart.\n%s", hw::lastCrash());
    log("restarted after a crash in %s", hw::lastCrash());
  }
  for (;;) picture();
}

}
