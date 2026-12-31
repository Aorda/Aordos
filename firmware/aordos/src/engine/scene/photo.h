// A picture that can stand in a scene. Stored in the screen's order: pixel (x, y) is color[x * h + h - 1 - y].
#pragma once
#include <stdint.h>

namespace engine {
struct Photo { int w, h; uint16_t *color; uint8_t *solid; Photo *smaller; };   // solid: 0 to 255, or nullptr. smaller: half as large, for when it is far away
}
