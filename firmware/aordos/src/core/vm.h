// One separate Luau space with a memory limit and a time limit. Every app runs in one, and so does every game.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct lua_State;

class Vm {
public:
  lua_State *L = nullptr;

  // Makes the space, with Luau's own libraries and the shared types (types.h). False when there is no memory.
  bool open(void *owner);
  void close();                          // gives back all memory; logs if something is left behind
  void limitMemory(size_t bytes) { limit = bytes; }   // from now on; 0 = no limit
  size_t memoryLimit() const { return limit; }
  size_t memoryUsed() const { return used; }

  // Between these two calls the scripts may run for this long. Then Luau stops them at the next safe
  // point, and keeps stopping them until stopClock, so a script cannot swallow it with pcall. Clocks may
  // nest: while a game runs inside its app, the app's clock stands still.
  void startClock(uint32_t milliseconds);
  void stopClock();
  static uint32_t haltClock();          // while the engine opens a level, which is not the fault of the app: it returns what goOn needs
  static void goOn(uint32_t left);
  bool ranOutOfTime() const { return expired; }

  void *owner = nullptr;
  static Vm &of(lua_State *L);           // the space a Luau state belongs to
  static void begin();                   // once, when Aordos starts

  // Writes an error message, and the lines of the script that led to it, without using the space's own memory
  static void describe(lua_State *L, const char *message, char *out, size_t size);

private:
  size_t used = 0, limit = 0;
  bool expired = false;
  uint32_t seconds = 0;
  static void *alloc(void *vm, void *p, size_t oldSize, size_t newSize);
  static void interrupt(lua_State *L, int gc);
  static void checkClock();
};
