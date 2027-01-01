// The list of installed apps. For now they are built into the firmware; the SD card comes later.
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
  const char *source;
  size_t size;
  const uint8_t *place; size_t placeSize;   // for games: a Roblox place file that belongs to it, or nullptr
};

namespace apps {
void begin();
int count();
App *at(int i);
App *find(const char *id);
// Adds an app, or replaces the one with the same id, until the next restart. Takes over the source,
// which must come from hw::slowAlloc. Returns nullptr when the list is full.
App *install(const char *id, char *source, size_t size);
}
