#include "vm.h"
#include <Luau.h>
#include <stdio.h>
#include <string.h>
#include "../hw/hw.h"
#include "shell.h"
#include "types.h"

// The clocks that are running, the innermost last. Only that one counts down.
static const int DEEPEST = 4;
static struct { Vm *vm; uint32_t left; } clocks[DEEPEST];
static volatile int running = 0;
static volatile uint32_t deadline = 0;

Vm &Vm::of(lua_State *L) { return *(Vm *)lua_callbacks(L)->userdata; }

void *Vm::alloc(void *self, void *p, size_t oldSize, size_t newSize) {
  Vm &v = *(Vm *)self;
  if (!newSize) { v.used -= oldSize; hw::slowFree(p); return nullptr; }
  void *q = v.limit && newSize > oldSize && v.used - oldSize + newSize > v.limit ? nullptr : hw::slowAlloc(newSize);
  if (!q) {
    shell::log("out of memory: wanted %u bytes for %u, %u in use, limit %u, %u of all slow memory in use", (unsigned)newSize, (unsigned)oldSize, (unsigned)v.used, (unsigned)v.limit, (unsigned)hw::slowUsed());
    return nullptr;
  }
  if (p) { memcpy(q, p, oldSize < newSize ? oldSize : newSize); hw::slowFree(p); }
  v.used += newSize - oldSize;
  return q;
}

bool Vm::open(void *who) {
  owner = who; limit = 0; expired = false;
  L = lua_newstate(alloc, this);
  if (!L) return false;
  lua_callbacks(L)->userdata = this;
  luaL_openlibs(L);
  types::add(L);
  return true;
}
void Vm::close() {
  if (!L) return;
  limit = 0;
  lua_close(L); L = nullptr;
  if (used) { shell::log("a Luau space left %u bytes behind", (unsigned)used); used = 0; }
}

void Vm::interrupt(lua_State *L, int gc) {
  if (gc >= 0) return;   // not a safe moment
  Vm &v = of(L);
  v.expired = true;
  lua_rawcheckstack(L, 1);
  luaL_error(L, "stopped because it was busy for more than %d seconds", (int)v.seconds);
}
void Vm::checkClock() {   // ten times a second, in an interrupt
  if (running && (int32_t)(hw::millis() - deadline) >= 0) lua_callbacks(clocks[running - 1].vm->L)->interrupt = interrupt;
}
void Vm::begin() { hw::every100ms(checkClock); }
void Vm::startClock(uint32_t ms) {
  uint32_t now = hw::millis();
  hw::alive();   // each call has its own time limit, so many slow calls in a row are not a freeze
  if (running == DEEPEST) return;
  if (running) clocks[running - 1].left = deadline - now;
  clocks[running].vm = this;
  expired = false; seconds = (ms + 999) / 1000;
  deadline = now + ms;
  running++;
}
void Vm::stopClock() {
  if (!running || clocks[running - 1].vm != this) return;
  running--;
  lua_callbacks(L)->interrupt = nullptr;
  if (running) deadline = hw::millis() + clocks[running - 1].left;
}

uint32_t Vm::haltClock() { const uint32_t now = hw::millis(), left = deadline - now; deadline = now + 600000; return left; }
void Vm::goOn(uint32_t left) { hw::alive(); deadline = hw::millis() + left; }

void Vm::describe(lua_State *S, const char *m, char *out, size_t size) {
  size_t n = snprintf(out, size, "%s\n", m ? m : "The script raised an error that is not a text.");
  for (const char *s = lua_debugtrace(S), *e; *s && n < size - 1; s = *e ? e + 1 : e) {
    e = strchr(s, '\n'); if (!e) e = s + strlen(s);
    if (strncmp(s, "[C]", 3)) n += snprintf(out + n, size - n, "%.*s\n", (int)(e - s), s);   // only lines from scripts
  }
}
