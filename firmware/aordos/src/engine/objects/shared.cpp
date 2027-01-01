#include "shared.h"
#include <string.h>
#include "../../core/shell.h"

namespace engine {

static Table<SharedText, 1024> texts;

bool openTables() { return texts.open(); }
void closeTables() {
  if (texts.count) shell::log("the engine left %d texts behind", texts.count);
  texts.close();
}

// ---- Texts ----
static size_t sizeFor(int length) { return offsetof(SharedText, chars) + length + 1; }
bool Text::set(const char *s, int n) {
  SharedText *const old = shared, *t = nullptr;
  if (n) {
    uint32_t h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
    t = texts.find(h, [&](const SharedText &x) { return x.length == n && !memcmp(x.chars, s, n); });
    if (!t) { t = (SharedText *)take(sizeFor(n)); if (!t) return false; t->length = n; memcpy(t->chars, s, n); texts.add(t, h); }
    t->users++;
  }
  shared = t;
  if (old && !--old->users) { texts.remove(old); giveBack(old, sizeFor(old->length)); }
  return true;
}

}
