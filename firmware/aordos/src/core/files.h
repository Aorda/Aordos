// Files by name, on the GIGA's built-in chip; later the SD card can come in here too. Two folders: "system" is kept equal
// to the project by tools/aordos.ps1, "mine" belongs to the user. Names look like "system/pictures/okan.jpg".
// A power cut never leaves half a file: until a new version is complete, the old one stays. Every file has a checksum.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace files {

const int LONGEST = 64;       // a name with its folders, with the zero byte at the end

void begin();                 // finds the files. It never formats the chip by itself
bool work();                  // false when the chip is missing, not set up or damaged. Then everything below just fails
const char *problem();        // for the user: what is wrong and what to do, or nullptr
const char *why();            // why the last call did not work
size_t used();
size_t total();

// Whole files. load() gives slow memory with a zero byte behind the file (give it back with hw::slowFree), or nullptr
char *load(const char *name, size_t &size);
bool save(const char *name, const void *data, size_t size);
bool remove(const char *name);
bool sizeOf(const char *name, size_t &size);      // false when there is no such file
bool check(const char *name, uint32_t &sum);      // reads all of it: does it still have the right checksum (CRC-32)?

struct Item { char name[40]; size_t size; bool isFolder; };
int list(const char *folder, Item *items, int most);   // sorted by name; returns how many

// Large files, piece by piece: each open file takes 4 KB of slow memory, however large it is
struct File;
File *open(const char *name);                     // for reading, or nullptr. Many can be open at once
size_t size(const File *f);
size_t read(File *f, size_t at, void *to, size_t size);   // from any place; returns how many bytes it got. Does not look at the checksum
size_t readStart(const char *name, void *to, size_t size);   // only the first bytes of a file
File *create(const char *name);                   // for writing, from the start to the end. The old version stays until close()
bool write(File *f, const void *from, size_t size);
bool close(File *f);                              // for a new file: only true when it is complete and in its place
void abandon(File *f);                            // closes a new file and forgets it
uint32_t checksum(const File *f);                   // of what was written so far, or for reading: what it should be
bool inUse(const char *name);                     // open for reading now; such a file cannot be replaced or removed

// Only for the commands over USB
bool setup(bool again);       // formats our part of the chip. Refuses when there are files, unless "again"
void hideChip();              // restarts; until the restart after that, the chip seems to be missing
bool damage(const char *name, bool lastBlock);   // spoils some bytes in the middle of a file, or "#12": of a block of the chip. lastBlock: erases the last block of the file, where LittleFS notes the way to its other blocks
bool sumOfOthers(uint32_t &before, uint32_t &behind);   // checksums of what lies before and behind our part of the chip: no test may ever change them
struct Times { uint32_t erases, eraseUs, written, writeUs; };   // what the chip itself needed
extern Times times;
}
