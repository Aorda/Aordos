#include "icons.h"
#include <math.h>
#include "../engine/render/render.h"
#include "../hw/hw.h"
#include "pictures.h"

namespace icons {
using namespace engine;

static Rgb mixed(Rgb a, Rgb b, float t) { return { (uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t), (uint8_t)(a.b + (b.b - a.b) * t) }; }

static void paint(const App &app, uint16_t *out, int size) {
  Scene scene;
  Rgb tile = { (uint8_t)((app.color >> 11) * 255 / 31), (uint8_t)((app.color >> 5 & 63) * 255 / 63), (uint8_t)((app.color & 31) * 255 / 31) };
  scene.light.skyTop = mixed(tile, { 255, 255, 255 }, 0.3f); scene.light.skyBottom = mixed(tile, { 0, 0, 30 }, 0.18f);
  scene.light.sun = { 0.35f, 0.8f, 0.6f }; scene.light.ambient = { 0.55f, 0.55f, 0.6f }; scene.light.bright = { 0.55f, 0.53f, 0.48f };
  CF look = angles(0, 0.5f, 0) * angles(-0.3f, 0, 0);   // from the front, a little from the right and from above
  V3 right = look.right(), up = look.up(), low = { 1e9f, 1e9f, 1e9f }, high = { -1e9f, -1e9f, -1e9f }; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
  const float D = (float)M_PI / 180;
  for (int i = 0; i < app.partCount; i++) {
    ModelPart p = app.parts[i]; const Photo *photo = nullptr;
    if (p.photo[0]) { if (!(photo = pictures::get(p.photo))) continue; p.size = { p.size.y * photo->w / photo->h, p.size.y, 0.01f }; }
    int id = scene.add();
    if (id < 0) break;
    CF c = angles(0, 0, p.turn.z * D) * angles(p.turn.x * D, 0, 0) * angles(0, p.turn.y * D, 0); c.p = p.position;
    scene.place(id, c); scene.resize(id, p.size);
    Body &b = scene[id]; b.shape = p.shape; b.setPhoto(photo); b.color = p.color; b.glows = p.glows; b.transparency = (uint8_t)(255 - clampf(p.solid, 0, 1) * 255);
    for (int k = 0; k < 8; k++) {   // how much room the model needs
      V3 h = p.size * 0.5f, q = toWorld(c, { k & 1 ? h.x : -h.x, k & 2 ? h.y : -h.y, k & 4 ? h.z : -h.z }); float x = dot(q, right), y = dot(q, up);
      x0 = fminf(x0, x); x1 = fmaxf(x1, x); y0 = fminf(y0, y); y1 = fmaxf(y1, y);
      low = { fminf(low.x, q.x), fminf(low.y, q.y), fminf(low.z, q.z) }; high = { fmaxf(high.x, q.x), fmaxf(high.y, q.y), fmaxf(high.z, q.z) };
    }
  }
  int shadow = scene.add();   // a soft patch under the model
  if (shadow >= 0) {
    Body &b = scene[shadow]; b.shape = CYLINDER; b.color = { 0, 0, 20 }; b.glows = true; b.transparency = 185;
    scene.place(shadow, at({ (low.x + high.x) / 2, low.y - 0.05f, (low.z + high.z) / 2 }) * angles(0, 0, (float)M_PI / 2)); scene.resize(shadow, { 0.05f, (high.x - low.x) * 1.15f, (high.z - low.z) * 1.15f });
  }
  // From far away through a narrow lens, so nothing looks stretched
  float room = fmaxf(x1 - x0, y1 - y0) * 1.38f, away = 200;
  V3 middle = right * ((x0 + x1) / 2) + up * ((y0 + y1) / 2) + look.back() * dot((low + high) * 0.5f, look.back());
  look.p = middle + look.back() * away;
  scene.view.cf = look; scene.view.fov = 2 * atanf(room / 2 / away) / D;
  render::drawSmall(scene, out, size);
}

void draw(App &app, float x, float y, int size, float solid) {
  size = size < 12 ? 12 : size > LARGEST ? LARGEST : size;
  Icon *place = nullptr;
  for (Icon &i : app.icons) { if (i.pixels && i.size == size) { gfx::picture(i.pixels, size, x, y, size * 0.24f, solid); return; } if (!i.pixels && !place) place = &i; }
  if (!place) { place = &app.icons[0]; hw::slowFree(place->pixels); place->pixels = nullptr; }
  uint16_t *p = (uint16_t *)hw::slowAlloc(size * size * 2);
  if (!p) { gfx::rect(x, y, size, size, app.color, size * 0.24f); return; }   // no memory: at least the tile
  paint(app, p, size);
  place->pixels = p; place->size = size;
  gfx::picture(p, size, x, y, size * 0.24f, solid);
}
void forget(App &app) { for (Icon &i : app.icons) { hw::slowFree(i.pixels); i.pixels = nullptr; } }

}
