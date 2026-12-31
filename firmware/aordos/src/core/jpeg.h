// Reads ordinary JPEG files ("baseline", the kind nearly every program and camera writes; not "progressive").
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace jpeg {
bool size(const uint8_t *file, size_t length, int &w, int &h);
// Pictures come out in the screen's order: pixel (x, y) is out[x * h + h - 1 - y]. Give one of the two: colour, or only
// how bright it is (for masks). Returns nullptr when it worked, or what is wrong with the file.
const char *read(const uint8_t *file, size_t length, uint16_t *color, uint8_t *bright);
}
