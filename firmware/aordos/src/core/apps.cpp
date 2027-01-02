#include "apps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "../engine/place/place.h"
#include "files.h"
#include "icons.h"
#include "shell.h"
#include "apps_data.h"   // home and system, made from firmware/aordos/apps by tools/aordos.ps1

namespace apps {

static const int MAX = 96;
static App *list = nullptr;
static int n = 0;

// An app describes itself in comments at the top of its file:
//   --@name Pong        --@color F28C28        --@fullscreen        --@hidden
//   --@part Block 0,2,0 4,4,4 #E8622C 0,45,0 glow      one part of its model: shape, position, size, colour, and if
//                                                       needed how it is turned, and "glow" or how solid it is (0 to 1)
//   --@photo okan 0,5,1 3 0,0,0                          a picture as part of the model: name, position, height, turn
static const int MAX_PARTS = 60;
static bool readPhoto(const char *line, ModelPart &p) {
  p = {}; p.solid = 1;
  return sscanf(line, "%15s %f,%f,%f %f %f,%f,%f", p.photo, &p.position.x, &p.position.y, &p.position.z, &p.size.y, &p.turn.x, &p.turn.y, &p.turn.z) >= 5;
}
static bool readPart(const char *line, ModelPart &p) {
  static const char *const NAMES[] = { "Block", "Ball", "Cylinder", "Wedge", "CornerWedge" };
  char name[16], look[8] = ""; unsigned long c; p = {}; p.solid = 1;
  int n = sscanf(line, "%15s %f,%f,%f %f,%f,%f #%lx %f,%f,%f %7s", name, &p.position.x, &p.position.y, &p.position.z, &p.size.x, &p.size.y, &p.size.z, &c, &p.turn.x, &p.turn.y, &p.turn.z, look);
  if (n < 8) return false;
  p.color = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
  if (!strcmp(look, "glow")) p.glows = true; else if (look[0]) p.solid = strtof(look, nullptr);
  for (int i = 0; i < 5; i++) if (!strcmp(name, NAMES[i])) { p.shape = (engine::Shape)i; return true; }
  return false;
}
static void readHeader(App &a, const char *text, size_t size) {
  snprintf(a.name, sizeof a.name, "%s", a.id);
  a.color = gfx::rgb(120, 120, 130); a.hidden = a.fullscreen = false;
  a.game = a.hasLevel || engine::place::isPlace((const uint8_t *)text, size);   // a place file without anything else
  static ModelPart found[MAX_PARTS]; int n = 0;
  for (const char *s = text, *end = s + size; s < end && s[0] == '-' && s + 1 < end && s[1] == '-';) {
    const char *e = (const char *)memchr(s, '\n', end - s);
    if (!e) e = end;
    char line[112]; int len = e - s;
    if (len > 111) len = 111;
    memcpy(line, s, len); line[len] = 0;
    while (len && (line[len - 1] == '\r' || line[len - 1] == ' ')) line[--len] = 0;
    if (!strncmp(line, "--@name ", 8)) snprintf(a.name, sizeof a.name, "%s", line + 8);
    else if (!strncmp(line, "--@by ", 6)) snprintf(a.by, sizeof a.by, "%s", line + 6);
    else if (!strncmp(line, "--@color ", 9)) { long c = strtol(line + 9 + (line[9] == '#'), nullptr, 16); a.color = gfx::rgb(c >> 16 & 255, c >> 8 & 255, c & 255); }
    else if (!strcmp(line, "--@fullscreen")) a.fullscreen = true;
    else if (!strcmp(line, "--@hidden")) a.hidden = true;
    else if (!strcmp(line, "--@game")) a.game = true;
    else if (!strncmp(line, "--@part ", 8) && n < MAX_PARTS && readPart(line + 8, found[n])) n++;
    else if (!strncmp(line, "--@photo ", 9) && n < MAX_PARTS && readPhoto(line + 9, found[n])) n++;
    s = e + 1;
  }
  if (!n) {   // no model: a crate in the colour of the app
    int c = a.color; engine::Rgb own = { (uint8_t)((c >> 11) * 255 / 31), (uint8_t)((c >> 5 & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31) }, wood = { 196, 150, 96 };
    found[n++] = { engine::BOX, false, 1, { 0, 2.4f, 0 }, { 4.6f, 4.4f, 4.6f }, {}, own };
    for (int y = 0; y < 2; y++) for (int s = 0; s < 4; s++) found[n++] = { engine::BOX, false, 1, { s < 2 ? s * 4.6f - 2.3f : 0, y * 4.2f + 0.3f, s < 2 ? 0 : s * 4.6f - 11.5f }, { s < 2 ? 0.6f : 5.2f, 0.6f, s < 2 ? 5.2f : 0.6f }, {}, wood };
  }
  a.parts = (ModelPart *)hw::slowAlloc(n * sizeof(ModelPart)); a.partCount = a.parts ? n : 0;
  if (a.parts) memcpy(a.parts, found, n * sizeof(ModelPart));
}

static App *make(const char *id, App::From from) {   // a new one, or an old one made empty
  App *a = find(id);
  if (!a) { if (n == MAX) return nullptr; a = &list[n++]; memset(a, 0, sizeof *a); }
  icons::forget(*a); hw::slowFree(a->parts);
  if (a->from == App::PUSHED) hw::slowFree((void *)a->source);
  memset(a, 0, sizeof *a);
  snprintf(a->id, sizeof a->id, "%s", id); a->from = from;
  return a;
}

// ---- Apps on the chip: NAME.luau, and NAME.rbxl for a level. Each can also stand alone ----
static const char *folder(App::From from) { return from == App::MINE ? "mine" : "system"; }
static void addFolder(App::From from) {
  files::Item items[300]; char top[8192];   // more than 60 parts need
  const int count = files::list(folder(from), items, 300);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < count; i++) {   // first the texts, then the levels
    char id[40], name[files::LONGEST]; strcpy(id, items[i].name);
    char *dot = strrchr(id, '.');
    if (items[i].isFolder || !dot || strcmp(dot, pass ? ".rbxl" : ".luau")) continue;
    *dot = 0;
    App *old = find(id);
    if (old && (old->from == App::PROGRAM || old->from == App::PUSHED)) { if (old->from == App::PROGRAM) shell::log("%s/%s is left out: this name belongs to Aordos", folder(from), items[i].name); continue; }
    if (strlen(id) >= sizeof list->id) { shell::log("%s/%s is left out: the name may have up to 15 characters", folder(from), items[i].name); continue; }
    if (pass && old && old->from == from && old->hasText) { old->hasLevel = old->game = true; continue; }
    App *a = make(id, from);
    if (!a) { shell::log("too many apps"); return; }
    a->hasText = !pass; a->hasLevel = pass;
    snprintf(name, sizeof name, "%s/%s", folder(from), items[i].name);
    readHeader(*a, top, pass ? 0 : files::readStart(name, top, sizeof top));
  }
}
bool load(const App &a, Content &c, char *error, int errorSize) {
  c.source = a.source ? a.source : ""; c.size = a.size; c.level[0] = 0; c.loaded = nullptr;
  if (a.source) return true;
  static_assert(sizeof c.level >= files::LONGEST, "");
  c.size = 0; if (a.hasLevel) snprintf(c.level, sizeof c.level, "%s/%s.rbxl", folder(a.from), a.id);
  if (!a.hasText) return true;
  char name[files::LONGEST]; snprintf(name, sizeof name, "%s/%s.luau", folder(a.from), a.id);
  if (!(c.loaded = files::load(name, c.size))) { unreadable(a, error, errorSize); return false; }
  c.source = c.loaded;
  return true;
}
void unreadable(const App &a, char *error, int errorSize) { snprintf(error, errorSize, "%s could not be read from the chip: %s.%s", a.name, files::why(), a.from == App::MINE ? "" : "\nIf this stays, connect Aordos to the PC and run: aordos.ps1 sync"); }
void giveBack(Content &c) { hw::slowFree(c.loaded); c.loaded = nullptr; }

// ---- The list ----
static bool isOld = false;
void begin() {
  int kept = 0; isOld = false;
  if (!list) { list = (App *)hw::slowAlloc(MAX * sizeof(App)); memset(list, 0, MAX * sizeof(App)); }
  for (int i = 0; i < n; i++) {   // only the pushed ones stay
    const bool pushed = list[i].from == App::PUSHED;
    if (pushed && !list[i].outdated) { if (kept != i) list[kept] = list[i]; kept++; }
    else { icons::forget(list[i]); hw::slowFree(list[i].parts); if (pushed) hw::slowFree((void *)list[i].source); }
  }
  n = kept;
  for (auto &b : BUILT_IN) { App *old = find(b.id); if (old && old->from == App::PUSHED) continue; if (App *a = make(b.id, App::PROGRAM)) { a->source = b.source; a->size = b.size; readHeader(*a, b.source, b.size); } }
  addFolder(App::SYSTEM); addFolder(App::MINE);
  qsort(list, n, sizeof *list, [](const void *a, const void *b) { return strcmp(((const App *)a)->id, ((const App *)b)->id); });
}
void change() { isOld = true; }
bool changed() { return isOld; }
bool trusted(const App &a) { return a.from != App::MINE; }
int count() { return n; }
App *at(int i) { return &list[i]; }
App *find(const char *id) {
  for (int i = 0; i < n; i++) if (!strcmp(list[i].id, id)) return &list[i];
  return nullptr;
}
App *install(const char *id, char *source, size_t size) {
  App *a = make(id, App::PUSHED);
  if (a) { a->source = source; a->size = size; readHeader(*a, source, size); }
  return a;
}
void stored(const char *file) {
  const char *s = strchr(file, '/'), *dot = strrchr(file, '.');
  if (!s || !dot || dot < s) return;
  char id[files::LONGEST]; snprintf(id, sizeof id, "%.*s", (int)(dot - s - 1), s + 1);
  App *a = find(id);
  if (a && a->from == App::PUSHED) a->outdated = true;
}

}
