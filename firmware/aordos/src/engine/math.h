// Vectors and coordinate frames, with the same conventions as Roblox: right-handed, Y up, looking along -Z.
#pragma once
#include <math.h>

namespace engine {

struct V3 { float x, y, z; };
inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V3 operator-(V3 a) { return { -a.x, -a.y, -a.z }; }
inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline V3 &operator+=(V3 &a, V3 b) { a = a + b; return a; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length(V3 a) { return sqrtf(dot(a, a)); }
inline V3 unit(V3 a) { float l = length(a); return l > 1e-9f ? a * (1 / l) : V3{ 0, 0, 0 }; }
inline V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// Rotation (row by row, as CFrame:GetComponents returns it) and position
struct CF {
  float r[9]; V3 p;
  V3 right() const { return { r[0], r[3], r[6] }; }
  V3 up() const { return { r[1], r[4], r[7] }; }
  V3 back() const { return { r[2], r[5], r[8] }; }
};
const CF IDENTITY = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 }, { 0, 0, 0 } };

inline V3 rotate(const CF &c, V3 v) {
  return { c.r[0] * v.x + c.r[1] * v.y + c.r[2] * v.z, c.r[3] * v.x + c.r[4] * v.y + c.r[5] * v.z, c.r[6] * v.x + c.r[7] * v.y + c.r[8] * v.z };
}
inline V3 unrotate(const CF &c, V3 v) { return { dot(c.right(), v), dot(c.up(), v), dot(c.back(), v) }; }
inline V3 toWorld(const CF &c, V3 v) { return rotate(c, v) + c.p; }
inline V3 toObject(const CF &c, V3 v) { return unrotate(c, v - c.p); }
inline CF at(V3 p) { CF c = IDENTITY; c.p = p; return c; }
inline CF fromAxes(V3 x, V3 y, V3 z, V3 p) { return { { x.x, y.x, z.x, x.y, y.y, z.y, x.z, y.z, z.z }, p }; }

CF operator*(const CF &a, const CF &b);
CF inverse(const CF &c);
CF lookAt(V3 from, V3 to, V3 up = { 0, 1, 0 });
CF angles(float x, float y, float z);          // CFrame.Angles: turns around X, then Y, then Z
void toAngles(const CF &c, float &x, float &y, float &z);
CF fromAxisAngle(V3 axis, float angle);
CF mix(const CF &a, const CF &b, float t);     // in between two frames, as CFrame:Lerp
CF orthonormal(const CF &c);                   // removes rounding errors that pile up

}
