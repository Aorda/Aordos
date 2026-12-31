// Remembers small things when the power is off: how full Okan is, scores, settings. Every app has its own names.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace storage {
const size_t LONGEST = 1000;                 // of one value
void begin();
const uint8_t *load(const char *app, const char *name, size_t &length);   // nullptr when there is nothing
bool save(const char *app, const char *name, const void *value, size_t length);   // length 0 forgets it. false: no room
const char *state();                         // for the PC
bool clear();                                // forgets everything, of all apps
}
