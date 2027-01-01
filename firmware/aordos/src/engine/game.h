// A running game: starts it, moves it along picture by picture, and gives it touch and keys.
#pragma once
#include <stddef.h>
#include "../core/events.h"

namespace engine {
namespace place { struct Source; }
namespace game {

struct Controls { bool stick; float stickX, stickY, knobX, knobY; bool jumping; };   // where to draw them, in screen pixels
const int JUMP_X = 700, JUMP_Y = 370, JUMP_SIZE = 62, STICK_SIZE = 80;

// "error" gets a text for the player when it returns false. Source must stay where it is while the game runs.
// level: a Roblox place file that is loaded first, or nullptr. It may be packed as a whole, see place/source.h: place::InMemory,
// or place::OnChip for a file on the chip, of which never more than one piece is in the memory. Only needed until open() returns.
// A place file may also be given as the source itself.
// tell: is called many times a second while it opens, with 0 to 1. A large level takes some seconds.
bool open(const char *name, const char *source, size_t size, char *error, int errorSize, place::Source *level = nullptr, void (*tell)(float done) = nullptr);
void close();
bool running();
const char *failure();            // why the game had to stop, or nullptr
void update(float dt);
void render();
void pictureTook(uint32_t us);    // from its beginning to the end with everything, but without waiting for the screen                    // draws the 3D picture
void show();                      // enlarges it onto the frame; 2D can be drawn on top
void input(const Event &e);
const Controls &controls();

// For the app around the game
float health(float &most);        // -1 when there is no character
int stats(int i, char *name, int nameSize, char *value, int valueSize);   // the player's "leaderstats"; returns how many there are
bool tool(int i, char *name, int nameSize, bool &held);   // the tools the player has; false after the last one
void equip(int i);                // takes it into the hand, or puts it away
const char *shownText(bool &small);   // of a Message or Hint object, or nullptr
int messages();                   // how many were ever written
const char *message(int number, bool &isError);   // only the last few are kept
struct Numbers { int parts, objects, drawn; float scriptMs, physicsMs, renderMs, copyMs; size_t luauMemory, engineMemory; };
Numbers numbers();
// Milliseconds: to work out what moves together, to choose and sort what is drawn, to draw it. And how often the first had to
// be done since the game began, how many loose pieces there are, and how many of them move
struct Costs { float arrange, prepare, draw; int arranged, pieces, awake, leftOut, parts; float speed, spare; const char *name; };   // leftOut: small parts for which there was no time in the last picture
Costs costs();                    // measures it now, for "aordos.ps1 do costs". parts, speed, name: of the largest piece that moves. spare: see Physics

}
}
