#include "shapes.h"

namespace engine {

static const float D = 0.70710678f;
static const V3 WEDGE_CORNERS[] = { { -1, -1, -1 }, { 1, -1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { -1, 1, 1 }, { 1, 1, 1 } };   // the slope goes up towards +Z
static Face WEDGE_FACES[] = {
  { { 0, -1, 0 }, 4, { 0, 1, 3, 2 } }, { { 0, 0, 1 }, 4, { 2, 3, 5, 4 } }, { { 0, D, -D }, 4, { 0, 4, 5, 1 } },
  { { -1, 0, 0 }, 3, { 0, 2, 4 } }, { { 1, 0, 0 }, 3, { 1, 5, 3 } } };
static const V3 CORNER_CORNERS[] = { { -1, -1, -1 }, { 1, -1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, -1 } };
static Face CORNER_FACES[] = {
  { { 0, -1, 0 }, 4, { 0, 1, 3, 2 } }, { { 1, 0, 0 }, 3, { 1, 4, 3 } }, { { 0, 0, -1 }, 3, { 0, 4, 1 } },
  { { -D, D, 0 }, 3, { 0, 2, 4 } }, { { 0, D, D }, 3, { 2, 3, 4 } } };

// Round shapes are made once, when the engine starts
static const int SIDES = 12, RINGS = 6;
static V3 cylinderCorners[SIDES * 2]; static Face cylinderFaces[SIDES + 4];
static V3 ballCorners[SIDES * (RINGS - 1) + 2]; static Face ballFaces[SIDES * RINGS];
static Mesh meshes[SHAPES];
static const int FEW_SIDES = 8, FEW_RINGS = 4;
static V3 smallCorners[FEW_SIDES * (FEW_RINGS - 1) + 2]; static Face smallFaces[FEW_SIDES * FEW_RINGS]; static Mesh small;
static void makeBall(Mesh &m, V3 *corners, Face *faces, const int SIDES, const int RINGS) {
  int n = 0, f = 0;
  corners[n++] = { 0, 1, 0 };
  for (int r = 1; r < RINGS; r++)
    for (int i = 0; i < SIDES; i++) { float v = r * (float)M_PI / RINGS, a = i * 2 * (float)M_PI / SIDES; corners[n++] = { sinf(v) * cosf(a), cosf(v), sinf(v) * sinf(a) }; }
  corners[n++] = { 0, -1, 0 };
  auto id = [&](int r, int i) { return (uint16_t)(r == 0 ? 0 : r == RINGS ? n - 1 : 1 + (r - 1) * SIDES + i % SIDES); };
  for (int r = 0; r < RINGS; r++)
    for (int i = 0; i < SIDES; i++) {
      Face &c = faces[f++];
      uint16_t a = id(r, i), b = id(r, i + 1), d = id(r + 1, i), e = id(r + 1, i + 1);
      if (r == 0) c = { {}, 3, { a, e, d } }; else if (r == RINGS - 1) c = { {}, 3, { a, b, d } }; else c = { {}, 4, { a, b, e, d } };
      V3 sum = {}; for (int k = 0; k < c.count; k++) sum += corners[c.corner[k]];
      c.normal = unit(sum);
    }
  m = { corners, n, faces, f, nullptr, nullptr };
}

// A face is only drawn when its corners go anticlockwise seen from outside. In the wrong order the renderer takes the
// outside for the inside, and the shape looks hollow ("inverted normals"). So every shape is checked once and put right.
static void turnOutwards(Mesh &m, Face *faces) {
  for (int i = 0; i < m.faceCount; i++) {
    Face &f = faces[i];
    V3 a = m.corners[f.corner[0]], n = cross(m.corners[f.corner[1]] - a, m.corners[f.corner[2]] - a);
    if (dot(f.normal, a) < 0) f.normal = -f.normal;   // all shapes lie around the middle, so outwards is away from it
    if (dot(n, f.normal) < 0) for (int j = 0, k = f.count - 1; j < k; j++, k--) { uint16_t t = f.corner[j]; f.corner[j] = f.corner[k]; f.corner[k] = t; }
  }
  m.faces = faces;
}

void findBeside(const Mesh &m, uint16_t *beside) {
  for (int i = 0; i < m.faceCount * 8; i++) beside[i] = NO_FACE;
  for (int i = 0; i < m.faceCount; i++) for (int k = 0; k < m.faces[i].count; k++) {
    if (beside[i * 8 + k] != NO_FACE) continue;
    int a = m.faces[i].corner[k], b = m.faces[i].corner[(k + 1) % m.faces[i].count];
    for (int j = i + 1; j < m.faceCount; j++) for (int l = 0; l < m.faces[j].count; l++)   // the neighbour runs along the edge the other way
      if (m.faces[j].corner[l] == b && m.faces[j].corner[(l + 1) % m.faces[j].count] == a) { beside[i * 8 + k] = j; beside[j * 8 + l] = i; }
  }
}

void prepareShapes() {
  if (meshes[WEDGE].corners) return;
  meshes[WEDGE] = { WEDGE_CORNERS, 6, WEDGE_FACES, 5, nullptr, nullptr };
  meshes[CORNER_WEDGE] = { CORNER_CORNERS, 5, CORNER_FACES, 5, nullptr, nullptr };

  // Cylinder: its axis is X, as in Roblox
  int f = 0;
  for (int i = 0; i < SIDES; i++) {
    float a = i * 2 * (float)M_PI / SIDES, m = a + (float)M_PI / SIDES;
    cylinderCorners[i] = { -1, cosf(a), sinf(a) }; cylinderCorners[i + SIDES] = { 1, cosf(a), sinf(a) };
    int j = (i + 1) % SIDES;
    cylinderFaces[f++] = { { 0, cosf(m), sinf(m) }, 4, { (uint8_t)i, (uint8_t)(i + SIDES), (uint8_t)(j + SIDES), (uint8_t)j } };
  }
  for (int end = 0; end < 2; end++) {   // each round end is two faces of 7 corners
    int o = end * SIDES;
    for (int part = 0; part < 2; part++) {
      Face &c = cylinderFaces[f++];
      c.normal = { end ? 1.0f : -1.0f, 0, 0 }; c.count = 7;
      for (int k = 0; k < 7; k++) { int i = (part * 6 + (end ? k : 6 - k)) % SIDES; c.corner[k] = o + i; }
    }
  }
  meshes[CYLINDER] = { cylinderCorners, SIDES * 2, cylinderFaces, f, nullptr, nullptr };

  makeBall(meshes[BALL], ballCorners, ballFaces, SIDES, RINGS); makeBall(small, smallCorners, smallFaces, FEW_SIDES, FEW_RINGS);
  turnOutwards(meshes[WEDGE], WEDGE_FACES); turnOutwards(meshes[CORNER_WEDGE], CORNER_FACES);
  turnOutwards(meshes[CYLINDER], cylinderFaces); turnOutwards(meshes[BALL], ballFaces); turnOutwards(small, smallFaces);
  static uint16_t beside[(5 + 5 + SIDES + 4 + SIDES * RINGS + FEW_SIDES * FEW_RINGS) * 8]; uint16_t *b = beside;
  findBeside(small, b); small.beside = b; b += small.faceCount * 8;
  for (Mesh &m : meshes) if (m.corners) { findBeside(m, b); m.beside = b; b += m.faceCount * 8; }
}
const Mesh &meshOf(Shape s) { return meshes[s]; }
const Mesh &smallBall() { return small; }

}
