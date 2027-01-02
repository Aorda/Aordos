// The clock of the GIGA runs in local time. The internet tells UTC, so Aordos must know the time zone.
#pragma once
#include <stdint.h>

namespace zone {
void begin();
void setUtc(int64_t utc);                 // sets the clock
void set(int minutes, bool summer);       // east of Greenwich is positive. summer: the clock changes as in Europe. Is remembered, and moves the clock
void suggest(int minutes, int64_t local); // from the PC: sets the clock, and the zone as long as the user has not chosen one
int minutes();                            // without summer time
bool summer();
int64_t utc();                            // 0 when the clock is not set
}
