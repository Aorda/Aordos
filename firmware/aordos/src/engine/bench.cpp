#include "bench.h"
#include <stdio.h>
#include "../hw/hw.h"
#include "render/render.h"

namespace engine {

static float hue(float h, int n) { float k = fmodf(n + h * 6, 6); return 0.95f - 0.95f * 0.75f * fmaxf(0, fminf(fminf(k, 4 - k), 1)); }

void bench(int parts, char *result, int size, bool shapes, int pace) {
  if (!render::begin()) { snprintf(result, size, "not enough fast memory"); return; }
  uint32_t total = 0, sort = 0, drawing = 0, copying = 0, longest = 0; render::Stats s;
  const int PICTURES = 100;
  hw::setPace(pace);
  {
    Scene scene;
    uint32_t seed = 7 * 2654435761u + 1;
    auto pick = [&](int a, int b) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return a + (int)(seed % (unsigned)(b - a + 1)); };
    auto block = [&](V3 p, V3 size, Rgb c) { int id = scene.add(); if (id < 0) return id; scene.place(id, at(p)); scene.resize(id, size); scene[id].color = c; return id; };
    static const Rgb PALETTE[] = { { 226, 88, 62 }, { 245, 184, 65 }, { 66, 135, 200 }, { 150, 94, 190 }, { 80, 180, 160 } };
    block({ 0, -1, 0 }, { 160, 2, 160 }, { 86, 132, 74 });
    for (int i = 1; i <= 14; i++) { float a = i / 14.0f * (float)M_PI * 1.5f; block({ cosf(a) * 22, i * 1.6f, sinf(a) * 22 }, { 6, 1, 6 }, PALETTE[i % 5]); }
    for (int i = 1; i <= parts - 27; i++) {
      int h = pick(2, 9), x = pick(-76, 76), z = pick(-76, 76);
      if (abs(x) < 30 && abs(z) < 30) x += 45;
      int w = pick(2, 5), d = pick(2, 5), id = block({ (float)x, h / 2.0f, (float)z }, { (float)w, (float)h, (float)d }, PALETTE[pick(0, 4)]);
      if (shapes && id >= 0) { scene[id].shape = (Shape)(i % SHAPES); if (i % 3 == 0) scene[id].drawn = at({ (float)x, h / 2.0f + 1, (float)z }) * angles(i * 0.3f, i * 0.7f, i * 0.2f); }
    }
    int spinner[12];
    for (int i = 0; i < 12; i++) { float h = (i + 1) / 12.0f; spinner[i] = block({ 0, i * 2.0f + 2, 0 }, { 13 - (i + 1) * 0.7f, 1, 2 }, { (uint8_t)(hue(h, 5) * 255), (uint8_t)(hue(h, 3) * 255), (uint8_t)(hue(h, 1) * 255) }); }
    scene.view.fov = 51;
    for (int f = 0; f < PICTURES; f++) {
      float t = f * 0.039f, a = 0.7f + t * 0.1f;
      for (int i = 0; i < 12; i++) scene.place(spinner[i], at({ 0, i * 2.0f + 2, 0 }) * angles(0, t * (1.15f + i * 0.15f), 0));
      scene.view.cf = lookAt({ cosf(a) * 52, 27, sinf(a) * 52 }, { 0, 9, 0 });
      hw::alive(); hw::frame();   // not counted: waiting for the screen
      uint32_t t0 = hw::micros();
      render::draw(scene);
      uint32_t t1 = hw::micros();
      hw::show3d();
      uint32_t t2 = hw::micros();
      hw::show();
      s = render::stats;
      sort += s.sortUs; drawing += s.drawUs; copying += t2 - t1; total += t2 - t0;
      if (t2 - t0 > longest) longest = t2 - t0;
    }
  }
  render::end();
  snprintf(result, size, "%d parts: %d drawn, %d faces, %lu pixels | prepare %.2f, draw %.2f, to screen %.2f, together %.2f ms (longest %.2f) | left over %u bytes",
    parts, s.drawn, s.faces, (unsigned long)s.pixels, sort / 1e3f / PICTURES, drawing / 1e3f / PICTURES, copying / 1e3f / PICTURES, total / 1e3f / PICTURES, longest / 1e3f, (unsigned)memoryUsed());
}

}
