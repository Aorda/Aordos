// Draws a scene into the 400x240 picture. Knows nothing about objects or scripts.
#pragma once
#include "../scene/scene.h"

namespace engine {
namespace render {

struct Stats { int drawn, faces; uint32_t pixels, sortUs, drawUs; };
extern Stats stats;

bool begin();                 // takes the fast memory for the depth buffer; false if there is not enough
void end();
void draw(Scene &scene);

// Where a point of the world appears on the 800x480 screen. False when it is behind the camera.
bool project(const View &view, V3 point, float &x, float &y, float &depth);
// The direction from the camera through a point of the screen
V3 ray(const View &view, float x, float y);

}
}
