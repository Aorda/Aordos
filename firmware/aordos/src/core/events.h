// Every kind of input becomes the same event.
#pragma once
#include <stdint.h>

struct Event {
  enum Kind : uint8_t { TOUCH_DOWN, TOUCH_MOVE, TOUCH_UP, KEY_DOWN, KEY_UP } kind;
  int finger;      // touch: 0 to 4
  int x, y;        // touch: position on the screen
  char key[12];    // key: "a", "space", "enter", "left", "escape", ...
};

namespace events {
void push(const Event &e);
bool pop(Event &e);
void pollTouch();                                  // reads the touchscreen
void inject(int finger, int x, int y, bool down);  // a finger moved by a program instead, for tests
}
