// Hardware layer for the Arduino GIGA R1 WiFi with the GIGA Display Shield.
#include <Arduino.h>
#include <malloc.h>
#include <mbed.h>
#include "Arduino_GigaDisplayTouch.h"
#include "Arduino_H7_Video.h"
#include "SDRAM.h"
#include "dsi.h"
#include "hw.h"

static Arduino_H7_Video display(480, 800, GigaDisplayShield);
static Arduino_GigaDisplayTouch touchStart;   // only used to start the touch chip
static uint8_t touchAddress = 0;
extern "C" uint32_t __end__;   // where the fast memory for new data begins, from the linker

// ---- Crashes ----
// This note survives a restart, because it lives in a small memory bank (SRAM4) that Aordos does not use.
// Arduino reserves that bank for talking to the M4 core, so move the note if the M4 is ever used.
struct Note { uint32_t magic, crashes; char activity[24], reason[72]; };
static Note &note = *(Note *)0x3800F000;
static const uint32_t MAGIC = 0xA02D0526;
static char activity[24] = "starting", crashText[120];
static volatile uint32_t lastAlive = 0;
static bool safe = false;

static void crash(const char *reason) {
  note.magic = MAGIC; note.crashes++;
  strncpy(note.activity, activity, sizeof note.activity - 1); note.activity[sizeof note.activity - 1] = 0;
  strncpy(note.reason, reason, sizeof note.reason - 1); note.reason[sizeof note.reason - 1] = 0;
  SCB_CleanDCache();
  NVIC_SystemReset();
}
// Mbed OS calls these two when the program breaks. Without them the board would only blink red.
extern "C" void mbed_error_hook(const mbed_error_ctx *e) {
  static char text[72];
  snprintf(text, sizeof text, "error %08lx at %08lx", (unsigned long)e->error_status, (unsigned long)e->error_address);
  crash(text);
}
extern "C" void mbed_die(void) { crash("stopped by Mbed OS"); for (;;) {} }

namespace hw {

static void readNote() {
  bool crashed = note.magic == MAGIC && note.reason[0];
  if (note.magic != MAGIC) { memset(&note, 0, sizeof note); note.magic = MAGIC; }
  if (crashed) snprintf(crashText, sizeof crashText, "%s: %s", note.activity, note.reason); else note.crashes = 0;
  safe = note.crashes >= 3;
  if (safe) note.crashes = 0;
  note.reason[0] = 0;
  SCB_CleanDCache();
}
const char *lastCrash() { return crashText[0] ? crashText : nullptr; }
bool safeMode() { return safe; }
void restart() { NVIC_SystemReset(); }
void setActivity(const char *what) { strncpy(activity, what, sizeof activity - 1); }
void alive() {
  lastAlive = ::millis();
  mbed::Watchdog::get_instance().kick();
  if (note.crashes && ::millis() > 20000) { note.crashes = 0; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); }   // running well again
}

// ---- Screen ----
bool touchWorks() { return touchAddress != 0; }
void begin() {
  readNote();
  Serial.begin(115200);
  display.begin();   // also starts the slow memory, right behind the two screen pictures
  touchStart.begin();
  for (uint8_t a : { 0x5D, 0x14 }) {
    Wire1.beginTransmission(a);
    if (!touchAddress && Wire1.endTransmission() == 0) touchAddress = a;
  }
}
uint16_t *frame() { return (uint16_t *)dsi_getCurrentFrameBuffer(); }
const uint16_t *shown() { return (const uint16_t *)dsi_getActiveFrameBuffer(); }
void show() { SCB_CleanDCache(); dsi_drawCurrentFrameBuffer(); }

// ---- Touch: Goodix GT911, read directly (see prototypes/touch-test) ----
int fingers(Finger out[MAX_FINGERS]) {
  if (!touchAddress) return -1;
  Wire1.beginTransmission(touchAddress);
  Wire1.write(0x81); Wire1.write(0x4E);
  if (Wire1.endTransmission() != 0) return -1;
  uint8_t d[1 + 8 * MAX_FINGERS]; size_t n = 0;
  Wire1.requestFrom(touchAddress, sizeof d);
  while (Wire1.available() && n < sizeof d) d[n++] = Wire1.read();
  if (n < sizeof d || !(d[0] & 0x80)) return -1;
  int count = min(d[0] & 0x0F, MAX_FINGERS);
  for (int i = 0; i < count; i++) {
    const uint8_t *p = d + 1 + 8 * i;
    out[i].id = p[0];
    out[i].x = constrain(p[3] | p[4] << 8, 0, W - 1);
    out[i].y = constrain(H - 1 - (p[1] | p[2] << 8), 0, H - 1);
  }
  Wire1.beginTransmission(touchAddress);   // tell the chip we have read it
  Wire1.write(0x81); Wire1.write(0x4E); Wire1.write(0);
  Wire1.endTransmission();
  return count;
}

// ---- Time ----
uint32_t millis() { return ::millis(); }
uint32_t micros() { return ::micros(); }
void sleep(uint32_t ms) { delay(ms); }
int64_t clock() { time_t t = time(nullptr); return t > 1700000000 ? t : 0; }
void setClock(int64_t seconds) { set_time((time_t)seconds); }
static mbed::Ticker ticker;
static void (*tickTask)();
static void tick() {
  // Notices a freeze before the hardware watchdog does, so there is time to write down what happened
  if (::millis() - lastAlive > 6000) crash("it stopped responding");
  tickTask();
}
void every100ms(void (*task)()) { tickTask = task; lastAlive = ::millis(); ticker.attach(mbed::callback(tick), std::chrono::milliseconds(100)); }

// ---- Memory ----
static size_t used = 0;
void *slowAlloc(size_t size) {
  size_t *p = (size_t *)SDRAM.malloc(size + 8);
  if (!p) return nullptr;
  p[0] = size; used += size;
  return p + 2;
}
void slowFree(void *p) {
  if (!p) return;
  size_t *q = (size_t *)p - 2;
  used -= q[0];
  SDRAM.free(q);
}
bool isSlow(const void *p) { return (uint32_t)p >= SDRAM_START_ADDRESS && (uint32_t)p < SDRAM_END_ADDRESS; }
size_t slowUsed() { return used; }
size_t slowTotal() { return SDRAM_END_ADDRESS - dsi_getFramebufferEnd(); }
size_t fastFree() {
  mbed_stats_heap_t heap; mbed_stats_heap_get(&heap);
  struct mallinfo m = mallinfo();
  size_t total = heap.reserved_size ? heap.reserved_size : 0x24080000 - (uint32_t)&__end__;
  return total - m.uordblks;
}
size_t programSize() {
  return (uint32_t)&__etext - 0x08040000 + ((uint32_t)&__data_end__ - (uint32_t)&__data_start__);
}

// ---- Tasks ----
static osThreadId_t taskThread = nullptr;
bool runWithStack(void (*task)(), size_t stackSize) {
  unsigned char *stack = (unsigned char *)SDRAM.malloc(stackSize);
  if (!stack) return false;
  {
    rtos::Thread t(osPriorityNormal, stackSize, stack, "task");
    static void (*job)(); job = task;
    t.start([] { taskThread = rtos::ThisThread::get_id(); job(); taskThread = nullptr; });
    t.join();
  }
  SDRAM.free(stack);
  return true;
}
bool inTask() { return taskThread && rtos::ThisThread::get_id() == taskThread; }

// Luau may nest 200 calls through C++, for example string.gsub inside string.gsub. That needs far more
// than the 32 KB Arduino gives, so this stack is big and lives in slow memory.
static const size_t MAIN_STACK = 512 * 1024;
static unsigned char *mainStack;
static void (*mainTask)();
void startMain(void (*task)()) {
  mainTask = task;
  mainStack = (unsigned char *)slowAlloc(MAIN_STACK);
  mbed::Watchdog::get_instance().start(8000);
  static rtos::Thread t(osPriorityNormal, MAIN_STACK, mainStack, "aordos");
  t.start([] {
    unsigned char here;   // paint the unused part, so the deepest use can be measured
    memset(mainStack + 16, 0xA5, &here - mainStack - 16 - 512);
    mainTask();
  });
}
size_t mainStackSize() { return MAIN_STACK; }
size_t mainStackPeak() {
  size_t i = 16;
  while (i < MAIN_STACK && mainStack[i] == 0xA5) i++;
  return MAIN_STACK - i;
}

// ---- USB ----
int usbRead() { return Serial.available() ? Serial.read() : -1; }
void usbWrite(const void *data, size_t size) { Serial.write((const uint8_t *)data, size); }

}
