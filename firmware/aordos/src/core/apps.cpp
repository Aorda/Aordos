#include "apps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "apps_data.h"   // made from firmware/aordos/apps and games by tools/aordos.ps1

namespace apps {

static const int MAX = 32;
static App list[MAX];
static int n = 0;

// An app describes itself in comments at the top of its file:
//   --@name Pong        --@color F28C28        --@fullscreen        --@hidden
//   --@|..####......    twelve of these lines draw the icon
static void readHeader(App &a) {
  snprintf(a.name, sizeof a.name, "%s", a.id);
  a.color = gfx::rgb(120, 120, 130); a.hidden = a.fullscreen = a.game = false;
  memset(a.icon, 0, sizeof a.icon);
  int row = 0;
  for (const char *s = a.source, *end = s + a.size; s < end && s[0] == '-' && s + 1 < end && s[1] == '-';) {
    const char *e = (const char *)memchr(s, '\n', end - s);
    if (!e) e = end;
    char line[64]; int len = e - s;
    if (len > 63) len = 63;
    memcpy(line, s, len); line[len] = 0;
    while (len && (line[len - 1] == '\r' || line[len - 1] == ' ')) line[--len] = 0;
    if (!strncmp(line, "--@name ", 8)) snprintf(a.name, sizeof a.name, "%s", line + 8);
    else if (!strncmp(line, "--@color ", 9)) { long c = strtol(line + 9 + (line[9] == '#'), nullptr, 16); a.color = gfx::rgb(c >> 16 & 255, c >> 8 & 255, c & 255); }
    else if (!strcmp(line, "--@fullscreen")) a.fullscreen = true;
    else if (!strcmp(line, "--@hidden")) a.hidden = true;
    else if (!strcmp(line, "--@game")) a.game = true;
    else if (!strncmp(line, "--@|", 4) && row < gfx::ICON) { for (int i = 0; i < gfx::ICON && line[4 + i]; i++) if (line[4 + i] == '#') a.icon[row] |= 1 << (gfx::ICON - 1 - i); row++; }
    s = e + 1;
  }
}

static App *add(const char *id, const char *source, size_t size) {
  App *a = find(id);
  if (!a) { if (n == MAX) return nullptr; a = &list[n++]; a->source = nullptr; }
  if (hw::isSlow(a->source)) hw::slowFree((void *)a->source);
  snprintf(a->id, sizeof a->id, "%s", id);
  a->source = source; a->size = size;
  readHeader(*a);
  return a;
}

void begin() { for (auto &b : BUILT_IN) add(b.id, b.source, b.size); }
int count() { return n; }
App *at(int i) { return &list[i]; }
App *find(const char *id) {
  for (int i = 0; i < n; i++) if (!strcmp(list[i].id, id)) return &list[i];
  return nullptr;
}
App *install(const char *id, char *source, size_t size) { return add(id, source, size); }

}
