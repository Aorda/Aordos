// Which way of bringing a 400x240 picture to the 800x480 screen is fastest?
// Every way doubles the picture in both directions. The screen keeps running, because it uses the same memory.
#include <Arduino.h>
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "dsi.h"
#pragma GCC optimize("O3")

Arduino_H7_Video Display(480, 800, GigaDisplayShield);
static const int W = 400, H = 240;
static uint16_t *const pic = (uint16_t *)0x30000000;   // second fast bank
alignas(32) static uint16_t strip[2][16 * 480];        // two strips of 16 doubled lines
static char results[12][120]; static int n = 0;

static void note(const char *name, uint32_t total, uint32_t busy) { snprintf(results[n++], 120, "%-58s %5lu us, processor busy %5lu us", name, total, busy); }

// Today: the picture is stored row by row, the screen wants columns
static void rowsToColumns(uint16_t *out) {
  for (int x = 0; x < W; x++) {
    const uint16_t *s = pic + x + (H - 1) * W; uint32_t *a = (uint32_t *)(out + x * 2 * 480), *b = a + 240;
    for (int y = 0; y < H; y++) { uint32_t c = *s; s -= W; c |= c << 16; a[y] = c; b[y] = c; }
  }
}
// The picture is already stored the way the screen wants it
static inline void doubleLine(const uint16_t *s, uint32_t *a) {
  const uint32_t *q = (const uint32_t *)s;
  for (int i = 0; i < H / 2; i++) { uint32_t two = *q++, lo = two & 0xFFFF, hi = two >> 16; *a++ = lo | lo << 16; *a++ = hi | hi << 16; }
}
static void sameOrder(uint16_t *out) {
  for (int x = 0; x < W; x++) { uint32_t *a = (uint32_t *)(out + x * 960); doubleLine(pic + x * H, a); doubleLine(pic + x * H, a + 240); }
}
static void sameOrderCopy(uint16_t *out) {
  for (int x = 0; x < W; x++) { doubleLine(pic + x * H, (uint32_t *)strip[0]); memcpy(out + x * 960, strip[0], 960); memcpy(out + x * 960 + 480, strip[0], 960); }
}
static void blit(const void *src, void *dst, int lines, int skip) {
  DMA2D->CR = 0; DMA2D->FGPFCCR = 2; DMA2D->OPFCCR = 2;   // copy, 16 bits per pixel
  DMA2D->FGMAR = (uint32_t)src; DMA2D->FGOR = 0; DMA2D->OMAR = (uint32_t)dst; DMA2D->OOR = skip; DMA2D->NLR = 480 << 16 | lines;
  DMA2D->CR = DMA2D_CR_START;
}
static uint32_t waited;
static void waitBlit() { uint32_t t = micros(); while (DMA2D->CR & DMA2D_CR_START) {} waited += micros() - t; }
static void strips(uint16_t *out) {
  waited = 0;
  for (int x = 0, k = 0; x < W; x += 16, k ^= 1) {
    for (int i = 0; i < 16; i++) doubleLine(pic + (x + i) * H, (uint32_t *)(strip[k] + i * 480));
    SCB_CleanDCache_by_Addr((uint32_t *)strip[k], sizeof strip[k]);
    waitBlit(); blit(strip[k], out + x * 960, 16, 480);
    waitBlit(); blit(strip[k], out + x * 960 + 480, 16, 480);
  }
  waitBlit();
}
static void fill(uint16_t *out) {
  DMA2D->CR = 0; DMA2D->OPFCCR = 2; DMA2D->OCOLR = 0x1234; DMA2D->OMAR = (uint32_t)out; DMA2D->OOR = 0; DMA2D->NLR = 480 << 16 | 800; DMA2D->CR = 3 << 16 | DMA2D_CR_START;
}

void setup() {
  __HAL_RCC_D2SRAM1_CLK_ENABLE(); __HAL_RCC_D2SRAM2_CLK_ENABLE();
  Serial.begin(115200); Display.begin(); __HAL_RCC_DMA2D_CLK_ENABLE(); delay(500);
  uint16_t *out = (uint16_t *)dsi_getCurrentFrameBuffer(); uint32_t t;
  for (int i = 0; i < W * H; i++) pic[i] = i * 7;
#define TIME(name, code) { SCB_CleanInvalidateDCache(); t = micros(); for (int r = 0; r < 10; r++) { code; } SCB_CleanDCache(); t = (micros() - t) / 10; note(name, t, t); }
  TIME("row by row picture, turned while copying (today)", rowsToColumns(out));
  TIME("picture in screen order, processor writes twice", sameOrder(out));
  TIME("picture in screen order, doubled line copied twice", sameOrderCopy(out));
  { SCB_CleanInvalidateDCache(); uint32_t w = 0; t = micros(); for (int r = 0; r < 10; r++) { strips(out); w += waited; } t = (micros() - t) / 10; note("picture in screen order, graphics unit copies strips", t, t - w / 10); }
  SCB_CleanInvalidateDCache();
  { uint32_t good = 0; for (int x = 0; x < W; x++) for (int y = 0; y < H; y++) { uint16_t c = pic[x * H + y]; uint16_t *p = out + x * 960 + y * 2; good += p[0] == c && p[1] == c && p[480] == c && p[481] == c; } snprintf(results[n++], 120, "strips correct: %lu of %d pixels", good, W * H); }
  TIME("fill the whole screen, processor", { uint32_t *q = (uint32_t *)out; for (int i = 0; i < 192000; i++) q[i] = 0x12341234; });
  t = micros(); for (int r = 0; r < 10; r++) { fill(out); while (DMA2D->CR & DMA2D_CR_START) {} } t = (micros() - t) / 10; note("fill the whole screen, graphics unit", t, 0);
  { uint32_t a = micros(); for (int r = 0; r < 20; r++) { LTDC->SRCR = LTDC_SRCR_VBR; while (LTDC->SRCR & LTDC_SRCR_VBR) {} } snprintf(results[n++], 120, "one screen refresh: %lu us", (micros() - a) / 20); }
}
void loop() { Serial.println("--- copy test"); for (int i = 0; i < n; i++) Serial.println(results[i]); delay(2000); }
