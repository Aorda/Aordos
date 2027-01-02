// The keyboard on the screen, for every app that wants a text. It makes the same events as the real one: TEXT for letters, and
// KEY_DOWN and KEY_UP for the keys "backspace", "enter", "left", "right", "up", "down".
#pragma once
#include "events.h"

namespace keyboard {
const int HEIGHT = 224;
void show(bool on);
bool writing();                           // the app wants texts. Others never get TEXT events, or they would have to know them
int height();                             // how much of the screen it covers now: it slides in and out
bool covers(int x, int y);
void touch(const Event &e);               // a finger that went down on it, until it goes up
void step(float dt);                      // repeats a key that is held
int ready();                              // drawing it takes long. If this picture still holds it as it should look, its height: then nobody draws there
void spoil();                             // something was drawn over it
void draw();
void reset();                             // another app opens: away with it, at once
}
