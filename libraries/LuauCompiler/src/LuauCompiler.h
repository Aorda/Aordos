#pragma once
// The compiler needs far more memory than the GIGA's fast memory can spare. So the linker sends every
// C++ "new" and "delete" to __wrap_ functions, and the program decides where that memory comes from.
// The program must define: __wrap__Znwj, __wrap__Znaj, __wrap__ZdlPv, __wrap__ZdaPv, __wrap__ZdlPvj, __wrap__ZdaPvj.
// The finished bytecode comes from luau_compiler_malloc, which the program must define too, and has to be freed to match.
// See firmware/aordos/src/core/compiler.cpp.
#include "luacode.h"
