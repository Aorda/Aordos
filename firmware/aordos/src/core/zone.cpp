#include "zone.h"
#include <time.h>
#include "../hw/hw.h"
#include "storage.h"

namespace zone {
struct Saved { int16_t minutes; uint8_t summer, chosen; };
static Saved z = { 60, 1, 0 };
void begin() { size_t n; const uint8_t *v = storage::load("!zone", "zone", n); if (v && n == sizeof z) __builtin_memcpy(&z, v, n); }

// In Europe summer time begins and ends at 1:00 UTC on the last Sunday of March and October
static bool isSummer(int64_t utc) {
  const time_t t = (time_t)utc; struct tm d; gmtime_r(&t, &d);
  if (d.tm_mon < 2 || d.tm_mon > 9) return false;
  if (d.tm_mon > 2 && d.tm_mon < 9) return true;
  const int last = 31 - (d.tm_wday + 31 - d.tm_mday) % 7;   // the day of the last Sunday; both months have 31 days
  const bool after = d.tm_mday > last || (d.tm_mday == last && d.tm_hour >= 1);
  return d.tm_mon == 2 ? after : !after;
}
static int offset(int64_t utc) { return z.minutes * 60 + (z.summer && isSummer(utc) ? 3600 : 0); }
void setUtc(int64_t utc) { hw::setClock(utc + offset(utc)); }
int64_t utc() {
  const int64_t local = hw::clock(); if (!local) return 0;
  int64_t u = local - z.minutes * 60; u -= offset(u) - z.minutes * 60;   // right except within the hour of the change
  return u;
}
void set(int minutes, bool summer) { const int64_t now = utc(); z = { (int16_t)minutes, summer, 1 }; storage::save("!zone", "zone", &z, sizeof z); if (now) setUtc(now); }
void suggest(int minutes, int64_t local) { if (!z.chosen) { const int64_t u = local - minutes * 60; z.minutes = minutes - (z.summer && isSummer(u) ? 60 : 0); } setUtc(local - minutes * 60); }
int minutes() { return z.minutes; }
bool summer() { return z.summer; }
}
