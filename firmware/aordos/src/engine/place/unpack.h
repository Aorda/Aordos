// Unpacks the two kinds of packed data that Roblox uses inside its place files: LZ4 blocks, and zstd in newer ones.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace engine {
namespace place {
extern const char DAMAGED[], NO_MEMORY[];
// Finds out which kind it is. Returns nullptr when it worked and gave exactly "room" bytes, otherwise what is wrong. Never reads
// or writes outside of the two pieces of memory. zstd needs 140 KB for itself while it works
const char *unpack(const uint8_t *from, size_t size, uint8_t *to, size_t room);
bool isZstd(const uint8_t *from, size_t size);
const char *unpackZstd(const uint8_t *from, size_t size, uint8_t *to, size_t room);
}
}
