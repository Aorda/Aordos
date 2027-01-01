#include "scene.h"

namespace engine {

int Scene::add() {
  int id;
  if (free.count) id = free[--free.count];
  else {
    if (highest == BLOCK * MAX_BLOCKS) return -1;
    if (highest % BLOCK == 0 && !blocks[highest / BLOCK]) {
      blocks[highest / BLOCK] = (Body *)take(sizeof(Body) * BLOCK);
      if (!blocks[highest / BLOCK]) return -1;
    }
    id = highest++;
  }
  Body &b = (*this)[id];
  b = Body();
  b.cf = b.drawn = IDENTITY; b.half = { 2, 0.5f, 1 }; b.radius = length(b.half);
  b.bounce = 77; b.slide = 115; b.color = { 163, 162, 165 }; b.root = id;
  b.used = b.visible = b.solid = b.touchable = b.queryable = true;
  alive++;
  return id;
}
void Scene::remove(int id) { (*this)[id].used = false; alive--; free.add(id); }
void Scene::place(int id, const CF &cf) { Body &b = (*this)[id]; b.cf = b.drawn = cf; }
void Scene::resize(int id, V3 s) { Body &b = (*this)[id]; b.half = s * 0.5f; b.radius = length(b.half); }
void Scene::clear() {
  for (auto &b : blocks) { giveBack(b, sizeof(Body) * BLOCK); b = nullptr; }
  highest = alive = 0; free.clear();
}

}
