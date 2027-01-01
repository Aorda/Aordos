// Reads Roblox place files (.rbxl, the binary kind) into a world. Everything goes through the class table in
// objects/classes.cpp, so a class or property that is added there is loaded from files without changing this.
// The format is described at https://dom.rojo.space/binary.html
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../objects/world.h"

namespace engine {
namespace place {

struct Report {
  int objects = 0, parts = 0, scripts = 0;
  int skipped = 0; char skippedNames[160] = "";   // objects of classes that Aordos does not have
};
const char *relative(const char *name);   // the class that Aordos uses instead of this one, or the same name
bool isPlace(const uint8_t *file, size_t size);
// Returns nullptr when it worked, or what is wrong. What was loaded until then stays in the world.
const char *load(World &world, const uint8_t *file, size_t size, Report &report);

}
}
