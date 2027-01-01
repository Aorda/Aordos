#include "apps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "../engine/place/place.h"
#include "icons.h"
#include "apps_data.h"   // made from firmware/aordos/apps and games by tools/aordos.ps1

namespace apps {

static const int MAX = 96;
static App list[MAX];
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
static void readHeader(App &a) {
  snprintf(a.name, sizeof a.name, "%s", a.id); a.by[0] = 0;
  a.color = gfx::rgb(120, 120, 130); a.hidden = a.fullscreen = false;
  a.game = engine::place::isPlace((const uint8_t *)a.source, a.size);   // a place file without anything else
  static ModelPart found[MAX_PARTS]; int n = 0;
  for (const char *s = a.source, *end = s + a.size; s < end && s[0] == '-' && s + 1 < end && s[1] == '-';) {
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

static App *add(const char *id, const char *source, size_t size) {
  App *a = find(id);
  if (!a) { if (n == MAX) return nullptr; a = &list[n++]; memset(a, 0, sizeof *a); }
  icons::forget(*a); hw::slowFree(a->parts); a->parts = nullptr;
  if (hw::isSlow(a->source)) hw::slowFree((void *)a->source);
  snprintf(a->id, sizeof a->id, "%s", id);
  a->source = source; a->size = size; a->place = nullptr; a->placeSize = 0;
  readHeader(*a);
  return a;
}

void begin() { for (auto &b : BUILT_IN) if (App *a = add(b.id, b.source, b.size)) { a->place = b.place; a->placeSize = b.placeSize; } }
int count() { return n; }
App *at(int i) { return &list[i]; }
App *find(const char *id) {
  for (int i = 0; i < n; i++) if (!strcmp(list[i].id, id)) return &list[i];
  return nullptr;
}
App *install(const char *id, char *source, size_t size) { return add(id, source, size); }

}
