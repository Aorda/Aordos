// Hardware layer. giga.cpp is the only file in Aordos that may include Arduino headers.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hw {

// Screen, lying down with the GIGA's USB ports on the left.
const int W = 800, H = 480;
void begin();              // screen, touch and USB
bool touchWorks();
uint16_t *frame();         // the picture being drawn; pixel (x, y) is frame()[x * H + H - 1 - y]. Waits until it is free
const uint16_t *shown();   // the last finished picture
void show();               // puts the drawn picture on the screen at its next refresh, without waiting for it
uint32_t waited();          // microseconds spent waiting for the screen since the last show()
uint32_t longestCopy();     // microseconds, of all show3d() since the last question
void setPace(int refreshes);        // 1 = a picture at every refresh, 2 = every second one, ...
const uint32_t REFRESH_US = 19642;  // the screen refreshes 50.9 times a second

// 3D is drawn at half size in the fastest free memory, then doubled onto the frame.
const int W3 = 400, H3 = 240;
uint16_t *picture3d();     // pixel (x, y) is picture3d()[x * H3 + H3 - 1 - y]. Waits until it is free
void show3d();             // doubles it onto the whole frame; draw 2D on top afterwards

// Touch
const int MAX_FINGERS = 5;
struct Finger { uint8_t id; int16_t x, y; };
int fingers(Finger out[MAX_FINGERS]);   // -1 = nothing new since the last call

// Time
uint32_t millis();
uint32_t micros();
double seconds();          // since the start, exact to a microsecond and without running over
void sleep(uint32_t ms);
int64_t clock();           // seconds since 1970 in local time, 0 = not set
void setClock(int64_t seconds);
void every100ms(void (*task)());        // runs in an interrupt: keep it tiny

// Memory. "Slow" is the 8 MB memory, "fast" the memory inside the chip.
void *fastAlloc(size_t size);           // nullptr when there is not enough
void fastFree(void *p);
void *slowAlloc(size_t size);
void slowFree(void *p);
bool isSlow(const void *p);
size_t slowUsed();
size_t slowTotal();
size_t slowLargest();      // the largest piece that is still in one
size_t fastFree();
size_t programSize();

// Runs a task with its own stack in slow memory and waits for it. Returns false if there is no memory.
bool runWithStack(void (*task)(), size_t stackSize);
bool inTask();             // true inside that task

// The chip has a second processor, the M4. Aordos does not use it. But a setting in the chip can make it start by
// itself, and then it takes whatever lies at 768 KB of the program memory for its own program. Aordos is larger
// than that, so the M4 would run random bytes. Switching the setting off is permanent, and restarts the GIGA.
bool secondCoreStarts();
void keepSecondCoreOff();

// The stack Aordos itself runs on
void startMain(void (*task)());
size_t mainStackSize();
size_t mainStackPeak();

// When something goes badly wrong, the GIGA restarts and Aordos can say what happened
void restart();
void alive();                           // call at least every 6 seconds, or the GIGA restarts
void setActivity(const char *what);     // what to blame if it crashes now
const char *lastCrash();                // why the GIGA restarted, or nullptr after a normal start
bool safeMode();                        // true after 3 crashes in a row right after starting

// USB connection to a PC, only used for development
int usbRead();             // -1 = nothing there
void usbWrite(const void *data, size_t size);

}
