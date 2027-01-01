// Draws a scene. Knows nothing about objects or scripts.
#pragma once
#include "../scene/scene.h"

namespace engine {
namespace render {

struct Stats { int drawn, hidden, faces, missed, lines;   // hidden: how many of the drawn were left out after all, behind others. missed: faces that found no room
  int leftOut, step;                                     // small parts for which there was no time: those below this step, see Detail
  uint32_t pixels, sortUs, drawUs, clearUs, copyUs; };   // the last two: parts of drawUs, for sharp pictures. Waiting for the screen is left out
extern Stats stats;

void restTook(float us);     // what everything but draw() took for the last picture: the less time is left, the fewer small things are drawn
extern float pace;            // for tests on the PC: a part seems to take this many microseconds, whatever the clock says. 0 = the real time

void begin();                 // before the first draw(), for example when a game opens
void end();
void draw(Scene &scene);      // into the 400x240 picture, for games

// For Aordos's own screens: 800x480 with smooth edges and see-through parts, straight onto the frame.
void beginSharp();            // before the first drawSharp()
void endSharp();              // once for every beginSharp()
// quick: only every second column, doubled, in little more than half the time. For fast movement, where nobody sees it.
void drawSharp(Scene &scene, bool quick = false);
// Draws the scene into memory instead, as 800x480 pixels in the screen's order. Later pictures can begin with it instead
// of the sky, so everything in it costs almost nothing. It must lie behind all that is drawn afterwards.
void drawBackdrop(Scene &scene, uint16_t *out);
void useBackdrop(const uint16_t *pixels);   // nullptr: the sky again
void setGray(float amount);   // for sharp pictures: 0 = in colour, 1 = black and white
// The same into a square picture of its own, without beginSharp(), in the screen's order: pixel (x, y) is out[x * size + size - 1 - y]
const int LARGEST = 200;
void drawSmall(Scene &scene, uint16_t *out, int size);

// Where a point of the world appears on the 800x480 screen. False when it is behind the camera.
bool project(const View &view, V3 point, float &x, float &y, float &depth);
// The direction from the camera through a point of the screen
V3 ray(const View &view, float x, float y);

}
}
