// A running game: starts it, moves it along picture by picture, and gives it touch and keys.
#pragma once
#include <stddef.h>
#include "../core/events.h"

namespace engine {
namespace game {

struct Controls { bool stick; float stickX, stickY, knobX, knobY; bool jumping; };   // where to draw them, in screen pixels
const int JUMP_X = 700, JUMP_Y = 370, JUMP_SIZE = 62, STICK_SIZE = 80;

// "error" gets a text for the player when it returns false. Source must stay where it is while the game runs.
bool open(const char *name, const char *source, size_t size, char *error, int errorSize);
void close();
bool running();
const char *failure();            // why the game had to stop, or nullptr
void update(float dt);
void render();                    // draws the 3D picture
void show();                      // enlarges it onto the frame; 2D can be drawn on top
void input(const Event &e);
const Controls &controls();

// For the app around the game
float health(float &most);        // -1 when there is no character
int stats(int i, char *name, int nameSize, char *value, int valueSize);   // the player's "leaderstats"; returns how many there are
int messages();                   // how many were ever written
const char *message(int number, bool &isError);   // only the last few are kept
struct Numbers { int parts, objects, drawn; float scriptMs, physicsMs, renderMs, copyMs; size_t luauMemory, engineMemory; };
Numbers numbers();

}
}
