#include "unpack.h"
#include <string.h>

namespace engine {
namespace place {

const char DAMAGED[] = "The file is damaged", NO_MEMORY[] = "There is not enough memory for this level";

// LZ4. The data is a row of steps. Each one copies some new bytes, and then repeats something that was already unpacked.
static bool unpackLz4(const uint8_t *from, size_t size, uint8_t *to, size_t room) {
  const uint8_t *end = from + size; uint8_t *out = to, *outEnd = to + room;
  auto longer = [&](size_t &n) { for (uint8_t b = 255; b == 255;) { if (from >= end) return false; b = *from++; n += b; } return true; };
  while (from < end) {
    uint8_t step = *from++;
    size_t n = step >> 4;
    if (n == 15 && !longer(n)) return false;
    if (n > (size_t)(end - from) || n > (size_t)(outEnd - out)) return false;
    memcpy(out, from, n); out += n; from += n;
    if (from == end) break;   // the last step has nothing to repeat
    if (end - from < 2) return false;
    size_t back = from[0] | from[1] << 8; from += 2;
    n = step & 15;
    if (n == 15 && !longer(n)) return false;
    n += 4;
    if (!back || back > (size_t)(out - to) || n > (size_t)(outEnd - out)) return false;
    for (const uint8_t *p = out - back; n > 0; n--) *out++ = *p++;   // may overlap with itself, so byte by byte
  }
  return out == outEnd;
}
const char *unpack(const uint8_t *from, size_t size, uint8_t *to, size_t room) { return isZstd(from, size) ? unpackZstd(from, size, to, room) : unpackLz4(from, size, to, room) ? nullptr : DAMAGED; }

}
}
