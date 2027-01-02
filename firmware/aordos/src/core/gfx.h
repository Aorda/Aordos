// 2D drawing with smooth edges. Coordinates start at the top left of the current area.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace gfx {

typedef uint16_t Color;
constexpr Color rgb(int r, int g, int b) { return (Color)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }

void area(int x, int y, int w, int h);   // everything is clipped to this part of the screen
// Until the next area(): draws into the 400x240 3D picture before it is enlarged. Same coordinates, but a quarter
// of the work, which is good for large see-through shapes. Text and icons are only for the full screen.
void areaIn3D();
bool isIn3D();
void clip(float x, float y, float w, float h);   // only this part of the area, until noClip() or the next area()
void noClip();
void clear(Color c);
void setAlpha(float a);                  // for everything after it: 0 = invisible, 1 = solid
void rect(float x, float y, float w, float h, Color c, float radius = 0);
void circle(float x, float y, float r, Color c);
void line(float x1, float y1, float x2, float y2, float thickness, Color c);
void house(float cx, float cy, float size, Color c, Color door);
void around(float x, float y, float r, Color c);   // everything outside of a circle
// A square picture with round corners, stored in the screen's order: pixel (x, y) is pixels[x * size + size - 1 - y]
void picture(const uint16_t *pixels, int size, float x, float y, float radius, float solid = 1);

enum Size { SMALL, NORMAL, LARGE, HUGE_DIGITS };   // the last one only has digits, ":", ".", "-"
int lineHeight(Size s);
int textWidth(const char *s, size_t n, Size size);
void text(const char *s, size_t n, float x, float y, Color c, Size size);
void text(const char *s, float x, float y, Color c, Size size);

}
