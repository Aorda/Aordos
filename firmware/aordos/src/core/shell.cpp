#include "shell.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../hw/hw.h"
#include "alerts.h"
#include "apps.h"
#include "dev.h"
#include "engine_api.h"
#include "events.h"
#include "files.h"
#include "gfx.h"
#include "host.h"
#include "icons.h"
#include "keyboard.h"
#include "storage.h"
#include "system_api.h"
#include "web.h"
#include "zone.h"
#include "../hw/net.h"

namespace shell {

using gfx::rgb;
static const int BAR = 52;                       // height of the status bar, about 5.5 mm
static const int HOME_WIDTH = 170;               // the part of the bar that goes home
static const gfx::Color INK = rgb(20, 24, 40), PAPER = rgb(245, 239, 225), BLUE = rgb(36, 72, 216), PRESSED = rgb(60, 68, 100);

static App *current = nullptr, *next = nullptr;
static char argument[64]; static bool hasArgument = false;
static bool failed = false;                      // the error screen is showing
static uint32_t barUntil = 0;                    // fullscreen apps: the bar is pulled down until then
static enum Owner : uint8_t { NOBODY, APP, SYSTEM, KEYS } owner[hw::MAX_FINGERS];
static char fresh[16] = "";                       // an app to open after the list of apps was made again, because files have changed
static int pressedButton = 0;                    // 1 = home, 2 = restart, 3 = Claude, 4 = edit
static int pressedFinger = -1, pulledFrom = -1;

// An app that closes shrinks into a circle, and the next one grows out of it. The home screen makes the first half
// itself when it opens an app, because there the circle begins at the building.
static const uint32_t CLOSING = 170, OPENING = 260;   // milliseconds
bool hurry = false;
static uint32_t closingSince = 0, openingSince = 0;     // 0 = not now
static gfx::Color curtain = 0;                          // the colour around the circle
bool busy() { return next || fresh[0] || openingSince; }
static bool homeBroken = false;                         // the planet caused trouble: the home screen starts without 3D
static uint32_t now() { uint32_t t = hw::millis(); return t ? t : 1; }

void log(const char *format, ...) {
  char line[260];
  va_list a; va_start(a, format); vsnprintf(line, sizeof line, format, a); va_end(a);
  dev::log(line);
}
bool open(const char *id, const char *arg) {
  if (apps::changed()) { snprintf(fresh, sizeof fresh, "%s", id); hasArgument = arg; snprintf(argument, sizeof argument, "%s", arg ? arg : ""); return true; }
  App *a = apps::find(id);
  if (a) { next = a; hasArgument = arg; snprintf(argument, sizeof argument, "%s", arg ? arg : ""); }
  return a != nullptr;
}
void home() { open("home"); }   // the home screen learns in switchApp where you come from
void reload() { host::close(); current = next = nullptr; failed = false; openingSince = closingSince = 0; hasArgument = false; apps::begin(); home(); }
const char *appId() { return fresh[0] ? fresh : next ? next->id : current ? current->id : ""; }
bool hasFailed() { return failed && !next; }

static bool isHomeApp(const App *a) { return a && !strcmp(a->id, "home"); }
static bool isHome() { return isHomeApp(current); }
static bool barShown() { return failed || !current->fullscreen || (int32_t)(barUntil - hw::millis()) > 0; }
static int appTop() { return current->fullscreen ? 0 : BAR; }

static char title[50], message[700];                        // what went wrong, for the error screen
static char lastFailed[16] = "";
const char *lastError(const char *&id) { id = lastFailed; return message; }
static void fail() {
  failed = true;
  if (isHome()) homeBroken = true;
  snprintf(title, sizeof title, "%s stopped", current->name);
  snprintf(message, sizeof message, "%s", host::error());   // closing the app clears it
  snprintf(lastFailed, sizeof lastFailed, "%s", current->id);
  log("%s stopped: %s", current->name, message);
  host::close();
}

// Claude can be asked from everywhere, with the little speech bubble in the bar
static const int CLAUDE_X = 592;
static bool hasClaude() { return strcmp(current->id, "claude") && apps::find("claude"); }
// An app in "mine" that made a mistake can be corrected at once, at that line
static bool canEdit() { return failed && current->from == App::MINE && apps::find("code"); }
static void edit() {
  const size_t n = strlen(current->name); const char *at = !strncmp(message, current->name, n) && message[n] == ':' ? message + n + 1 : "1"; char arg[40];
  snprintf(arg, sizeof arg, "%s:%d", current->id, atoi(at)); open("code", arg);
}
// Buttons of the shell. Returns 0 for none.
static int buttonAt(int x, int y) {
  if (y < BAR && x < HOME_WIDTH && barShown()) return 1;
  if (y < BAR && x >= CLAUDE_X - 14 && x < CLAUDE_X + 62 && barShown() && hasClaude()) return 3;
  if (failed && y >= hw::H - 100) return canEdit() ? x < 270 ? 1 : x < 530 ? 2 : 4 : x < hw::W / 2 ? 1 : 2;
  return 0;
}

static void handle(const Event &e) {
  if (e.kind == Event::TEXT && !keyboard::writing()) return;
  if (e.kind >= Event::KEY_DOWN) {
    if (!strcmp(e.key, "escape") && (failed || !isHome())) { if (e.kind == Event::KEY_DOWN) home(); }
    else if (!failed && !host::input(e, 0)) fail();
    // A key with one letter also types it
    if (e.kind == Event::KEY_DOWN && !failed && keyboard::writing()) {
      const bool space = !strcmp(e.key, "space"); uint8_t c = e.key[0]; const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : 3;
      if (space || (int)strlen(e.key) == n) { Event t = e; t.kind = Event::TEXT; if (space) strcpy(t.key, " "); if (!host::input(t, 0)) fail(); }
    }
    return;
  }
  Owner &o = owner[e.finger];
  if (e.kind == Event::TOUCH_DOWN) {
    // The shell takes fingers on its own parts first, so an app can never block the way home
    if (alerts::touch(e.x, e.y)) { o = SYSTEM; return; }
    if (keyboard::covers(e.x, e.y)) { o = KEYS; keyboard::touch(e); return; }
    bool pull = !failed && current->fullscreen && !isHome() && e.y < 24;
    o = failed || pull || (barShown() && e.y < BAR) ? SYSTEM : APP;
    if (o == SYSTEM) {
      int b = buttonAt(e.x, e.y);
      if (b) { pressedButton = b; pressedFinger = e.finger; }
      else if (pull) pulledFrom = e.finger;
    }
  }
  if (o == KEYS) { keyboard::touch(e); if (e.kind == Event::TOUCH_UP) o = NOBODY; return; }
  if (o == SYSTEM) {
    if (pulledFrom == e.finger && e.y > 60) { barUntil = hw::millis() + 4000; pulledFrom = -1; }
    if (e.kind == Event::TOUCH_UP) {
      if (pressedFinger == e.finger) {
        if (buttonAt(e.x, e.y) == pressedButton) { if (pressedButton == 1) home(); else if (pressedButton == 2) next = current; else if (pressedButton == 4) edit(); else open("claude", current->id); }
        pressedButton = 0; pressedFinger = -1;
      }
      if (pulledFrom == e.finger) pulledFrom = -1;
    }
  } else if (o == APP && !failed && !host::input(e, appTop())) fail();
  if (e.kind == Event::TOUCH_UP) o = NOBODY;
}

static void switchApp() {
  App *a = next, *from = current;
  next = nullptr; closingSince = 0;
  host::close(); keyboard::reset();
  hw::setActivity(a->name);
  if (isHomeApp(a) && homeBroken) { strcpy(argument, "!flat"); hasArgument = true; }
  else if (isHomeApp(a) && !hasArgument && from && from != a) { snprintf(argument, sizeof argument, "%s", from->id); hasArgument = true; }
  curtain = isHomeApp(a) && from ? from->color : a->color;
  openingSince = from && from != a && !hurry ? now() : 0;
  current = a; failed = false; barUntil = 0; pressedButton = 0; pressedFinger = pulledFrom = -1;
  for (auto &o : owner) o = NOBODY;   // fingers still down belong to the old app
  if (!host::open(a, hw::W, hw::H - appTop(), hasArgument ? argument : nullptr)) { fail(); openingSince = 0; }
  if (openingSince) openingSince = now();   // starting the app does not count
}

static void drawBar() {
  gfx::area(0, 0, hw::W, BAR);
  gfx::clear(INK);
  const gfx::Color button = pressedButton == 1 ? BLUE : rgb(52, 60, 92);   // the way home looks like something to press
  gfx::rect(8, 6, 130, BAR - 12, button, 13); gfx::house(34, 26, 26, PAPER, button); gfx::text("Home", 58, 10, PAPER, gfx::NORMAL);
  const int icon = 34, width = gfx::textWidth(current->name, strlen(current->name), gfx::NORMAL), x = (hw::W - width - icon - 12) / 2;
  if (!failed) icons::draw(*current, x, (BAR - icon) / 2, icon);   // the error screen must work without the 3D renderer
  gfx::text(current->name, x + icon + 12, 10, PAPER, gfx::NORMAL);
  if (!failed && hasClaude()) {   // a speech bubble with a little star in it
    const float cx = CLAUDE_X + 24, cy = 24; if (pressedButton == 3) gfx::rect(CLAUDE_X - 6, 5, 60, BAR - 10, PRESSED, 12);
    const gfx::Color coral = rgb(217, 119, 87); gfx::rect(cx - 17, cy - 14, 34, 27, coral, 9); gfx::line(cx - 8, cy + 10, cx - 11, cy + 18, 6, coral);
    for (int i = 0; i < 3; i++) { const float a = i * 1.0472f, x = cosf(a) * 7.5f, y = sinf(a) * 7.5f; gfx::line(cx - x, cy - 1 - y, cx + x, cy - 1 + y, 2.6f, PAPER); }
  }
  if (net::state() != net::OFF || net::cable()) {   // the Wi-Fi: three bars, as many of them bright as it is strong
    const int s = net::cable() ? 3 : net::state() != net::ONLINE ? 0 : net::strength() > -62 ? 3 : net::strength() > -74 ? 2 : 1;
    for (int i = 0; i < 3; i++) gfx::rect(662 + i * 9, 32 - i * 7, 6, 8 + i * 7, i < s ? PAPER : PRESSED, 2);
  }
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
  const int width = canEdit() ? 230 : 350;
  auto button = [width](float x, const char *label, int id) {
    gfx::rect(x, hw::H - 88, width, 64, pressedButton == id ? PRESSED : BLUE, 14);
    gfx::text(label, x + (width - gfx::textWidth(label, strlen(label), gfx::NORMAL)) / 2, hw::H - 72, PAPER, gfx::NORMAL);
  };
  if (canEdit()) { button(30, "Home", 1); button(285, "Start again", 2); button(540, "Edit", 4); } else { button(40, "Home", 1); button(410, "Start again", 2); }
}

// ---- Resting ----
// A picture that stands still for hours can leave a shadow on a screen, and the light behind it wears out
static const uint32_t REST_AFTER = 3 * 60 * 1000;
static uint32_t lastUse = 0;
void stayAwake() { lastUse = hw::millis(); }
void rest() { lastUse = hw::millis() - REST_AFTER; }
static bool longAgo() { return hw::millis() - lastUse >= REST_AFTER; }
static bool touched() {   // reads the fingers. A real one always brings the light back
  if (!events::pollTouch()) return false;
  stayAwake();
  if (hw::lightOn()) return false;
  hw::setLight(true);
  return true;
}
static void sleepUntilTouched() {
  const bool light = hw::lightOn();   // it may have been off already
  for (int i = 0; i < 2; i++) { gfx::area(0, 0, hw::W, hw::H); gfx::clear(0); hw::show(); }   // both pictures, and a dark pixel rests best
  hw::setLight(false);
  Event e; bool woken = false;
  for (;;) {
    hw::alive(); hw::sleep(20); dev::poll(); web::step();
    if (alerts::step(0.02f)) { stayAwake(); if (light) hw::setLight(true); return; }   // a timer, or a message from the PC
    if (woken || !longAgo()) break;   // a command over USB also wakes, but leaves the light as it was
    events::pollTouch();
    while (events::pop(e)) if (e.kind == Event::TOUCH_DOWN || e.kind == Event::KEY_DOWN) { woken = true; if (e.kind == Event::TOUCH_DOWN) owner[e.finger] = SYSTEM; }   // this touch only wakes, it presses nothing
  }
  stayAwake();
  if (woken || light) hw::setLight(true);
}

static uint32_t last;
static float smooth(float old, float now) { return old + (now - old) * 0.1f; }

// The screen can only show 50.9, 25.5 or 17 pictures a second. A scene that is just too heavy would keep
// jumping between two of them. So go slower after a few late pictures, and faster only when there is clear room.
static void keepPace(uint32_t workUs) {
  static int pace = 1, late = 0, early = 0;
  const float room = hw::REFRESH_US * pace, faster = hw::REFRESH_US * (pace - 1);
  if (workUs > room * 0.985f) { early = 0; if (++late >= 3 && pace < 4) { pace++; late = 0; } }
  else if (pace > 1 && workUs < faster * 0.95f) { late = 0; early += workUs < faster * 0.85f ? 9 : 1; if (early >= 25) { pace--; early = 0; } }   // with plenty of room at once, for example when a swipe begins
  else { early = 0; if (late > 0) late--; }
  hw::setPace(pace);
}

static void picture() {
  hw::alive();
  if (longAgo() && !next) { sleepUntilTouched(); last = hw::micros(); }
  web::step();
  if (fresh[0] && !next) { host::close(); keyboard::reset(); current = nullptr; failed = false; openingSince = closingSince = 0; apps::begin(); next = apps::find(fresh); if (!next) next = apps::find("home"); fresh[0] = 0; }
  if (next) {
    bool animate = !hurry && current && current != next && !failed && host::running() && !isHome();
    if (animate && !closingSince) closingSince = now();
    if (!animate || hw::millis() - closingSince >= CLOSING) { switchApp(); last = hw::micros(); }
  }
  uint32_t t0 = hw::micros();
  float dt = (t0 - last) * 1e-6f; last = t0;
  if (dt > 0.005f) {   // right after opening an app dt means nothing
    host::frame.fps = smooth(host::frame.fps, 1 / dt);
    float refreshes = dt * 1e6f / hw::REFRESH_US, whole = roundf(refreshes);
    if (whole >= 1 && fabsf(refreshes - whole) < 0.15f) dt = whole * hw::REFRESH_US * 1e-6f;   // pictures appear at exact refreshes, so motion should too
  }
  const bool lit = touched();
  dev::poll();
  for (Event e; events::pop(e);) {
    stayAwake();
    if (lit && e.kind == Event::TOUCH_DOWN) { owner[e.finger] = SYSTEM; continue; }   // it only switched the light on
    if (!next) handle(e);   // nothing can be pressed while an app closes
  }
  keyboard::step(dt > 0.1f ? 0.1f : dt); if (alerts::step(dt > 0.1f ? 0.1f : dt)) stayAwake();
  uint32_t t1 = hw::micros();
  if (next && (!closingSince || !host::running())) return;
  if (!failed && !host::update(dt > 0.1f ? 0.1f : dt)) fail();
  uint32_t t2 = hw::micros();
  if (!failed) { gfx::area(0, appTop(), hw::W, hw::H - appTop() - keyboard::ready()); if (!host::draw()) fail(); }
  if (failed) { keyboard::spoil(); drawError(); }
  if (barShown()) drawBar();
  if (!failed) keyboard::draw();
  alerts::draw();
  if (closingSince || openingSince) {
    float t = closingSince ? 1 - (hw::millis() - closingSince) / (float)CLOSING : (hw::millis() - openingSince) / (float)OPENING;
    if (openingSince && (t >= 1 || failed)) openingSince = 0;
    else { keyboard::spoil(); gfx::area(0, 0, hw::W, hw::H); gfx::around(hw::W / 2, hw::H / 2, (t < 0 ? 0 : t * t) * 470, closingSince ? current->color : curtain); }
  }
  uint32_t t3 = hw::micros();
  uint32_t waited = hw::waited();
  keepPace(t3 - t0 - waited); engine_api::pictureTook(t3 - t0 - waited);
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
  for (;;) {
    hw::alive(); dev::poll(); hw::sleep(20);
    if (events::pollTouch()) { stayAwake(); hw::setLight(true); } else if (longAgo() && hw::lightOn()) hw::setLight(false);
  }
}

void run() {
  if (!hw::touchWorks()) log("The touch chip does not answer");
  if (hw::secondCoreStarts()) log("Warning: the second processor runs by itself. Use the command 'm4 off' once");
  storage::begin();
  zone::begin(); alerts::begin(); system_api::begin();
  files::begin();
  if (files::problem()) log("%s", files::problem());
  apps::begin();
  host::begin();
  web::begin();
  size_t n; const char *first = (const char *)storage::load("!shell", "open", n);   // the restart was only to become a keyboard
  if (first && apps::find(first)) { char id[16]; snprintf(id, sizeof id, "%s", first); storage::save("!shell", "open", nullptr, 0); open(id); } else home();
  if (hw::lastCrash()) {   // tell what happened before going on
    current = next; next = nullptr; failed = true;
    snprintf(title, sizeof title, "Aordos restarted");
    snprintf(message, sizeof message, "Something went wrong and the GIGA had to restart.\n%s", hw::lastCrash());
    homeBroken = !strncmp(hw::lastCrash(), "Home:", 5);
    log("restarted after a crash in %s", hw::lastCrash());
  }
  for (;;) picture();
}

}
