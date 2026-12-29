// Aordos. The program starts in src/core/shell.cpp; this file only tells Arduino which libraries it uses.
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "Arduino_GigaDisplayTouch.h"
#include <Luau.h>
#include <LuauCompiler.h>
#include "src/core/shell.h"
#include "src/hw/hw.h"

void setup() {
  hw::begin();
  if (!hw::safeMode()) hw::startMain(shell::run);   // in safe mode nothing runs, so a new version can be uploaded
}
void loop() { delay(1000); }
