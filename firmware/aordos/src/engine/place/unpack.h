// Unpacks the two kinds of packed data that Roblox uses inside its place files: LZ4 blocks, and zstd in newer ones.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace engine {
// Both are false when the data is damaged, and never read or write outside of the two pieces of memory.
bool unpackLz4(const uint8_t *from, size_t size, uint8_t *to, size_t room);
bool unpackZstd(const uint8_t *from, size_t size, uint8_t *to, size_t room);   // needs 140 KB for itself while it works
bool isZstd(const uint8_t *from, size_t size);
}
