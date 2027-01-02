// Aordos. The program starts in src/core/shell.cpp; this file only tells Arduino which libraries it uses.
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "Arduino_GigaDisplayTouch.h"
#include <PluggableUSBHID.h>
#include <Luau.h>
#include <LuauCompiler.h>
#include "src/core/shell.h"
#include "src/hw/hw.h"

void setup() {
  hw::begin();
  hw::startMain(hw::safeMode() ? shell::runSafely : shell::run);
}
void loop() { delay(1000); }
