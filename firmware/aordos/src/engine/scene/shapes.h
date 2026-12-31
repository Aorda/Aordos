// Faces of the basic shapes, in a cube from -1 to 1. Corners go anticlockwise seen from outside.
#pragma once
#include "../math.h"
#include "scene.h"

namespace engine {
struct Face { V3 normal; uint8_t count; uint16_t corner[8]; };
struct Mesh {
  const V3 *corners; int cornerCount; const Face *faces; int faceCount;
  const uint16_t *beside;   // for every face, 8 entries: the face on the other side of each edge, or NO_FACE
  const Rgb *colors;        // one per face, or nullptr to use the colour of the part
};
const uint16_t NO_FACE = 0xFFFF;
const int MAX_CORNERS = 700;     // of one mesh
void findBeside(const Mesh &m, uint16_t *beside);   // fills 8 entries per face
const Mesh &meshOf(Shape shape);   // not for BOX, which has its own faster way
const Mesh &smallBall();           // a ball with half as many faces, for when it is only a few pixels large
void prepareShapes();
}
