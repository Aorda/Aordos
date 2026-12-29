// Hands out pieces of the slow memory. Every request takes the same short time, however full the memory is, and
// neighbouring free pieces are joined at once, so that large pieces stay available. (The method is known as TLSF:
// free pieces are sorted into lists by size, and two levels of bitmaps say which lists are not empty.)
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace heap {
void begin(void *start, size_t size);
void *take(size_t size);          // nullptr when there is no piece that large; aligned to 8 bytes
void giveBack(void *p);
size_t sizeOf(const void *p);     // what can be used of this piece, at least what was asked for
size_t used();                    // including 8 bytes of bookkeeping for each piece
size_t largest();                 // the largest request that would work now
bool check();                     // looks through everything for damage; slow, for tests
}
