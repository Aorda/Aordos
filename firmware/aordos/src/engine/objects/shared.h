// What many objects have in common is kept once, and a counter says how many use it. Nothing may keep a pointer to one of
// these while a script can run, unless it is one of the users.
#pragma once
#include "value.h"

namespace engine {

bool openTables(); void closeTables();   // what finds them again. They must be there before the first object, and until after the last one. false when there is no memory

// T has: uint32_t hash, T *next
template <class T, int PLACES> class Table {
  T **first = nullptr;
public:
  int count = 0;
  bool open() { first = (T **)take(PLACES * sizeof(T *)); return first; }
  void close() { giveBack(first, PLACES * sizeof(T *)); first = nullptr; count = 0; }
  template <class F> T *find(uint32_t hash, F same) const { T *x = first[hash % PLACES]; while (x && (x->hash != hash || !same(*x))) x = x->next; return x; }
  void add(T *x, uint32_t hash) { T *&at = first[hash % PLACES]; x->hash = hash; x->next = at; at = x; count++; }
  void remove(T *x) { T **at = &first[x->hash % PLACES]; while (*at != x) at = &(*at)->next; *at = x->next; count--; }
};

}
