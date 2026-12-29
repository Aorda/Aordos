// Faces of the basic shapes, in a cube from -1 to 1. Corners go anticlockwise seen from outside.
#pragma once
#include "../math.h"
#include "../scene/scene.h"

namespace engine {
struct Face { V3 normal; uint8_t count, corner[8]; };
struct Mesh { const V3 *corners; int cornerCount; const Face *faces; int faceCount; };
const Mesh &meshOf(Shape shape);   // not for BOX, which has its own faster way
void prepareShapes();
}
