// The GIGA as a keyboard for a PC, over the same USB cable. Only after connect(), and only until the next restart: should a PC ever
// not like it, unplugging is enough. The normal connection for uploads stays there too.
#pragma once
#include <stdint.h>

namespace keys {
void connect();                                         // restarts the GIGA as a keyboard
bool on();
bool ready();                                           // the PC has accepted it
bool press(uint8_t modifiers, uint8_t code);            // and lets go again. The numbers are those of USB, page 7
bool media(uint16_t code);                              // louder, quieter, play ...: page 12
}
