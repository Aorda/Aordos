#include "scene.h"

namespace engine {

bool Scene::grows() {   // is there room for one more number?
  if (highest == BLOCK * MAX_BLOCKS) return false;
  Body *&b = blocks[highest / BLOCK];
  if (!b) b = (Body *)take(sizeof(Body) * BLOCK);
  return b;
}
int Scene::add() {
  if (firstFree < 0 && !grows()) rested();
  int id = firstFree;
  if (id >= 0) firstFree = (*this)[id].root; else if (grows()) id = highest++; else return -1;
  Body &b = (*this)[id];
  b = Body();
  b.cf = b.drawn = IDENTITY; b.half = { 2, 0.5f, 1 }; b.radius = length(b.half);
  b.bounce = 77; b.slide = 115; b.color = { 163, 162, 165 }; b.root = id;
  b.used = b.visible = b.solid = b.touchable = b.queryable = true;
  alive++;
  return id;
}
void Scene::remove(int id) {
  Body &b = (*this)[id]; b.used = false; b.owner = nullptr; b.mover = nullptr; alive--;
  b.root = firstResting; firstResting = id; if (lastResting < 0) lastResting = id;
}
void Scene::rested() { if (firstResting < 0) return; (*this)[lastResting].root = firstFree; firstFree = firstResting; firstResting = lastResting = -1; }
void Scene::place(int id, const CF &cf) { Body &b = (*this)[id]; b.cf = b.drawn = cf; }
void Scene::resize(int id, V3 s) { Body &b = (*this)[id]; b.half = s * 0.5f; b.radius = length(b.half); }
void Scene::clear() {
  for (auto &b : blocks) { giveBack(b, sizeof(Body) * BLOCK); b = nullptr; }
  highest = alive = 0; firstFree = firstResting = lastResting = -1;
}

}
