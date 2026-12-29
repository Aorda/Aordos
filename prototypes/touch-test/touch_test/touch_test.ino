// Touch test for the Arduino GIGA R1 WiFi + GIGA Display Shield.
// Part 1: tap five targets, one after the other. This checks the positions.
// Part 2: free play. A coloured circle with a cross follows each finger, up to five.
// Red screen: the touch chip does not answer.
// The results are repeated over USB every two seconds (115200), so the PC can read them at any time.
#include "Arduino_H7_Video.h"
#include "dsi.h"
#include "Arduino_GigaDisplayTouch.h"

// The panel itself is upright, 480x800. Aordos uses it lying down, 800x480,
// with the GIGA's USB ports on the left: panel x = 479 - y, panel y = x.
static const int PW = 480, PH = 800, SW = 800, SH = 480;
static const int MAX_FINGERS = 5;

Arduino_H7_Video Display(PW, PH, GigaDisplayShield);
Arduino_GigaDisplayTouch touchStart;   // only used to start the touch chip

// ---- Touch chip (Goodix GT911), read directly ----
// Arduino's library returns 0 both for "no fingers" and for "nothing new yet".
// Here those two stay apart, otherwise a held finger would seem to flicker.
struct Finger { uint8_t id; int px, py, size; };
static Finger fingers[MAX_FINGERS];
static int fingerCount = 0;
static uint8_t chipAddress = 0;        // 0 = not found
static bool libraryStarted = false;

static bool readChip(uint8_t address, uint16_t reg, uint8_t *data, int len) {
  Wire1.beginTransmission(address);
  Wire1.write(reg >> 8);
  Wire1.write(reg & 0xFF);
  if (Wire1.endTransmission() != 0) return false;
  Wire1.requestFrom(address, (size_t)len);
  int n = 0;
  while (Wire1.available() && n < len) data[n++] = Wire1.read();
  return n == len;
}

// Returns true when the chip had a new reading.
static bool updateFingers() {
  uint8_t d[1 + 8 * MAX_FINGERS];
  if (!chipAddress || !readChip(chipAddress, 0x814E, d, sizeof d) || !(d[0] & 0x80)) return false;
  fingerCount = min(d[0] & 0x0F, MAX_FINGERS);
  for (int i = 0; i < fingerCount; i++) {
    const uint8_t *p = d + 1 + 8 * i;
    fingers[i] = { p[0], p[1] | p[2] << 8, p[3] | p[4] << 8, p[5] | p[6] << 8 };
  }
  Wire1.beginTransmission(chipAddress);  // tell the chip we have read it
  Wire1.write(0x81); Wire1.write(0x4E); Wire1.write(0);
  Wire1.endTransmission();
  return true;
}

// ---- Drawing, in lying-down coordinates ----
static uint16_t *fb;
static uint16_t rgb(int r, int g, int b) { return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; }
static void rect(int x, int y, int w, int h, uint16_t c) {
  int x0 = max(x, 0), x1 = min(x + w, SW), y0 = max(y, 0), y1 = min(y + h, SH);
  for (int sx = x0; sx < x1; sx++) {
    uint16_t *row = fb + sx * PW;
    for (int sy = y0; sy < y1; sy++) row[PW - 1 - sy] = c;
  }
}
static void ring(int cx, int cy, int outer, int inner, uint16_t c) {
  for (int y = -outer; y <= outer; y++)
    for (int x = -outer; x <= outer; x++) {
      int d = x * x + y * y, sx = cx + x, sy = cy + y;
      if (d <= outer * outer && d >= inner * inner && sx >= 0 && sx < SW && sy >= 0 && sy < SH)
        fb[sx * PW + PW - 1 - sy] = c;
    }
}
static void beginPicture(uint16_t c) {
  fb = (uint16_t *)dsi_getCurrentFrameBuffer();
  for (int i = 0; i < PW * PH; i++) fb[i] = c;
}
static void endPicture() { SCB_CleanDCache(); dsi_drawCurrentFrameBuffer(); }

// ---- The test ----
static const int TARGETS = 5;
static const int target[TARGETS][2] = { {80, 80}, {720, 80}, {720, 400}, {80, 400}, {400, 240} };
static int measured[TARGETS][2], done = 0;
static bool waitForRelease = false;
static long sumX = 0, sumY = 0; static int samples = 0;

static int mostFingers = 0, minX = 9999, maxX = -1, minY = 9999, maxY = -1;
static uint32_t readings = 0, outside = 0;
static char chipInfo[160] = "touch chip not found";

static void report() {
  Serial.println("--- touch test");
  Serial.println(chipInfo);
  for (int i = 0; i < done; i++) {
    Serial.print("target "); Serial.print(i + 1);
    Serial.print(": shown at "); Serial.print(target[i][0]); Serial.print(","); Serial.print(target[i][1]);
    Serial.print("  touched at "); Serial.print(measured[i][0]); Serial.print(","); Serial.print(measured[i][1]);
    Serial.print("  off by "); Serial.print(measured[i][0] - target[i][0]); Serial.print(","); Serial.println(measured[i][1] - target[i][1]);
  }
  Serial.print("targets "); Serial.print(done); Serial.print("/"); Serial.print(TARGETS);
  Serial.print(" | most fingers at once "); Serial.print(mostFingers);
  Serial.print(" | readings "); Serial.print(readings);
  Serial.print(" | outside the screen "); Serial.print(outside);
  if (maxX >= 0) {
    Serial.print(" | x "); Serial.print(minX); Serial.print("-"); Serial.print(maxX);
    Serial.print(", y "); Serial.print(minY); Serial.print("-"); Serial.print(maxY);
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  Display.begin();
  libraryStarted = touchStart.begin();
  uint8_t id[6], cfg[7];
  for (uint8_t a : { 0x5D, 0x14 })      // the chip can sit at either address
    if (!chipAddress && readChip(a, 0x8140, id, sizeof id)) chipAddress = a;
  if (chipAddress) {
    bool ok = readChip(chipAddress, 0x8047, cfg, sizeof cfg);
    snprintf(chipInfo, sizeof chipInfo,
             "chip GT%c%c%c%c firmware 0x%02X%02X at 0x%02X | library start %s | config %s version %d, size %dx%d, max fingers %d, switches 0x%02X",
             id[0], id[1], id[2], id[3] ? id[3] : ' ', id[5], id[4], chipAddress, libraryStarted ? "ok" : "FAILED", ok ? "ok" : "FAILED",
             cfg[0], cfg[1] | cfg[2] << 8, cfg[3] | cfg[4] << 8, cfg[5] & 0x0F, cfg[6]);
  }
}

void loop() {
  static uint32_t lastReport = 0;
  if (updateFingers()) {
    if (fingerCount) readings++;
    mostFingers = max(mostFingers, fingerCount);
    for (int i = 0; i < fingerCount; i++) {
      int x = fingers[i].py, y = PW - 1 - fingers[i].px;
      if (x < 0 || x >= SW || y < 0 || y >= SH) outside++;
      minX = min(minX, x); maxX = max(maxX, x); minY = min(minY, y); maxY = max(maxY, y);
    }
    if (done < TARGETS) {
      if (!fingerCount) { waitForRelease = false; samples = 0; sumX = sumY = 0; }
      else if (!waitForRelease) {
        sumX += fingers[0].py; sumY += PW - 1 - fingers[0].px;
        if (++samples == 4) {
          measured[done][0] = sumX / samples; measured[done][1] = sumY / samples;
          done++; waitForRelease = true;
        }
      }
    }
  }

  static const uint16_t colours[MAX_FINGERS] = { rgb(240, 90, 60), rgb(250, 190, 60), rgb(80, 200, 120), rgb(80, 150, 240), rgb(200, 110, 230) };
  if (!chipAddress) beginPicture(rgb(150, 0, 0));
  else if (done < TARGETS) {
    beginPicture(rgb(16, 18, 28));
    ring(target[done][0], target[done][1], 50, 42, rgb(255, 255, 255));
    ring(target[done][0], target[done][1], 8, 0, rgb(250, 190, 60));
  } else {
    beginPicture(rgb(10, 40, 30));
    for (int i = 0; i < fingerCount; i++) {
      int x = fingers[i].py, y = PW - 1 - fingers[i].px;
      uint16_t c = colours[fingers[i].id % MAX_FINGERS];
      rect(0, y - 1, SW, 3, c);
      rect(x - 1, 0, 3, SH, c);
      ring(x, y, 65, 0, c);
    }
  }
  endPicture();

  if (millis() - lastReport > 2000) { lastReport = millis(); report(); }
}
