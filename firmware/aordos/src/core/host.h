// Runs one Luau app: its own Luau space, a memory limit and a time limit.
#pragma once
#include <stddef.h>
#include "apps.h"
#include "events.h"

namespace host {

const size_t MEMORY_LIMIT = 2 * 1024 * 1024;
const uint32_t TIME_LIMIT = 2000;   // milliseconds one call into the app may take

void begin();
// Compiles and starts the app. The argument, if any, is given to app.start.
bool open(App *app, int width, int height, const char *argument);
bool update(float dt);
bool draw();
bool input(const Event &e, int offsetY);
void close();                       // gives back all memory
bool running();
const char *error();                // why the last call returned false
size_t memoryUsed();

struct Frame { float fps, inputMs, updateMs, drawMs, showMs; };
extern Frame frame;                 // filled in by the shell, shown by system.info()

}
