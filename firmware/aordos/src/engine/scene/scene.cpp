#include "scene.h"

namespace engine {

// Each block begins with a line of the cache. Memory only comes in steps of 8 bytes, so there are at least 8 left behind it
static const size_t LINE = 32, BLOCK_SIZE = sizeof(Body) * Scene::BLOCK + LINE;

bool Scene::grows() {   // is there room for one more number?
  if (highest == BLOCK * MAX_BLOCKS) return false;
  Body *&b = blocks[highest / BLOCK];
  if (!b) if (void *room = take(BLOCK_SIZE)) { b = (Body *)(((uintptr_t)room + LINE - 1) & ~(uintptr_t)(LINE - 1)); *(void **)(b + BLOCK) = room; }   // what it was given is written behind the last body
  return b;
}
int Scene::add() {
  if (firstFree < 0 && !grows()) rested();
  int id = firstFree;
  if (id >= 0) firstFree = (*this)[id].root; else if (grows()) id = highest++; else return -1;
  Body &b = (*this)[id];
  b = Body();
  b.cf = IDENTITY; b.half = { 2, 0.5f, 1 }; b.radius = length(b.half);
  b.bounce = 77; b.slide = 115; b.color = { 163, 162, 165 }; b.root = id;
  b.used = b.visible = b.solid = b.touchable = b.queryable = true;
  alive++;
  return id;
}
void Scene::remove(int id) {
  still(id); Body &b = (*this)[id]; b.used = false; b.owner = nullptr; b.mover = nullptr; alive--;
  b.root = firstResting; firstResting = id; if (lastResting < 0) lastResting = id;
}
void Scene::rested() { if (firstResting < 0) return; (*this)[lastResting].root = firstFree; firstFree = firstResting; firstResting = lastResting = -1; }
void Scene::place(int id, const CF &cf) { Body &b = (*this)[id]; b.cf = cf; if (b.motion) b.motion->drawn = cf; }
Motion *Scene::motion(int id) { Body &b = (*this)[id]; if (!b.motion && (b.motion = (Motion *)take(sizeof(Motion)))) b.motion->drawn = b.cf; return b.motion; }
void Scene::still(int id) { Body &b = (*this)[id]; giveBack(b.motion, sizeof(Motion)); b.motion = nullptr; }
bool Scene::setMotion(int id, V3 v, V3 s) {
  if (!(*this)[id].motion && dot(v, v) + dot(s, s) == 0) return true;
  Motion *m = motion(id); if (!m) return false;
  m->velocity = v; m->spin = s; return true;
}
void Scene::resize(int id, V3 s) { Body &b = (*this)[id]; b.half = s * 0.5f; b.radius = length(b.half); }
void Scene::clear() {
  for (int i = 0; i < highest; i++) still(i);
  for (auto &b : blocks) if (b) { giveBack(*(void **)(b + BLOCK), BLOCK_SIZE); b = nullptr; }
  highest = alive = 0; firstFree = firstResting = lastResting = -1;
}

}
