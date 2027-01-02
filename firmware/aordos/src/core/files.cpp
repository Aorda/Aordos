#include "files.h"
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "littlefsv2/littlefs/lfs2.h"   // LittleFS 2.2, which is part of Arduino's library for the GIGA
#include "../hw/hw.h"

namespace files {

// The library was compiled with these sizes (looked up in its machine code); other ones would damage memory
static_assert(sizeof(lfs2_t) == 120 && sizeof(lfs2_file_t) == 84 && sizeof(lfs2_info) == 264, "not the LittleFS that is in the library");

static lfs2_t fs; static bool works = false;
static const char *trouble = "Aordos did not look at the built-in chip, because it is in safe mode.", *reason = "";
static const char NOT_SET_UP[] = "The built-in chip is not set up for files, so most apps and games are missing. Connect Aordos to the PC and run: aordos.ps1 do \"files setup\", then: aordos.ps1 sync";
static const char DAMAGED[] = "The files on the built-in chip are damaged. Restart Aordos. If that does not help, connect it to the PC and run: aordos.ps1 do \"files setup again\", then: aordos.ps1 sync. That erases your own files too.";
static const char MISSING[] = "The built-in chip does not answer, so most apps and games are missing. Unplug Aordos, wait a moment and plug it in again.";
// These two are only found out while the files work, so everything else goes on
static const char UNFINISHED[] = "The last sync was not finished, so some apps, games or pictures may be missing. Connect Aordos to the PC and run: aordos.ps1 sync";
static const char BLOCKED[] = "A file on the built-in chip is damaged, and that can keep Aordos from saving anything new. Connect Aordos to the PC and run: aordos.ps1 sync";
static const char EMPTY[] = "The built-in chip is empty, so most apps and games are missing. Connect Aordos to the PC and run: aordos.ps1 sync";
static const char SKIPPED[] = "Aordos could not start with the files on the built-in chip, so it left them out this time. Restart it to try again.";

// ---- LittleFS and the chip ----
Times times;
static uint32_t began;                    // when the running call into LittleFS began
static uint32_t waited = 0;
static bool tooLong() { return (int32_t)(hw::millis() - began - (hw::chipWaited() - waited)) > 4000; }   // on a damaged chip it could run in circles. Signed: both are rounded, so it can be -1
static int readBlock(const lfs2_config *, lfs2_block_t b, lfs2_off_t at, void *to, lfs2_size_t n) { return !tooLong() && hw::chipRead(b * hw::CHIP_BLOCK + at, to, n) ? 0 : LFS2_ERR_IO; }
static int writeBlock(const lfs2_config *, lfs2_block_t b, lfs2_off_t at, const void *from, lfs2_size_t n) {
  uint32_t t = hw::micros(); bool ok = !tooLong() && hw::chipWrite(b * hw::CHIP_BLOCK + at, from, n);
  times.written += n; times.writeUs += hw::micros() - t;
  return ok ? 0 : LFS2_ERR_IO;
}
static int eraseBlock(const lfs2_config *, lfs2_block_t b) {
  uint32_t t = hw::micros(); bool ok = !tooLong() && hw::chipErase(b * hw::CHIP_BLOCK);
  times.erases++; times.eraseUs += hw::micros() - t;
  return ok ? 0 : LFS2_ERR_IO;
}
static int nothing(const lfs2_config *) { return 0; }   // every write has reached the chip when it returns

static const size_t CACHE = hw::CHIP_BLOCK, MAP = hw::CHIP_SIZE / hw::CHIP_BLOCK / 8;
static lfs2_config config;
static void configure() {
  static uint8_t *room = (uint8_t *)hw::slowAlloc(CACHE * 2 + MAP);   // for good
  config = {};
  config.read = readBlock; config.prog = writeBlock; config.erase = eraseBlock; config.sync = nothing;
  config.read_size = config.prog_size = 16; config.block_size = hw::CHIP_BLOCK; config.block_count = hw::CHIP_SIZE / hw::CHIP_BLOCK;
  config.block_cycles = 500; config.cache_size = CACHE; config.lookahead_size = MAP;
  config.read_buffer = room; config.prog_buffer = room + CACHE; config.lookahead_buffer = room + CACHE * 2;
}

// Every call into LittleFS goes through here. When it finds something impossible on a damaged chip, it wants to stop the
// whole program; instead we jump back to this place and leave the chip alone from then on.
static jmp_buf way;
static void forget();
static void caught() { longjmp(way, 1); }
template <class F> static int call(F f) {
  hw::alive();
  if (setjmp(way)) { hw::onAssert = nullptr; works = false; trouble = DAMAGED; return LFS2_ERR_CORRUPT; }
  hw::onAssert = caught; began = hw::millis(); waited = hw::chipWaited();
  int r = f();
  hw::onAssert = nullptr;
  if (r == LFS2_ERR_IO) forget();
  return r;
}
static bool failed(int error, bool writing = false) {   // notes the reason; true when there was one
  if (error >= 0) return false;
  // To find free blocks LittleFS walks through all files. It cannot do that when one has lost its way from block to block
  if (writing && works && error == LFS2_ERR_CORRUPT) { reason = "a damaged file on the chip is in the way. 'files list' shows which one; remove it"; return true; }
  reason = !works ? "the files on the chip do not work" : error == LFS2_ERR_NOENT ? "there is no such file" : error == LFS2_ERR_NOSPC ? "the chip is full" : error == LFS2_ERR_CORRUPT ? "it is damaged" :
    error == LFS2_ERR_IO ? "the chip does not answer" : error == LFS2_ERR_NAMETOOLONG ? "the name is too long" : "the chip refused";
  return true;
}

// ---- Checksum: the usual CRC-32, so the PC can compare ----
static uint32_t sum(uint32_t c, const void *data, size_t n) {
  static uint32_t table[256];
  if (!table[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t v = i; for (int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xEDB88320 : v >> 1; table[i] = v; }
  const uint8_t *p = (const uint8_t *)data;
  for (c = ~c; n--; ) c = c >> 8 ^ table[(c ^ *p++) & 255];
  return ~c;
}
static const uint8_t SUM = 'c';   // the kind of attribute that holds it. LittleFS writes it in the same step as the file

// ---- Start ----
static size_t usedBytes = 0; static const char *lacking = nullptr;
static bool looked = false;   // are these two still right? System and Worlds ask in every picture, so the chip is only read after a change
static void look() {
  if (looked || !works) return;
  looked = true;
  Item one; size_t n; const int blocks = call([] { return (int)lfs2_fs_size(&fs); });
  usedBytes = blocks > 0 ? blocks * hw::CHIP_BLOCK : 0;
  lacking = blocks < 0 ? BLOCKED : sizeOf("system/incomplete", n) ? UNFINISHED : list("system", &one, 1) ? nullptr : EMPTY;   // the PC keeps "incomplete" there during a sync
}
static void mount() {
  configure();
  if (!hw::chipBegin()) { trouble = MISSING; return; }
  int r = call([] { return lfs2_mount(&fs, &config); });
  if (!r) { works = true; trouble = nullptr; return; }
  // If there is anything at all in our part, it may be the user's files. Then only "files setup again" may format
  uint8_t start[16]; bool empty = r != LFS2_ERR_IO;
  for (size_t i = 0; empty && i < config.block_count; i++) { hw::alive(); empty = hw::chipRead(i * hw::CHIP_BLOCK, start, sizeof start); for (uint8_t v : start) empty &= v == 0xFF; }
  trouble = empty ? NOT_SET_UP : DAMAGED;
}
static const uint32_t YES = 0x0FF0C41B; static bool hidden = false;
static void clean(const char *folder, int deep);
void begin() {
  if (hw::kept(hw::CHIP_HIDDEN) == YES) { hw::keep(hw::CHIP_HIDDEN, 0); hidden = true; trouble = MISSING; return; }
  // If the last start ended in here, something on the chip is so wrong that Aordos hung or crashed. Then go on without it
  bool again = hw::kept(hw::CHIP_STARTING) == YES;
  hw::keep(hw::CHIP_STARTING, again ? 0 : YES);
  if (again) { trouble = SKIPPED; return; }
  mount();
  clean("system", 2); clean("mine", 2);
  hw::keep(hw::CHIP_STARTING, 0);
}
bool work() { return works; }
const char *problem() { look(); return trouble ? trouble : lacking; }
const char *why() { return reason; }
size_t total() { return hw::CHIP_SIZE; }
size_t used() { look(); return works ? usedBytes : 0; }

// ---- Open files ----
struct File {
  lfs2_file_t f; lfs2_file_config config; lfs2_attr attribute;
  uint32_t sum; bool isNew, replaces; char name[LONGEST];
  File *next;
  uint8_t buffer[CACHE];
};
static File *first = nullptr;
// LittleFS notes which place of the chip it has in memory before it reads it, and the note stays when reading or writing fails.
// Then it takes old bytes for that place: it did not find files that were there, and could even save on top of them
static void forget() {
  fs.rcache.block = fs.pcache.block = ~0u;
  for (File *f = first; f; f = f->next) if (!f->isNew && !(f->f.flags & LFS2_F_INLINE)) f->f.cache.block = ~0u;
}

static bool goodName(const char *name) {
  if (name[0] && name[0] != '/' && strlen(name) < (size_t)LONGEST && !strstr(name, "..") && !strchr(name, '~')) return true;
  reason = "this is not a good name";
  return false;
}
// While a file is written, LittleFS leaves the old one with this name alone. Size, blocks and checksum change in one step, when
// it is closed. Only a new name is there from the start: empty, and without a checksum. So that is what a power cut leaves.
// (Before, files were written as "~" and then renamed. But when the list of a folder was full, that took this LittleFS many seconds)
static void clean(const char *folder, int deep) {   // removes that, here and in the folders inside
  char name[LONGEST]; snprintf(name, sizeof name, "%s/~", folder); uint32_t s;
  if (works) call([&] { lfs2_info i; return lfs2_stat(&fs, name, &i) ? 0 : lfs2_remove(&fs, name); });
  Item items[300];
  for (int i = 0, n = list(folder, items, 300); i < n; i++) {
    if (snprintf(name, sizeof name, "%s/%s", folder, items[i].name) >= LONGEST - 2) continue;
    if (items[i].isFolder) { if (deep) clean(name, deep - 1); }
    else if (!items[i].size && works && call([&] { return (int)lfs2_getattr(&fs, name, SUM, &s, 4); }) == LFS2_ERR_NOATTR) call([&] { return lfs2_remove(&fs, name); });
  }
}
static File *start(const char *name, int flags) {
  if (!goodName(name)) return nullptr;
  if (!works) { failed(LFS2_ERR_IO); return nullptr; }
  File *f = (File *)hw::slowAlloc(sizeof(File));
  if (!f) { reason = "there is not enough memory"; return nullptr; }
  memset(f, 0, offsetof(File, buffer));
  f->attribute = { SUM, &f->sum, 4 }; f->config = { f->buffer, &f->attribute, 1 };
  strcpy(f->name, name); f->isNew = flags != LFS2_O_RDONLY;
  if (failed(call([&] { return lfs2_file_opencfg(&fs, &f->f, name, flags, &f->config); }), f->isNew)) { hw::slowFree(f); return nullptr; }
  f->next = first; first = f;
  return f;
}
static int finish(File *f) {   // takes it out of the list, and gives its memory back
  for (File **p = &first; *p; p = &(*p)->next) if (*p == f) { *p = f->next; break; }
  int r = works ? call([&] { return lfs2_file_close(&fs, &f->f); }) : LFS2_ERR_IO;
  hw::slowFree(f);
  return r;
}
File *open(const char *name) { return start(name, LFS2_O_RDONLY); }
size_t size(const File *f) { return f->f.ctz.size; }
uint32_t checksum(const File *f) { return f->sum; }
size_t read(File *f, size_t at, void *to, size_t n) {
  if (!works || f->isNew) return 0;
  int got = call([&] { if (f->f.pos != at) { int r = lfs2_file_seek(&fs, &f->f, at, LFS2_SEEK_SET); if (r < 0) return r; } return (int)lfs2_file_read(&fs, &f->f, to, n); });
  return failed(got) ? 0 : got;
}
size_t readStart(const char *name, void *to, size_t n) { File *f = open(name); if (!f) return 0; n = read(f, 0, to, n); close(f); return n; }
bool inUse(const char *name) { for (File *f = first; f; f = f->next) if (!f->isNew && !strcmp(f->name, name)) return true; return false; }

File *create(const char *name) {
  if (!goodName(name)) return nullptr;
  if (!works) { failed(LFS2_ERR_IO); return nullptr; }
  for (File *f = first; f; f = f->next) if (f->isNew) { reason = "another file is being written"; return nullptr; }
  if (inUse(name)) { reason = "it is in use"; return nullptr; }
  char path[LONGEST];
  for (const char *s = name; (s = strchr(s, '/')); s++) {   // make its folders
    memcpy(path, name, s - name); path[s - name] = 0;
    int r = call([&] { return lfs2_mkdir(&fs, path); });
    if (r != LFS2_ERR_EXIST && failed(r, true)) return nullptr;
  }
  lfs2_info i; const bool replaces = call([&] { return lfs2_stat(&fs, name, &i); }) != LFS2_ERR_NOENT; File *f = start(name, LFS2_O_WRONLY | LFS2_O_CREAT | LFS2_O_TRUNC);
  if (f) f->replaces = replaces;
  return f;
}
bool write(File *f, const void *from, size_t n) {
  if (!works || !f->isNew) return false;
  looked = false;
  for (const uint8_t *p = (const uint8_t *)from; n; ) {   // in small steps, because each call has a time limit
    size_t part = n < CACHE ? n : CACHE;
    if (failed(call([&] { return (int)lfs2_file_write(&fs, &f->f, p, part); }), true)) return false;
    f->sum = sum(f->sum, p, part); p += part; n -= part;
  }
  return true;
}
bool close(File *f) {
  if (!f->isNew) return finish(f) == 0;
  char name[LONGEST]; strcpy(name, f->name); looked = false;
  const bool replaces = f->replaces, bad = f->f.flags & LFS2_F_ERRED;   // after a mistake LittleFS closes the file, but leaves the old one as it is
  if (!failed(finish(f), true) && !bad) return true;
  if (!replaces && works) call([&] { return lfs2_remove(&fs, name); });
  return false;
}
void abandon(File *f) {
  if (f->isNew) f->f.flags |= LFS2_F_ERRED;
  close(f);
}

// ---- Whole files ----
char *load(const char *name, size_t &n) {
  File *f = open(name);
  if (!f) return nullptr;
  n = size(f);
  char *data = (char *)hw::slowAlloc(n + 1); bool ok = false;
  if (!data) reason = "there is not enough memory";
  else if (read(f, 0, data, n) == n) { data[n] = 0; ok = sum(0, data, n) == f->sum; if (!ok) reason = "it is damaged"; }
  close(f);
  if (!ok) { hw::slowFree(data); return nullptr; }
  return data;
}
bool save(const char *name, const void *data, size_t n) {
  File *f = create(name);
  if (!f) return false;
  if (write(f, data, n)) return close(f);
  const char *r = reason; abandon(f); reason = r;
  return false;
}
bool remove(const char *name) {
  if (!goodName(name)) return false;
  if (inUse(name)) { reason = "it is in use"; return false; }
  looked = false;
  return !failed(works ? call([&] { return lfs2_remove(&fs, name); }) : LFS2_ERR_IO);
}
bool sizeOf(const char *name, size_t &n) {
  lfs2_info i;
  if (!works || call([&] { return lfs2_stat(&fs, name, &i); }) || i.type != LFS2_TYPE_REG) return false;
  n = i.size;
  return true;
}
bool check(const char *name, uint32_t &stored) {
  const size_t PART = 32 * 1024; stored = 0;
  File *f = open(name); void *room = f ? hw::slowAlloc(PART) : nullptr; uint32_t c = 0; size_t at = 0;
  if (room) for (size_t n; (n = read(f, at, room, PART)); at += n) c = sum(c, room, n);
  bool all = room && at == size(f), ok = all && c == f->sum;
  if (all && !ok) reason = "it is damaged";
  if (f) { stored = f->sum; close(f); }
  hw::slowFree(room);
  return ok;
}
int list(const char *folder, Item *items, int most) {
  lfs2_dir_t d; lfs2_info i; int n = 0;
  if (!works || failed(call([&] { return lfs2_dir_open(&fs, &d, folder); }))) return 0;
  for (int k = 0; n < most && k < 2000 && call([&] { return lfs2_dir_read(&fs, &d, &i); }) > 0; k++) {
    if (i.name[0] == '.' || i.name[0] == '~' || strlen(i.name) >= sizeof items->name) continue;
    strcpy(items[n].name, i.name); items[n].size = i.size; items[n++].isFolder = i.type == LFS2_TYPE_DIR;
  }
  if (works) call([&] { return lfs2_dir_close(&fs, &d); });
  return n;
}

// ---- Commands ----
bool setup(bool again) {
  Item one;
  if (first) { reason = "files are in use"; return false; }
  if (hidden) { reason = "the chip is hidden for a test until the next restart"; return false; }
  // Look once more, so that nothing is erased by mistake. But not when it is damaged: a second emergency stop of LittleFS cannot be caught
  if (!again && !works && trouble != SKIPPED && trouble != DAMAGED) mount();
  if (!again && works && (list("system", &one, 1) || list("mine", &one, 1))) { reason = "there are files on the chip. 'files setup again' erases them all"; return false; }
  if (!again && (trouble == SKIPPED || trouble == DAMAGED)) { reason = "there may still be files on the chip. Restart first. 'files setup again' erases them all"; return false; }
  works = looked = false; configure();
  if (!hw::chipBegin()) { trouble = MISSING; reason = "the chip does not answer"; return false; }
  if (call([] { return lfs2_format(&fs, &config); })) { trouble = DAMAGED; reason = "formatting failed"; return false; }
  mount();
  if (works) call([] { return lfs2_mkdir(&fs, "system"); });
  if (works) call([] { return lfs2_mkdir(&fs, "mine"); });
  if (!works) reason = "the chip could not be used after formatting";
  return works;
}
bool sumOfOthers(uint32_t &before, uint32_t &behind) {
  const size_t PART = 64 * 1024, MB = 1024 * 1024; void *room = hw::slowAlloc(PART); bool ok = room;
  before = behind = 0;
  for (size_t at = 0; ok && at < 16 * MB; at += PART) {
    if (at == 7 * MB) at = 14 * MB;   // in between lies our part
    uint32_t &c = at < 7 * MB ? before : behind;
    hw::alive(); ok = hw::chipLook(at, room, PART); if (ok) c = sum(c, room, PART);
  }
  hw::slowFree(room);
  if (!ok) reason = "the chip does not answer";
  return ok;
}
void hideChip() { hw::keep(hw::CHIP_HIDDEN, YES); hw::restart(); }
bool damage(const char *name, bool lastBlock) {
  looked = false;
  static const uint8_t ZEROS[32] = {}; size_t at = atoi(name + 1) * hw::CHIP_BLOCK;
  if (name[0] != '#') {
    File *f = open(name);
    if (!f) return false;
    char c; read(f, lastBlock ? size(f) - 1 : size(f) / 2, &c, 1);   // now LittleFS knows the block in which this place is
    at = f->f.flags & LFS2_F_INLINE ? hw::CHIP_SIZE : f->f.block * hw::CHIP_BLOCK + (lastBlock ? 0 : f->f.off - 1);
    close(f);
    if (at >= hw::CHIP_SIZE) { reason = "it is too small for that"; return false; }
    if (lastBlock) return hw::chipErase(at);
  }
  return hw::chipWrite(at, ZEROS, sizeof ZEROS);
}

}
