// Tests the physics on the PC, where a mistake shows within seconds instead of after an upload. This is not a
// simulator: it only uses src/engine/physics and scene, which know nothing about Arduino.
// Run it with: powershell -ExecutionPolicy Bypass -File firmware\aordos\tests\physics\run.ps1   (needs Visual Studio with C++)
// A tower must stand still, and nothing in 12 piles of 60 falling parts may end up in the floor.
#define _USE_MATH_DEFINES
#include <stdio.h>
#include <stdlib.h>
#include "../../src/engine/physics/physics.h"
namespace hw { void *slowAlloc(size_t n) { return malloc(n); } void slowFree(void *p) { free(p); } }
#include "../../src/engine/physics/touch.h"
#include <chrono>
using namespace engine;
struct L : ContactListener { Physics *p; int fallen = 0; void contact(int, int, bool) override {} void fell(int) override { fallen++; } } l;
static int add(Scene &s, Physics &p, V3 size, CF at, bool anchored, Shape k = BOX) { int i = s.add(); s[i].shape = k; s.resize(i, size); s.place(i, at); s[i].anchored = anchored; p.added(i); return i; }
static float rnd(float a, float b) { static unsigned x = 12345; x = x * 1103515245 + 12345; return a + (b - a) * ((x >> 16 & 32767) / 32767.0f); }
int main(int argc, char **argv) {
  { Scene s; Physics p(s); p.open(); p.listener = &l;
    add(s, p, { 60, 1, 60 }, at({ 0, -0.5f, 0 }), true);
    int b[4]; for (int i = 0; i < 4; i++) b[i] = add(s, p, { 2, 2, 2 }, at({ 0, i * 2 + 1.0f, 0 }), false);
    p.arrange();
    for (int t = 0; t < 240; t++) { p.step(); if (t < 6 || t == 30 || t == 60 || t == 120 || t == 239) { printf("tower %3d:", t); for (int i : b) printf(" (%.4f %.4f %.4f|%.3f)", s[i].cf.p.x, s[i].cf.p.y, s[i].cf.p.z, length(s[i].velocity)); printf("\n"); } }
  }
  int through = 0, inside = 0;
  for (int run = 0; run < 12; run++) { Scene s; Physics p(s); p.open(); p.listener = &l; p.bottom = -1e9f;
    add(s, p, { 100, 1, 100 }, at({ 0, -0.5f, 0 }), true);
    int n = 60, id[60];
    for (int i = 0; i < n; i++) { static const Shape K[] = { BOX, BOX, BALL, CYLINDER, WEDGE, CORNER_WEDGE }; Shape k = K[i % 6]; V3 z = { rnd(1.5f, 3), rnd(1.5f, 3), rnd(1.5f, 3) }; if (k == BALL) z.x = z.y = z.z = fminf(z.x, fminf(z.y, z.z)); if (k == CYLINDER) z.y = z.z = fminf(z.y, z.z);
      CF c = at({ rnd(-6, 6), 4 + i * 1.2f, rnd(-6, 6) }) * angles((float)i, i * 2.0f, 0); id[i] = add(s, p, z, c, false, k); }
    p.arrange();
    for (int t = 0; t < 600; t++) p.step();
    int moving = 0, low = 0, off = 0; float worst = 0, worstPair = 0;
    for (int i : id) { Body &b = s[i]; V3 m; TouchPoint q[4]; if (fabsf(b.cf.p.x) > 50 || fabsf(b.cf.p.z) > 50) { off++; continue; } if (b.cf.p.y < -0.5f) low++; int c = touchPoints(b, s[0], 0.05f, m, q); for (int k = 0; k < c; k++) worst = fminf(worst, q[k].gap);
      for (int j : id) if (j < i) { c = touchPoints(b, s[j], 0, m, q); for (int k = 0; k < c; k++) worstPair = fminf(worstPair, q[k].gap); } if (!b.mover->asleep) moving++; }
    through += low; printf("pile %d: %d rolled off, %d through, %d awake, deepest in floor %.3f, in each other %.3f\n", run, off, low, moving, worst, worstPair);
  }
  printf("12 piles: %d through\n", through);
}
