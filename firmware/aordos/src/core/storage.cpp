#include "storage.h"
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"

namespace storage {

// The last 256 KB of the program memory are two blocks. One of them is a list that only grows: every change is added at
// its end, and the last entry for a name counts. When it is full, the other block gets everything that still counts,
// and only then the old one is erased. So whenever the power fails, at most the entry that was being written is lost.
// Everything lies at multiples of 32 bytes, because the chip writes 32 at once and each place only once.
static const size_t STEP = 32, SIZE = hw::STORE_SIZE;
struct Head { char magic[8]; uint32_t round, check, spare[4]; };                       // round: the block with the higher one is newer
struct Record { uint16_t mark; uint8_t nameLength, spare; uint16_t length, check; };   // then the name, then the value
static const char MAGIC[8] = { 'A', 'o', 'r', 'd', 'o', 's', ' ', '1' };
static const uint16_t MARK = 0x5AA5;

struct Entry { char name[42]; uint16_t length; uint8_t *value; };
static const int MAX = 100;
static Entry *entries = nullptr; static int count = 0;
static int block = -1; static size_t end = 0; static uint32_t round3 = 0;
static char text[90] = "not started";

static uint16_t sum(const uint8_t *p, size_t n, uint16_t c = 0xFFFF) { while (n--) { c ^= *p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }

static Entry *find(const char *name) { for (int i = 0; i < count; i++) if (!strcmp(entries[i].name, name)) return &entries[i]; return nullptr; }
static bool keep(const char *name, const uint8_t *value, size_t length) {   // in memory
  Entry *e = find(name);
  if (!length) { if (e) { hw::slowFree(e->value); *e = entries[--count]; } return true; }
  uint8_t *copy = (uint8_t *)hw::slowAlloc(length);
  if (!copy || (!e && count == MAX)) { hw::slowFree(copy); return false; }
  if (!e) { e = &entries[count++]; memset(e, 0, sizeof *e); snprintf(e->name, sizeof e->name, "%s", name); }
  hw::slowFree(e->value); memcpy(copy, value, length); e->value = copy; e->length = length;
  return true;
}
static bool readHead(int b, Head &h) { return hw::storeRead(b, 0, &h, sizeof h) && !memcmp(h.magic, MAGIC, 8) && h.check == ~h.round; }
static bool isEmpty(int b) {
  uint32_t part[64];
  for (size_t i = 0; i < SIZE; i += sizeof part) { if (!hw::storeRead(b, i, part, sizeof part)) return false; for (uint32_t v : part) if (v != 0xFFFFFFFF) return false; }
  return true;
}
static bool startBlock(int b, uint32_t round) { Head h = {}; memcpy(h.magic, MAGIC, 8); h.round = round; h.check = ~round; return hw::storeWrite(b, 0, &h, sizeof h); }

alignas(4) static uint8_t buffer[STEP * 34];
static bool add(int b, size_t &at, const char *name, const void *value, size_t length) {
  Record r = { MARK, (uint8_t)strlen(name), 0, (uint16_t)length, 0 };
  size_t all = (sizeof r + r.nameLength + length + STEP - 1) & ~(STEP - 1);
  if (at + all > SIZE) return false;
  memset(buffer, 0, all); memcpy(buffer + sizeof r, name, r.nameLength); if (length) memcpy(buffer + sizeof r + r.nameLength, value, length);
  r.check = sum(buffer + sizeof r, r.nameLength + length); memcpy(buffer, &r, sizeof r);
  bool ok = hw::storeWrite(b, at, buffer, all);
  at += all;
  return ok;
}

// Moves what still counts into the other block
static bool tidy() {
  int other = block < 0 ? 0 : 1 - block; size_t at = STEP;
  if (!isEmpty(other) && !hw::storeErase(other)) return false;
  for (int i = 0; i < count; i++) if (!add(other, at, entries[i].name, entries[i].value, entries[i].length)) return false;
  if (!startBlock(other, round3 + 1)) return false;   // last, so a half finished block never counts
  int old = block; block = other; end = at; round3++;
  if (old >= 0) hw::storeErase(old);
  return true;
}

void begin() {
  if (entries) return;
  entries = (Entry *)hw::slowAlloc(MAX * sizeof(Entry));
  if (!entries) return;
  Head a, b; bool hasA = readHead(0, a), hasB = readHead(1, b);
  if (!hasA && !hasB) {
    // Never erase something that is not ours without being asked
    if (!isEmpty(0) || !isEmpty(1)) { snprintf(text, sizeof text, "the storage area holds something unknown; 'store clear' makes room"); return; }
    if (!startBlock(0, 1)) { snprintf(text, sizeof text, "the storage area cannot be written"); return; }
    block = 0; round3 = 1; end = STEP;
  } else { block = hasA && hasB ? (int32_t)(b.round - a.round) > 0 : hasB; round3 = block ? b.round : a.round; end = STEP; }
  while (end + STEP <= SIZE) {
    Record r;
    if (!hw::storeRead(block, end, &r, sizeof r)) { end += STEP; continue; }   // cut off while it was written
    if (r.mark == 0xFFFF && r.nameLength == 0xFF) break;
    size_t body = r.nameLength + r.length, all = (sizeof r + body + STEP - 1) & ~(STEP - 1);
    if (r.mark != MARK || !r.nameLength || r.nameLength > 41 || r.length > LONGEST || end + all > SIZE) { end += STEP; continue; }
    if (hw::storeRead(block, end + sizeof r, buffer, body) && sum(buffer, body) == r.check) { char name[42]; memcpy(name, buffer, r.nameLength); name[r.nameLength] = 0; keep(name, buffer + r.nameLength, r.length); }
    end += all;
  }
}

static bool fullName(char *out, const char *app, const char *name) { int n = snprintf(out, 42, "%s/%s", app, name); return n > 0 && n < 42; }
const uint8_t *load(const char *app, const char *name, size_t &length) {
  char full[42]; Entry *e = entries && fullName(full, app, name) ? find(full) : nullptr;
  length = e ? e->length : 0;
  return e ? e->value : nullptr;
}
bool save(const char *app, const char *name, const void *value, size_t length) {
  char full[42];
  if (block < 0 || length > LONGEST || !fullName(full, app, name)) return false;
  Entry *e = find(full);
  if (e ? e->length == length && !memcmp(e->value, value, length) : !length) return true;   // nothing new, so nothing to write
  if (!keep(full, (const uint8_t *)value, length)) return false;
  if (end + sizeof buffer <= SIZE && add(block, end, full, value, length)) return true;
  return tidy();
}
const char *state() {
  if (block >= 0) snprintf(text, sizeof text, "%d things remembered, block %d is %u %% full, tidied %u times", count, block, (unsigned)(end * 100 / SIZE), (unsigned)(round3 - 1));
  return text;
}
bool clear() {
  for (int i = 0; i < count; i++) hw::slowFree(entries[i].value);
  count = 0; block = -1;
  if (!hw::storeErase(0) || !hw::storeErase(1) || !startBlock(0, 1)) return false;
  block = 0; round3 = 1; end = STEP;
  return true;
}

}
