// Builds a world from a Roblox place file (.rbxl, the binary kind). Everything goes through the class table in
// objects/classes.cpp, so a class or property that is added there is loaded from files without changing this.
// source.h reads the file itself.
#pragma once
#include "../objects/world.h"
#include "source.h"

namespace engine {
namespace place {

struct Report {
  int objects = 0, parts = 0, scripts = 0;
  int skipped = 0; char skippedNames[160] = "";   // objects of classes that Aordos does not have
};
// Returns nullptr when it worked, or what is wrong. What was loaded until then stays in the world. Reads one piece of the file
// after the other, so it needs memory for the largest of them and not for the file
// tell: how far it is, 0 to 0.3: joining the parts takes longer.
const char *load(World &world, Source &from, Report &report, void (*tell)(float done) = nullptr);

}
}
