// The list of installed apps. For now they are built into the firmware; the SD card comes later.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "gfx.h"

struct App {
  char id[16];
  char name[24];
  gfx::Color color;
  uint16_t icon[gfx::ICON];
  bool hidden, fullscreen, game;   // game: runs in the 3D engine, not by itself
  const char *source;
  size_t size;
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
