// Finds out where two shapes touch.
#pragma once
#include "../scene/scene.h"

namespace engine {
struct TouchPoint { V3 at; float gap; };   // gap: negative when they overlap
// Looks for the direction in which A and B overlap least, and up to 4 points where they touch. "n" points from B to A.
// Shapes that are apart by less than "margin" count too. Returns the number of points.
int touchPoints(const Body &a, const Body &b, float margin, V3 &n, TouchPoint out[4]);
}
