// The three questions every shape answers. Points are in the body's own space. See docs/engine.md, rule 4.
// (Which faces to draw is in render/shapes.h.)
#pragma once
#include "../scene/scene.h"

namespace engine {
// How far a point is from the surface, negative inside, and the direction away from it
float distanceTo(const Body &b, V3 point, V3 &away);
// Where a ray enters the shape: "t" is the part of dir, from 0 to 1. False if it misses.
bool rayHits(const Body &b, V3 from, V3 dir, float &t, V3 &normal);
}
