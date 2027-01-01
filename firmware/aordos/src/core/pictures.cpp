#include "pictures.h"
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "files.h"
#include "jpeg.h"

namespace pictures {
using engine::Photo;

struct Entry { char name[24]; Photo *photo; Entry *next; };
static Entry *first = nullptr;

struct Jpeg { uint8_t *data = nullptr; size_t size = 0; ~Jpeg() { hw::slowFree(data); } };
static bool read(const char *name, const char *ending, Jpeg &j) {
  char path[files::LONGEST]; snprintf(path, sizeof path, "system/pictures/%.30s%s.jpg", name, ending);
  return (j.data = (uint8_t *)files::load(path, j.size));
}

static void drop(Photo *p) { while (p) { Photo *next = p->smaller; hw::slowFree(p->color); hw::slowFree(p->solid); hw::slowFree(p); p = next; } }
static Photo *make(int w, int h, bool masked) {
  Photo *p = (Photo *)hw::slowAlloc(sizeof(Photo));
  if (!p) return nullptr;
  *p = { w, h, (uint16_t *)hw::slowAlloc(w * h * 2), masked ? (uint8_t *)hw::slowAlloc(w * h) : nullptr, nullptr };
  if (!p->color || (masked && !p->solid)) { drop(p); return nullptr; }
  return p;
}
// Half as large, by averaging four pixels. Colours count by how solid they are
static Photo *half(const Photo &p) {
  Photo *s = make(p.w / 2, p.h / 2, p.solid);
  if (!s) return nullptr;
  for (int x = 0; x < s->w; x++) for (int y = 0; y < s->h; y++) {
    int r = 0, g = 0, b = 0, a = 0;
    for (int k = 0; k < 4; k++) { int i = (x * 2 + (k & 1)) * p.h + y * 2 + (k >> 1), v = p.solid ? p.solid[i] : 255; uint16_t c = p.color[i]; r += (c >> 11) * v; g += (c >> 5 & 63) * v; b += (c & 31) * v; a += v; }
    int i = x * s->h + y;
    s->color[i] = a ? r / a << 11 | g / a << 5 | b / a : 0; if (s->solid) s->solid[i] = a / 4;
  }
  return s;
}

const Photo *get(const char *name, const char **problem) {
  const char *none; if (!problem) problem = &none;
  for (Entry *e = first; e; e = e->next) if (!strcmp(e->name, name)) return e->photo;
  Jpeg file, mask; int w, h, w2, h2;
  if (!read(name, "", file)) { *problem = files::why(); return nullptr; }
  if (!read(name, "-mask", mask) && strcmp(files::why(), "there is no such file")) { *problem = files::why(); return nullptr; }
  if (!jpeg::size(file.data, file.size, w, h)) { *problem = "it is not a JPEG picture that Aordos can read"; return nullptr; }
  if (mask.data && (!jpeg::size(mask.data, mask.size, w2, h2) || w2 != w || h2 != h)) { *problem = "its mask has another size"; return nullptr; }
  Photo *p = make(w, h, mask.data); Entry *e = (Entry *)hw::slowAlloc(sizeof(Entry));
  if (!p || !e) { drop(p); hw::slowFree(e); *problem = "there is not enough memory for it"; return nullptr; }
  *problem = jpeg::read(file.data, file.size, p->color, nullptr);
  if (!*problem && mask.data) *problem = jpeg::read(mask.data, mask.size, nullptr, p->solid);
  if (*problem) { drop(p); hw::slowFree(e); return nullptr; }
  for (Photo *q = p; q && q->w >= 32 && q->h >= 32; q = q->smaller) q->smaller = half(*q);
  snprintf(e->name, sizeof e->name, "%s", name); e->photo = p; e->next = first; first = e;
  return p;
}
void forget() { while (first) { Entry *e = first; first = e->next; drop(e->photo); hw::slowFree(e); } }

}
