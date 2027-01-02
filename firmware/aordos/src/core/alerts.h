// Messages that appear above everything, and timers. Messages from the PC ("aordos.ps1 notify") are kept for a while.
#pragma once
#include <stdint.h>

namespace alerts {
void begin();                                            // timers go on after a restart, if the clock is set
struct Message { char text[120]; int64_t at; };          // at: local time, 0 if the clock was not set
struct Timer { int id; double due; char text[60]; };     // due: hw::seconds()
void show(const char *text, bool fromPc = false);        // for some seconds
int timer(double seconds, const char *text);             // returns its number, 0 when there are too many
bool cancel(int id);
int timers(const Timer *&list);
int messages(const Message *&list);                      // the newest first
bool step(float dt);                                     // true: something just happened that should light up the screen
bool visible();
bool touch(int x, int y);                                // true: the finger took the message away
void draw();
}
