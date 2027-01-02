#include "keys.h"
#include <Arduino.h>
#include <PluggableUSBHID.h>
#include "hw.h"

namespace keys {
static const uint32_t YES = 0x4B455953;
struct Keyboard : arduino::USBHID {
  Keyboard() : USBHID(false, 64, 64) {}
  const uint8_t *report_desc() override {
    static const uint8_t D[] = {
      0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,   // a keyboard, report 1
      0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,   // 8 bits: ctrl, shift, alt, win, and the same on the right
      0x75, 0x08, 0x95, 0x01, 0x81, 0x01,               // one empty byte
      0x19, 0x00, 0x29, 0x73, 0x15, 0x00, 0x25, 0x73, 0x75, 0x08, 0x95, 0x06, 0x81, 0x00, 0xC0,         // up to 6 keys
      0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x03,   // media keys, report 3
      0x19, 0x00, 0x2A, 0xFF, 0x03, 0x15, 0x00, 0x26, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00, 0xC0 };
    reportLength = sizeof D; return D;
  }
};
static Keyboard *board = nullptr;
// Mbed calls this after everything is set up and before main(), where the USB connection begins. Later nothing can be added to it.
// Arduino's own connection is there already, so it stays the first one and keeps its COM port
void plug() { if (hw::kept(hw::KEYBOARD) != YES) return; hw::keep(hw::KEYBOARD, 0); board = new Keyboard(); }

void connect() { hw::keep(hw::KEYBOARD, YES); hw::restart(); }
bool on() { return board; }
bool ready() { return board && board->ready(); }
static bool send(const uint8_t *data, int n) {
  HID_REPORT r = {}; r.length = n; memcpy(r.data, data, n);
  for (int i = 0; i < 60; i++) { if (board->send_nb(&r)) return true; hw::sleep(1); }   // a sleeping PC does not answer
  return false;
}
bool press(uint8_t modifiers, uint8_t code) {
  if (!ready()) return false;
  uint8_t r[9] = { 1, modifiers, 0, code }; if (!send(r, 9)) return false;
  hw::sleep(12); r[1] = r[3] = 0; return send(r, 9);
}
bool media(uint16_t code) {
  if (!ready()) return false;
  uint8_t r[3] = { 3, (uint8_t)code, (uint8_t)(code >> 8) }; if (!send(r, 3)) return false;
  hw::sleep(12); r[1] = r[2] = 0; return send(r, 3);
}
}
extern "C" void mbed_main() { keys::plug(); }
