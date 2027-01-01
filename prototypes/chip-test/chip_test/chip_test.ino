// What is on the GIGA's built-in 16 MB chip, and how fast can it be read? This test only reads, it never writes or erases.
#include <Arduino.h>
#include "SDRAM.h"
#include "Arduino_H7_Video.h"
#include "QSPIFBlockDevice.h"

Arduino_H7_Video Display(480, 800, GigaDisplayShield);   // the screen keeps running, because it uses the slow memory too
static QSPIFBlockDevice chip(PD_11, PD_12, PE_2, PF_6, PF_10, PG_6, QSPIF_POLARITY_MODE_1, 40000000);
static char out[80][170]; static int n = 0;
#define NOTE(...) snprintf(out[n++], 170, __VA_ARGS__)
static uint8_t *room;

void setup() {
  Serial.begin(115200); Display.begin(); SDRAM.begin(0); delay(200);
  room = (uint8_t *)SDRAM.malloc(1 << 20);
  int r = chip.init(); NOTE("init %d, size %lu KB, read %lu, program %lu, erase %lu bytes", r, (uint32_t)(chip.size() / 1024), (uint32_t)chip.get_read_size(), (uint32_t)chip.get_program_size(), (uint32_t)chip.get_erase_size());
  if (r) return;
  chip.read(room, 0, 512);
  NOTE("first bytes: %02x %02x %02x %02x %02x %02x %02x %02x, end of the first sector: %02x %02x", room[0], room[1], room[2], room[3], room[4], room[5], room[6], room[7], room[510], room[511]);
  for (int i = 0; i < 4; i++) { const uint8_t *p = room + 446 + i * 16; uint32_t from, count; memcpy(&from, p + 8, 4); memcpy(&count, p + 12, 4); NOTE("partition %d: kind %02x, from %lu, %lu sectors", i + 1, p[4], from, count); }
  uint32_t t, all = chip.size() >> 20, used = 0;
  for (uint32_t mb = 0; mb < all; mb++) {
    t = micros(); r = chip.read(room, mb << 20, 1 << 20); t = micros() - t;
    char map[17] = {}; for (int b = 0; b < 16; b++) { bool empty = true; const uint32_t *q = (const uint32_t *)(room + b * 65536); for (int i = 0; i < 16384 && empty; i++) empty = q[i] == 0xFFFFFFFF; map[b] = empty ? '.' : '#'; used += !empty; }
    char names[90] = ""; for (int i = 0; i + 32 < (1 << 20) && strlen(names) < 70; i += 32) { const uint8_t *d = room + i; if ((d[11] == 0x20 || d[11] == 0x10 || d[11] == 0x08) && d[0] >= 'A' && d[0] <= 'Z' && d[8] >= ' ' && d[8] <= 'Z' && !memcmp(d + 12, "\0", 1)) { bool ok = true; for (int k = 0; k < 11; k++) ok &= d[k] >= ' ' && d[k] < 127; if (ok) { char x[14]; snprintf(x, 14, "%.11s ", d); strcat(names, x); } } }
    NOTE("MB %2lu [%s] read %d in %lu us %s", mb, map, r, t, names);
  }
  NOTE("%lu of %lu pieces of 64 KB hold something", used, all * 16);
  for (uint32_t size : { 256u, 4096u, 16384u, 65536u }) { uint32_t sum = 0, most = 0; for (int i = 0; i < 50; i++) { uint32_t at = (i * 7919u * 4096u) % (chip.size() - size); at &= ~4095u; t = micros(); chip.read(room, at, size); t = micros() - t; sum += t; most = max(most, t); } NOTE("%5lu bytes from anywhere: %lu us, longest %lu", size, sum / 50, most); }
}
void loop() { if (Serial.available()) { while (Serial.available()) Serial.read(); for (int i = 0; i < n; i++) Serial.println(out[i]); Serial.println("END"); } delay(20); }
