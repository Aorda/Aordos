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
void setLight(bool on);    // the light behind the screen. It stays off through a restart, but not without power
bool lightOn();
void setBrightness(float amount);   // of that light, 0.05 to 1
void setPace(int refreshes);        // 1 = a picture at every refresh, 2 = every second one, ...
const uint32_t REFRESH_US = 19642;  // the screen refreshes 50.9 times a second

// 3D is drawn at half size in the fastest free memory, then doubled onto the frame.
const int W3 = 400, H3 = 240;
uint16_t *picture3d();     // pixel (x, y) is picture3d()[x * H3 + H3 - 1 - y]. Waits until it is free
void show3d();             // doubles it onto the whole frame; draw 2D on top afterwards

// Or 3D at full size, in upright strips. While one strip is drawn, the graphics unit already copies the one before.
const int STRIP = 100, STRIPS = W / STRIP;
void sendStrip(int k, const uint16_t *pixels);   // starts copying it onto the frame. Pixel (x, y) is pixels[(x - k * STRIP) * H + H - 1 - y]
void sendWideStrip(int k, const uint16_t *pixels);   // the same, but every column becomes two. Then 4 strips fill the frame
void carryOn();            // call this often in between: a wide strip is copied in two halves, and this starts the second
void finishStrips();       // waits for the last copy; draw 2D on top afterwards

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
const size_t PROGRAM_SPACE = 1536 * 1024;   // without Arduino's starter in front and the two blocks for storage behind
// 192 KB of fast memory that belongs to the 3D renderer for good, so that a picture can never fail for lack of one
// large free piece. What is in it only has to last for one picture, so everyone who draws in 3D shares it.
// In plain mode, writing goes past the processor's cache, which would first fetch the old pixels, and the graphics unit
// sees it at once.
const size_t PICTURE_SIZE = 192000;
void *pictureMemory();
void pictureMode(bool plain);
// 122 KB right beside the processor (DTCM), as fast as it gets. Nothing else uses it: it belongs to the 3D renderer.
const size_t TIGHT_SIZE = 122 * 1024;
inline void *tight() { return (void *)0x20000400; }   // the first bytes hold the interrupt table
void runTight(void (*task)());         // runs a task with a stack of 4 KB in that memory, and waits for it
inline void *spareBank() { return (void *)0x30000000; }   // the memory of picture3d(), for other use while no game is drawn
const size_t SPARE_SIZE = 250 * 1024;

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

// Two blocks at the end of the program memory that keep their content without power. See core/storage.
// Written in steps of 32 bytes, and every place only once until its block is erased. Erasing takes 1 to 2 seconds.
const size_t STORE_SIZE = 128 * 1024;
bool storeRead(int block, size_t at, void *to, size_t size);      // false when it was damaged by a power cut
bool storeWrite(int block, size_t at, const void *from, size_t size);
bool storeErase(int block);

// The built-in 16 MB chip. Only 7 MB of it belong to Aordos; the rest is Wi-Fi's and Arduino's. So positions count from
// the start of our part, and everything that reaches beyond it is refused. See core/files, which keeps files there.
const size_t CHIP_SIZE = 7 * 1024 * 1024, CHIP_BLOCK = 4096;
bool chipBegin();                       // false when the chip does not answer
bool chipRead(size_t at, void *to, size_t size);
bool chipWrite(size_t at, const void *from, size_t size);   // only where it was erased before. 4 KB take 7.7 ms
bool chipLook(size_t at, void *to, size_t size);   // reads anywhere on the chip, also in the parts of others: for the files of the radio, and for tests. There is nothing like it for writing
bool chipErase(size_t at);              // one block of 4 KB: about 68 ms, or 0.5 when it was empty already
uint32_t chipWaited();                  // milliseconds that were spent waiting, because the radio was reading its files from the chip
// Arduino's LittleFS stops the whole program when it finds nonsense on a damaged chip. If this is set, it is called first and may jump away
extern void (*onAssert)();
// Three numbers that survive a restart, but not without power
enum Kept { CHIP_STARTING, CHIP_HIDDEN, TRIAL, KEYBOARD };
void keep(Kept what, uint32_t number);
uint32_t kept(Kept what);
void restartIn(uint32_t us);            // for tests: suddenly, whatever the GIGA is doing then

// Finds out where the time goes: 10,000 times a second, notes which instruction the processor is at. counts[i] is for
// the 32 bytes of program from 0x08040000 + i * 32 on.
const int PROFILE_SIZE = 40000;
void profile(uint16_t *counts);         // nullptr stops it

// USB connection to a PC, only used for development
int usbRead();             // -1 = nothing there
void usbWrite(const void *data, size_t size);

}
