// The list of installed apps and games. Home and System are built into the program, so that Aordos always starts; all others
// are files on the chip (see files.h). Of those, only the lines at the top are read at the start.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../engine/scene/scene.h"
#include "gfx.h"

struct ModelPart { engine::Shape shape; bool glows; float solid; engine::V3 position, size, turn; engine::Rgb color; char photo[16]; };   // photo: the name of a picture that is shown instead of a shape. Then only size.y counts
struct Icon { uint16_t size; uint16_t *pixels; };

struct App {
  char id[16];
  char name[24];
  char by[40];                       // who made it, for games
  gfx::Color color;
  ModelPart *parts; int partCount;   // its model: a building on the home screen, and the picture on its icon
  Icon icons[4];                     // drawn when they are needed, one for every size, see icons.h
  bool hidden, fullscreen, game;   // game: runs in the 3D engine, not by itself
  enum From : uint8_t { PROGRAM, SYSTEM, MINE, PUSHED } from;   // where it lies: in the program, in one of the two folders, or in the memory until the next restart
  bool hasText, hasLevel;            // on the chip: is there a .luau, and a .rbxl (a Roblox place file)?
  const char *source; size_t size;   // nullptr for what lies on the chip
  bool outdated;                     // pushed, but a newer one was stored on the chip since then
};

// The text of an app, in the memory for a short time, and the name of its level on the chip, or "". The engine reads that by itself
struct Content { const char *source; size_t size; char level[64]; char *loaded; };

namespace apps {
void begin();                 // makes the list, also again after the files have changed. Old App pointers are not valid after that
int count();
App *at(int i);
App *find(const char *id);
bool trusted(const App &a);   // it came with Aordos or from the PC. Apps in "mine" may not see what belongs to others
void change();                // files of apps were saved or removed: the list is made again before the next app opens
bool changed();
bool load(const App &a, Content &c, char *error, int errorSize);   // error is a text for the user
void unreadable(const App &a, char *error, int errorSize);   // the text for the user when a file of this app is missing or damaged
void giveBack(Content &c);    // right after it was used
// Adds an app, or replaces the one with the same id, until the next restart. Takes over the source,
// which must come from hw::slowAlloc. Returns nullptr when the list is full.
App *install(const char *id, char *source, size_t size);
void stored(const char *file);   // a file came to the chip: if an app with its name was pushed earlier, begin() drops that one
}
