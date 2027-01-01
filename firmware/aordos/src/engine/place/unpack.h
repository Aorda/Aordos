// Unpacks LZ4 blocks, which Roblox uses inside its place files.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace engine {
// False when the data is damaged. Never reads or writes outside of the two pieces of memory.
bool unpackLz4(const uint8_t *from, size_t size, uint8_t *to, size_t room);
}
