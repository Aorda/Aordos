#include "events.h"
#include "../hw/hw.h"

namespace events {

static const int SIZE = 64;
static Event queue[SIZE];
static int head = 0, waiting = 0;

void push(const Event &e) {
  if (waiting == SIZE) return;
  queue[(head + waiting++) % SIZE] = e;
}
bool pop(Event &e) {
  if (!waiting) return false;
  e = queue[head]; head = (head + 1) % SIZE; waiting--;
  return true;
}

static struct { bool down; int id, x, y; } slots[hw::MAX_FINGERS];

static void set(int slot, int id, int x, int y, bool down) {
  auto &s = slots[slot];
  Event e = {};
  e.finger = slot; e.x = x; e.y = y;
  if (down && !s.down) e.kind = Event::TOUCH_DOWN;
  else if (down && (x != s.x || y != s.y)) e.kind = Event::TOUCH_MOVE;
  else if (!down && s.down) e.kind = Event::TOUCH_UP;
  else return;
  s.down = down; s.id = id; s.x = x; s.y = y;
  push(e);
}

static hw::Finger pretended; static uint32_t pretendUntil = 0;
void pretend(int x, int y) { pretended = { 1, (int16_t)x, (int16_t)y }; pretendUntil = hw::millis() + 200; }

bool pollTouch() {
  hw::Finger f[hw::MAX_FINGERS];
  int n = hw::fingers(f);
  if (pretendUntil) { n = 0; if ((int32_t)(pretendUntil - hw::millis()) > 0) { f[0] = pretended; n = 1; } else pretendUntil = 0; }
  if (n < 0) return false;
  bool seen[hw::MAX_FINGERS] = {};
  int free;
  for (int i = 0; i < n; i++) {   // fingers we already know
    for (int s = 0; s < hw::MAX_FINGERS; s++)
      if (slots[s].down && slots[s].id == f[i].id && !seen[s]) { seen[s] = true; set(s, f[i].id, f[i].x, f[i].y, true); f[i].id = 255; break; }
  }
  for (int s = 0; s < hw::MAX_FINGERS; s++)   // fingers that left; injected ones have id 100 and up
    if (slots[s].down && !seen[s] && slots[s].id < 100) set(s, 0, slots[s].x, slots[s].y, false);
  for (int i = 0; i < n; i++) {   // new fingers take the first free place
    if (f[i].id == 255) continue;
    for (free = 0; free < hw::MAX_FINGERS && (slots[free].down || seen[free]); free++) {}
    if (free < hw::MAX_FINGERS) { seen[free] = true; set(free, f[i].id, f[i].x, f[i].y, true); }
  }
  return n > 0;
}

void inject(int finger, int x, int y, bool down) {
  if (finger < 0 || finger >= hw::MAX_FINGERS) return;
  set(finger, 100 + finger, down ? x : slots[finger].x, down ? y : slots[finger].y, down);
}

}
