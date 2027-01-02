// Compiles Luau source text on the GIGA itself.
#pragma once
#include <stddef.h>

namespace compiler {
// Returns bytecode to give to luau_load, or nullptr with a message in error. Give it back with release().
// A script with mistakes still returns bytecode: luau_load then reports the message and line.
// forGame: treats Vector3.new(1, 2, 3) as a constant, which makes games faster.
char *compile(const char *source, size_t size, size_t *outSize, const char **error, bool forGame = false);
void release(char *code);
}
