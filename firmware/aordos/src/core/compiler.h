// Compiles Luau source text on the GIGA itself.
#pragma once
#include <stddef.h>

namespace compiler {
// Returns bytecode to give to luau_load, or nullptr with a message in error. Free it with free().
// A script with mistakes still returns bytecode: luau_load then reports the message and line.
char *compile(const char *source, size_t size, size_t *outSize, const char **error);
}
