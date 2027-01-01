#include "shared.h"
#include <string.h>
#include "../../core/shell.h"

namespace engine {

static Table<SharedText, 1024> texts; static Table<Look, 1024> looks; static Table<Turn, 256> turns;
static Turn *spare = nullptr;   // for a part that is taken out of the world while the memory is full: that has to work

bool openTables() { spare = (Turn *)take(sizeof(Turn)); return spare && texts.open() && looks.open() && turns.open(); }
void closeTables() {
  if (texts.count || looks.count || turns.count) shell::log("the engine left %d texts, %d looks and %d turns behind", texts.count, looks.count, turns.count);
  texts.close(); looks.close(); turns.close(); giveBack(spare, sizeof(Turn)); spare = nullptr;
}

// ---- Looks and turns ----
const Look PLAIN_LOOK; const Turn PLAIN_TURN = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 }, 0, 0, nullptr };

static void give(Look *l) { giveBack(l, sizeof *l); }
static void give(Turn *t) { if (spare) giveBack(t, sizeof *t); else spare = t; }
static Look *fresh(Look *) { return (Look *)take(sizeof(Look)); }
static Turn *fresh(Turn *) { Turn *t = (Turn *)take(sizeof(Turn)); if (!t) { t = spare; spare = nullptr; } else if (!spare) spare = (Turn *)take(sizeof(Turn)); return t; }

template <class T, int N> static void leave(Table<T, N> &table, const T &plain, const T *x) { if (x == &plain) return; T *t = const_cast<T *>(x); if (!--t->users) { table.remove(t); give(t); } }
template <class T, int N> static bool change(Table<T, N> &table, const T &plain, const T *&mine, const void *wanted) {
  const size_t SIZE = offsetof(T, hash); T *now = nullptr;
  if (!memcmp(wanted, mine, SIZE)) return true;
  if (memcmp(wanted, &plain, SIZE)) {
    uint32_t h = 2166136261u; for (size_t i = 0; i < SIZE; i += 4) { uint32_t w; memcpy(&w, (const char *)wanted + i, 4); h = (h ^ w) * 16777619u; h ^= h >> 15; }
    now = table.find(h, [&](const T &x) { return !memcmp(&x, wanted, SIZE); });
    if (!now && mine != &plain && mine->users == 1) { now = const_cast<T *>(mine); table.remove(now); memcpy((void *)now, wanted, SIZE); table.add(now, h); return true; }
    if (!now) { now = fresh((T *)nullptr); if (!now) return false; memcpy((void *)now, wanted, SIZE); now->users = 0; table.add(now, h); }
    now->users++;
  }
  leave(table, plain, mine); mine = now ? now : &plain;
  return true;
}
bool become(const Look *&mine, const Look &wanted) { return change(looks, PLAIN_LOOK, mine, &wanted); }
bool become(const Turn *&mine, const float *wanted) { return change(turns, PLAIN_TURN, mine, wanted); }
void share(const Look *&mine, const Look *other) { if (other != &PLAIN_LOOK) const_cast<Look *>(other)->users++; letGo(mine); mine = other; }
void letGo(const Look *l) { leave(looks, PLAIN_LOOK, l); }
void letGo(const Turn *t) { leave(turns, PLAIN_TURN, t); }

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
