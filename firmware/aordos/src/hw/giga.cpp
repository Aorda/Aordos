// Hardware layer for the Arduino GIGA R1 WiFi with the GIGA Display Shield.
#include <Arduino.h>
#include <malloc.h>
#include <mbed.h>
#include "rtx_os.h"
#include "Arduino_GigaDisplayTouch.h"
#include "Arduino_H7_Video.h"
#include "QSPIFBlockDevice.h"
#include "SDRAM.h"
#include "dsi.h"
#include "heap.h"
#include "hw.h"

static Arduino_H7_Video display(480, 800, GigaDisplayShield);
static Arduino_GigaDisplayTouch touchStart;   // only used to start the touch chip
static uint8_t touchAddress = 0;
extern "C" uint32_t __end__;   // where the fast memory for new data begins, from the linker

// ---- Crashes ----
// This note survives a restart, because it lives in a small memory bank (SRAM4) that Aordos does not use.
// Arduino reserves that bank for talking to the M4 core, so move the note if the M4 is ever used.
struct Note { uint32_t magic, crashes; char activity[24], reason[110]; uint32_t dark, kept[4]; };
static Note &note = *(Note *)0x3800F000;
static const uint32_t MAGIC = 0xA02D052A;
static char activity[24] = "starting", crashText[160];
static volatile uint32_t lastAlive = 0;
static bool safe = false;

static volatile bool noted = false;    // the note is written, but the program may still go on
static void writeNote(const char *reason) {
  note.magic = MAGIC; if (!noted) note.crashes++;
  noted = true;
  strncpy(note.activity, activity, sizeof note.activity - 1); note.activity[sizeof note.activity - 1] = 0;
  strncpy(note.reason, reason, sizeof note.reason - 1); note.reason[sizeof note.reason - 1] = 0;
  SCB_CleanDCache();
}
static void crash(const char *reason) { writeNote(reason); NVIC_SystemReset(); }
// Mbed OS calls these two when the program breaks. Without them the board would only blink red. But it calls the first one
// for mere warnings too: the network gives one whenever it has waited in vain. There is no way to tell them apart, except that
// after an error the second one follows, or nothing at all. So the reason is only noted, and alive() takes it back.
extern "C" void mbed_error_hook(const mbed_error_ctx *e) {
  if (hw::onAssert && MBED_GET_ERROR_CODE(e->error_status) == MBED_ERROR_CODE_ASSERTION_FAILED && !__get_IPSR()) {
    while (core_util_in_critical_section()) core_util_critical_section_exit();   // Mbed had switched the interrupts off
    hw::onAssert();
  }
  if ((uint32_t)e->error_status == 0x8003010D) return;   // the network has waited in vain, which is normal
  static char text[110]; const osRtxThread_t *who = (const osRtxThread_t *)osThreadGetId(); size_t n = snprintf(text, sizeof text, "error %08lx at %08lx in %s", (unsigned long)e->error_status, (unsigned long)e->error_address, who && who->name ? who->name : "?");
  if (__get_IPSR()) {   // the addresses of the program that lie on top of the stack: addr2line tells how it got there
    const uint32_t *p = (const uint32_t *)__get_PSP(), *end = who ? (const uint32_t *)((const uint8_t *)who->stack_mem + who->stack_size) : p;
    if (who && p >= (const uint32_t *)who->stack_mem) for (int k = 0; p < end && k < 6 && n + 10 < sizeof text; p++) if (*p > 0x08040000 && *p < 0x081C0000 && *p & 1) { n += snprintf(text + n, sizeof text - n, " %lx", (unsigned long)*p); k++; }
  }
  if (__get_IPSR()) crash(text);   // the processor itself has found something impossible
  writeNote(text);
}
extern "C" void mbed_die(void) { if (noted) NVIC_SystemReset(); crash("stopped by Mbed OS"); for (;;) {} }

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
void restart() { if (noted) { noted = false; note.reason[0] = 0; note.crashes--; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); } NVIC_SystemReset(); }
void setActivity(const char *what) { strncpy(activity, what, sizeof activity - 1); }
void alive() {
  lastAlive = ::millis();
  mbed::Watchdog::get_instance().kick();
  if (noted) { noted = false; note.reason[0] = 0; note.crashes--; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); }   // it was only a warning
  if (note.crashes && ::millis() > 20000) { note.crashes = 0; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); }   // running well again
}

// ---- Screen ----
bool touchWorks() { return touchAddress != 0; }
static mbed::DigitalOut &backlight() { static mbed::DigitalOut pin(PB_12, 1); return pin; }   // the pin that Arduino's own GigaDisplayBacklight uses
// The pin can only be on or off. So it is switched 250 times a second, which no eye can see
static float amount = 1; static mbed::Ticker lightOnce; static mbed::Timeout lightOff;
static void shine() {
  lightOnce.detach(); lightOff.detach(); const bool on = !note.dark;
  backlight() = on;
  if (on && amount < 1) lightOnce.attach(mbed::callback([] { backlight() = 1; lightOff.attach(mbed::callback([] { backlight() = 0; }), std::chrono::microseconds((int)(amount * 4000))); }), std::chrono::microseconds(4000));
}
void setBrightness(float a) { amount = a; shine(); }
void setLight(bool on) { note.dark = !on; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); shine(); }
bool lightOn() { return !note.dark; }
void begin() {
  readNote();
  setLight(!note.dark);
  Serial.begin(115200);
  display.begin();   // also starts the slow memory
  heap::begin((void *)dsi_getFramebufferEnd(), slowTotal());   // all of it that is behind the two screen pictures
  __HAL_RCC_DMA2D_CLK_ENABLE(); __HAL_RCC_D2SRAM1_CLK_ENABLE(); __HAL_RCC_D2SRAM2_CLK_ENABLE();
  // Arduino puts the network's buffers into the third block of this memory (see lwip_ram_heap), but does not switch it on
  __HAL_RCC_D2SRAM3_CLK_ENABLE(); __DSB();
  touchStart.begin();
  Wire1.setClock(400000);   // the library sets this too early, so it would stay at 100000
  for (uint8_t a : { 0x5D, 0x14 }) {
    Wire1.beginTransmission(a);
    if (!touchAddress && Wire1.endTransmission() == 0) touchAddress = a;
  }
}
static bool swapping = false;       // a finished picture is waiting for the next refresh
static uint32_t lastSwap = 0;       // when the last one appeared
static uint32_t willSwap = 0;       // when the waiting one will appear
static uint32_t untilRefresh() {    // microseconds. The display chip tells which line it is drawing; new pictures appear after the last visible one
  const int all = (LTDC->TWCR & 0x7FF) + 1, last = (LTDC->AWCR & 0x7FF) + 1, now = LTDC->CPSR & 0xFFFF;
  return (uint32_t)((last - now + all) % all) * REFRESH_US / all;
}
static int pace = 1;
static uint32_t waiting = 0, longest = 0;
static void waitForSwap() {
  if (!swapping) return;
  uint32_t t = ::micros();
  while (LTDC->SRCR & LTDC_SRCR_VBR) {}
  waiting += ::micros() - t; lastSwap = willSwap; swapping = false;   // not the time now: often it appeared long ago, and then the next one would come too late
}
uint32_t waited() { return waiting; }
uint16_t *frame() { waitForSwap(); return (uint16_t *)dsi_getCurrentFrameBuffer(); }
const uint16_t *shown() { return (const uint16_t *)dsi_getActiveFrameBuffer(); }
uint32_t longestCopy() { uint32_t r = longest; longest = 0; return r; }
void setPace(int refreshes) { pace = refreshes; }
void show() {
  waitForSwap();
  SCB_CleanDCache();
  // With a slower pace, let the earlier refreshes pass first
  while (pace > 1 && ::micros() - lastSwap < (pace - 1) * REFRESH_US + 1000) {}
  dsi_drawCurrentFrameBuffer(false);
  willSwap = ::micros() + untilRefresh();
  LTDC->SRCR = LTDC_SRCR_VBR;
  swapping = true; waiting = 0;
}

// ---- 3D picture (measured in prototypes/copy-test) ----
// It lives in the second fast bank, which is free as long as the M4 core is not used.
uint16_t *picture3d() { return (uint16_t *)0x30000000; }
static void blit(const void *from, uint16_t *to, int lines) {
  while (DMA2D->CR & DMA2D_CR_START) {}
  DMA2D->CR = 0; DMA2D->FGPFCCR = 2; DMA2D->OPFCCR = 2;   // plain copy, 16 bits per pixel
  DMA2D->FGMAR = (uint32_t)from; DMA2D->FGOR = 0; DMA2D->OMAR = (uint32_t)to; DMA2D->OOR = H; DMA2D->NLR = H << 16 | lines;
  DMA2D->CR = DMA2D_CR_START;
}
#pragma GCC push_options
#pragma GCC optimize("O3")
void show3d() {
  static const int LINES = 16;
  alignas(32) static uint32_t strip[2][LINES * H3];
  uint32_t began = ::micros();
  uint16_t *out = frame();
  const uint32_t *in = (const uint32_t *)picture3d();
  SCB_CleanInvalidateDCache();   // the graphics unit writes behind the processor's cache
  for (int x = 0, k = 0; x < W3; x += LINES, k ^= 1) {
    uint32_t *a = strip[k];
    for (int i = 0; i < LINES * H3 / 2; i++) { uint32_t two = *in++, lo = two & 0xFFFF, hi = two >> 16; *a++ = lo | lo << 16; *a++ = hi | hi << 16; }
    SCB_CleanDCache_by_Addr(strip[k], sizeof strip[k]);
    blit(strip[k], out + x * 2 * H, LINES);
    blit(strip[k], out + x * 2 * H + H, LINES);
  }
  while (DMA2D->CR & DMA2D_CR_START) {}
  SCB_CleanInvalidateDCache();
  began = ::micros() - began; if (began > longest) longest = began;
}
#pragma GCC pop_options

static uint32_t secondFrom = 0, secondTo = 0;   // the second half of a wide strip, still to be started
static void startCopy(uint32_t from, uint32_t to, int skip) {
  DMA2D->CR = 0; DMA2D->FGPFCCR = 2; DMA2D->OPFCCR = 2;
  DMA2D->FGMAR = from; DMA2D->FGOR = 0; DMA2D->OMAR = to; DMA2D->OOR = skip; DMA2D->NLR = H << 16 | STRIP;
  DMA2D->CR = DMA2D_CR_START;
}
void carryOn() {
  if (!secondFrom || DMA2D->CR & DMA2D_CR_START) return;
  startCopy(secondFrom, secondTo, H); secondFrom = 0;
}
static void waitForCopy() { while (secondFrom) carryOn(); while (DMA2D->CR & DMA2D_CR_START) {} }
void sendWideStrip(int k, const uint16_t *pixels) {
  uint16_t *out = frame() + k * 2 * STRIP * H;
  if (k == 0) SCB_CleanInvalidateDCache();
  __DSB();
  waitForCopy();
  startCopy((uint32_t)pixels, (uint32_t)out, H);
  secondFrom = (uint32_t)pixels; secondTo = (uint32_t)(out + H);
}
void sendStrip(int k, const uint16_t *pixels) {   // they must lie in pictureMemory() in plain mode, or not have changed since strip 0, because the cache is not cleaned for the others
  uint16_t *out = frame() + k * STRIP * H;
  if (k == 0) SCB_CleanInvalidateDCache();
  __DSB();
  waitForCopy();
  startCopy((uint32_t)pixels, (uint32_t)out, 0);
}
void finishStrips() { waitForCopy(); SCB_CleanInvalidateDCache(); }

// ---- Touch: Goodix GT911, read directly (see prototypes/touch-test) ----
int fingers(Finger out[MAX_FINGERS]) {
  if (!touchAddress) return -1;
  Wire1.beginTransmission(touchAddress);
  Wire1.write(0x81); Wire1.write(0x4E);
  if (Wire1.endTransmission() != 0) return -1;
  // The first byte says whether there is something new, and how many fingers. Reading everything every time took 1 ms
  if (Wire1.requestFrom(touchAddress, (size_t)1) < 1) return -1;
  uint8_t state = Wire1.read(), d[8 * MAX_FINGERS]; size_t n = 0;
  if (!(state & 0x80)) return -1;
  int count = min(state & 0x0F, MAX_FINGERS);
  if (count) {
    Wire1.beginTransmission(touchAddress);
    Wire1.write(0x81); Wire1.write(0x4F);
    if (Wire1.endTransmission() != 0) return -1;
    Wire1.requestFrom(touchAddress, (size_t)(8 * count));
    while (Wire1.available() && n < sizeof d) d[n++] = Wire1.read();
    if (n < (size_t)(8 * count)) return -1;   // the chip keeps it, so it comes again next time
  }
  for (int i = 0; i < count; i++) {
    const uint8_t *p = d + 8 * i;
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
double seconds() { return ticker_read_us(get_us_ticker_data()) * 1e-6; }
void sleep(uint32_t ms) { delay(ms); }
int64_t clock() { time_t t = time(nullptr); return t > 1700000000 ? t : 0; }
void setClock(int64_t seconds) { set_time((time_t)seconds); }
static mbed::Ticker ticker;
static void (*tickTask)();
static void tick() {
  // Notices a freeze before the hardware watchdog does, so there is time to write down what happened
  if (::millis() - lastAlive > 6000) {   // who was at work, and where? addr2line tells the line
    static char s[100]; const uint32_t *stack = (const uint32_t *)__get_PSP(); const char *who = osThreadGetId() ? ((osRtxThread_t *)osThreadGetId())->name : nullptr;
    snprintf(s, sizeof s, "it stopped responding (%s at %08lx, called from %08lx)", who ? who : "?", (unsigned long)stack[6], (unsigned long)stack[5]); crash(s);
  }
  tickTask();
}
void every100ms(void (*task)()) { tickTask = task; lastAlive = ::millis(); ticker.attach(mbed::callback(tick), std::chrono::milliseconds(100)); }

// ---- Memory ----
static void plainRegion(int number, uint32_t base, uint32_t from, uint32_t to) {   // 256 KB in 8 parts, of which some are switched on
  uint32_t off = 0;
  for (int i = 0; i < 8; i++) { uint32_t a = base + i * 0x8000; if (a < from || a >= to) off |= 1 << i; }
  MPU->RNR = number; MPU->RBAR = base;
  // "Write-through": reading uses the cache, writing goes to the memory at once and never fetches old data first.
  // The processor has a known fault in this mode, which can rarely make it read an old value. So only pixels go here.
  MPU->RASR = off == 255 ? 0 : 1 << MPU_RASR_XN_Pos | 3 << MPU_RASR_AP_Pos | 1 << MPU_RASR_C_Pos | off << MPU_RASR_SRD_Pos | 17 << MPU_RASR_SIZE_Pos | 1;
}
alignas(0x8000) static uint8_t pictures[0x30000];
static_assert(sizeof pictures >= PICTURE_SIZE, "too small");
void *pictureMemory() { return pictures; }
void pictureMode(bool plain) {
  uint32_t from = (uint32_t)pictures, to = plain ? from + sizeof pictures : from;
  SCB_CleanInvalidateDCache(); __DMB();
  plainRegion(6, 0x24000000, from, to); plainRegion(7, 0x24040000, from, to);   // Mbed uses the regions 0 to 3
  __DSB(); __ISB();
}
void *fastAlloc(size_t size) { return malloc(size); }
void fastFree(void *p) { free(p); }
// Arduino's own SDRAM.malloc is not used: it cut the free memory into pieces that were too small (see heap.h).
void *slowAlloc(size_t size) { return heap::take(size); }
void slowFree(void *p) { heap::giveBack(p); }
bool isSlow(const void *p) { return (uint32_t)p >= SDRAM_START_ADDRESS && (uint32_t)p < SDRAM_END_ADDRESS; }
size_t slowUsed() { return heap::used(); }
size_t slowLargest() { return heap::largest(); }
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

// ---- The second processor ----
bool secondCoreStarts() { return FLASH->OPTSR_CUR & FLASH_OPTSR_BCM4; }
void keepSecondCoreOff() {   // the same steps as cm4_kick() in Arduino's RPC library
  FLASH_OBProgramInitTypeDef o;
  o.Banks = FLASH_BANK_1;
  HAL_FLASHEx_OBGetConfig(&o);
  if (!(o.USERConfig & FLASH_OPTSR_BCM4)) return;
  o.OptionType = OPTIONBYTE_USER; o.USERType = OB_USER_BCM4; o.USERConfig = 0;
  if (HAL_FLASH_OB_Unlock() != HAL_OK || HAL_FLASH_Unlock() != HAL_OK) return;
  bool done = HAL_FLASHEx_OBProgram(&o) == HAL_OK && HAL_FLASH_OB_Launch() == HAL_OK;
  HAL_FLASH_OB_Lock(); HAL_FLASH_Lock();
  if (done) NVIC_SystemReset();
}

// ---- Tasks ----
static osThreadId_t taskThread = nullptr;
bool runWithStack(void (*task)(), size_t stackSize) {
  unsigned char *stack = (unsigned char *)slowAlloc(stackSize);
  if (!stack) return false;
  {
    rtos::Thread t(osPriorityNormal, stackSize, stack, "task");
    static void (*job)(); job = task;
    t.start([] { taskThread = rtos::ThisThread::get_id(); job(); taskThread = nullptr; });
    t.join();
  }
  slowFree(stack);
  return true;
}
static rtos::Semaphore tightGo(0), tightDone(0); static void (*tightTask)();
void runTight(void (*task)()) {
  static rtos::Thread *t = nullptr;
  if (!t) {
    t = new rtos::Thread(osPriorityNormal, 4096, (unsigned char *)tight() + TIGHT_SIZE, "tight");
    t->start([] { for (;;) { tightGo.acquire(); tightTask(); tightDone.release(); } });
  }
  tightTask = task; tightGo.release(); tightDone.acquire();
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

// ---- Storage that needs no power ----
static uint32_t storeAt(int block) { return 0x081C0000 + block * STORE_SIZE; }   // the last two sectors of the chip
bool storeRead(int block, size_t at, void *to, size_t size) {
  // If the power failed in the middle of writing, the chip notices that the data is wrong, and reading it would crash.
  // So such faults are switched off while reading, and asked for afterwards.
  uint32_t before = __get_FAULTMASK(), errors = FLASH_FLAG_DBECCERR_BANK2;
  __set_FAULTMASK(1); SCB->CCR |= SCB_CCR_BFHFNMIGN_Msk; __DSB(); __ISB();
  __HAL_FLASH_CLEAR_FLAG_BANK2(errors);
  memcpy(to, (const void *)(storeAt(block) + at), size); __DSB();
  bool damaged = __HAL_FLASH_GET_FLAG_BANK2(errors);
  __HAL_FLASH_CLEAR_FLAG_BANK2(errors); SCB->CFSR = SCB->CFSR;
  SCB->CCR &= ~SCB_CCR_BFHFNMIGN_Msk; __DSB(); __ISB(); __set_FAULTMASK(before);
  return !damaged;
}
bool storeWrite(int block, size_t at, const void *from, size_t size) {
  if (at % 32 || at + size > STORE_SIZE || HAL_FLASH_Unlock() != HAL_OK) return false;
  mbed_mpu_manager_lock_rom_write();   // Mbed protects the program memory; this lifts it until the unlock below
  bool ok = true;
  for (size_t i = 0; i < size && ok; i += 32) {
    alignas(4) uint8_t word[32]; memset(word, 0, sizeof word); memcpy(word, (const uint8_t *)from + i, min(size - i, (size_t)32));
    ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD, storeAt(block) + at + i, (uint32_t)word) == HAL_OK;
  }
  mbed_mpu_manager_unlock_rom_write();
  HAL_FLASH_Lock();
  SCB_CleanInvalidateDCache();   // the cache may still hold what was there before
  return ok && !memcmp((const void *)(storeAt(block) + at), from, size);
}
bool storeErase(int block) {
  if (HAL_FLASH_Unlock() != HAL_OK) return false;
  FLASH_EraseInitTypeDef e = {}; uint32_t bad = 0;
  e.TypeErase = FLASH_TYPEERASE_SECTORS; e.Banks = FLASH_BANK_2; e.Sector = 6 + block; e.NbSectors = 1; e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
  alive();
  bool ok = HAL_FLASHEx_Erase(&e, &bad) == HAL_OK;
  HAL_FLASH_Lock(); alive();
  SCB_CleanInvalidateDCache();
  return ok;
}

// ---- The built-in 16 MB chip (measured in prototypes/chip-test) ----
// What lies where: 0 to 1 MB Wi-Fi's files, 1 to 6 MB updates, 6 to 7 MB Arduino's settings, 7 to 14 MB ours, and a second
// copy of Wi-Fi's files at the end. These functions are the only way to the chip, and ours() is their fence.
static const uint32_t CHIP_START = 7 * 1024 * 1024;
static_assert(CHIP_START + CHIP_SIZE == 14 * 1024 * 1024, "this would reach into the part of Wi-Fi");
static bool ours(size_t at, size_t size) { return size <= CHIP_SIZE && at <= CHIP_SIZE - size; }
// Starting and reading are left to Arduino's library. Writing and erasing are done here, with the same commands: for every
// 256 bytes the library sleeps three times for a whole millisecond, though the chip (an AT25SF128A) is ready after 0.4.
struct Chip : QSPIFBlockDevice {
  Chip() : QSPIFBlockDevice(PD_11, PD_12, PE_2, PF_6, PF_10, PG_6, QSPIF_POLARITY_MODE_1, 40000000) {}
  bool send(int command, int at = -1) { return _qspi.command_transfer(command, at, nullptr, 0, nullptr, 0) == QSPI_STATUS_OK; }
  int status() { uint8_t s; return _qspi.command_transfer(0x05, -1, nullptr, 0, (char *)&s, 1) == QSPI_STATUS_OK ? s : -1; }   // bit 0: busy, bit 1: may be changed
  bool ready(uint32_t ms) {   // waits until the chip is no longer busy. False when that takes too long, or nothing answers
    for (uint32_t start = ::micros(); ; ) {
      const int s = status(); const uint32_t t = ::micros() - start;
      if (s < 0 || !(s & 1)) return s >= 0;
      if (t > ms * 1000) return false;
      if (t < 2000) delayMicroseconds(5); else delay(1);   // writing is over by then; erasing takes long, so let others work
    }
  }
  // Writes up to 256 bytes that lie in one page, or erases a block if there are none. Only this function changes the chip
  bool change(size_t at, const void *from, size_t size) {
    if (!ours(at, size) || !ready(1000) || !send(0x06) || (status() & 3) != 2) return false;
    const int place = CHIP_START + at; size_t sent = size;
    return (from ? _qspi.write(0x02, -1, place, (const char *)from, &sent) == QSPI_STATUS_OK && sent == size : send(0x20, place)) && ready(from ? 100 : 1000);
  }
};
static Chip &chip() { static Chip c; return c; }
static rtos::Mutex chipInUse;       // the task of the network reads the radio's files from the same chip
static uint32_t waitedForChip = 0;      // microseconds, all together
uint32_t chipWaited() { return waitedForChip / 1000; }
struct Alone { Alone() { if (chipInUse.trylock()) return; const uint32_t t = ::micros(); chipInUse.lock(); waitedForChip += ::micros() - t; } ~Alone() { chipInUse.unlock(); } };
static bool chipWorks = false;
bool chipBegin() {
  Alone a; if (chipWorks) return true;
  // After a sudden restart it may still be busy with erasing, and then it does not listen
  for (int i = 0; i < 12 && !chipWorks; i++) { if (i) delay(50); chipWorks = chip().init() == 0; }
  return chipWorks = chipWorks && chip().size() == 16 * 1024 * 1024 && chip().get_erase_size() == CHIP_BLOCK;
}
// If a change took too long, the chip may still be busy. It answers a read with nonsense then, and nothing would notice that
bool chipRead(size_t at, void *to, size_t size) { Alone a; return chipWorks && ours(at, size) && chip().ready(1000) && chip().read(to, CHIP_START + at, size) == 0; }
bool chipWrite(size_t at, const void *from, size_t size) {
  Alone a; if (!chipWorks || !from || !ours(at, size)) return false;
  for (const uint8_t *p = (const uint8_t *)from; size; ) {
    const size_t part = min(size, 256 - at % 256);
    if (!chip().change(at, p, part)) return false;
    at += part; p += part; size -= part;
  }
  return true;
}
bool chipErase(size_t at) { Alone a; return chipWorks && at % CHIP_BLOCK == 0 && chip().change(at, nullptr, CHIP_BLOCK); }
bool chipLook(size_t at, void *to, size_t size) { Alone a; return chipWorks && chip().ready(1000) && chip().read(to, at, size) == 0; }
void (*onAssert)() = nullptr;
void restartIn(uint32_t us) { static mbed::Timeout t; t.attach(mbed::callback([] { NVIC_SystemReset(); }), std::chrono::microseconds(us)); }
void keep(Kept what, uint32_t number) { note.kept[what] = number; SCB_CleanDCache_by_Addr((uint32_t *)&note, sizeof note); }
uint32_t kept(Kept what) { return note.kept[what]; }

// ---- Profile ----
static uint16_t *profileCounts = nullptr;
static mbed::Ticker profileTicker;
void profile(uint16_t *counts) {
  profileTicker.detach(); profileCounts = counts;
  if (counts) profileTicker.attach(mbed::callback([] {
    uint32_t at = (((uint32_t *)__get_PSP())[6] - 0x08040000) / 32;   // where the interrupted task will go on
    if (at < (uint32_t)PROFILE_SIZE && profileCounts[at] < 65535) profileCounts[at]++;
  }), std::chrono::microseconds(100));
}

// ---- USB ----
int usbRead() { return Serial.available() ? Serial.read() : -1; }
void usbWrite(const void *data, size_t size) {
  // USB sends packets of 64 bytes, and the PC only passes a message on after a shorter one. So when the size is
  // a multiple of 64, the last byte goes in a packet of its own. Without this, answers got stuck now and then.
  const uint8_t *d = (const uint8_t *)data;
  if (size && size % 64 == 0) { Serial.write(d, size - 1); Serial.write(d + size - 1, 1); } else Serial.write(d, size);
}

}
