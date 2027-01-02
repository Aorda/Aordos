#include "keys_api.h"
#include <Luau.h>
#include <string.h>
#include "../hw/keys.h"
#include "../hw/hw.h"
#include "../hw/net.h"
#include "apps.h"
#include "storage.h"

namespace keys_api {
struct Name { const char *name; uint16_t code; };
static const Name KEYS[] = { { "enter", 0x28 }, { "escape", 0x29 }, { "esc", 0x29 }, { "backspace", 0x2A }, { "tab", 0x2B }, { "space", 0x2C }, { "-", 0x2D }, { "=", 0x2E }, { "[", 0x2F }, { "]", 0x30 }, { "\\", 0x31 }, { ";", 0x33 }, { "'", 0x34 },
  { "`", 0x35 }, { ",", 0x36 }, { ".", 0x37 }, { "/", 0x38 }, { "print", 0x46 }, { "insert", 0x49 }, { "home", 0x4A }, { "pageup", 0x4B }, { "delete", 0x4C }, { "del", 0x4C }, { "end", 0x4D }, { "pagedown", 0x4E }, { "right", 0x4F }, { "left", 0x50 }, { "down", 0x51 }, { "up", 0x52 } };
static const Name MEDIA[] = { { "louder", 0xE9 }, { "quieter", 0xEA }, { "mute", 0xE2 }, { "play", 0xCD }, { "next", 0xB5 }, { "previous", 0xB6 } };
static const Name MODIFIERS[] = { { "ctrl", 1 }, { "shift", 2 }, { "alt", 4 }, { "win", 8 }, { "cmd", 8 }, { "altgr", 64 } };

// "ctrl+shift+s" -> which keys. Returns what is wrong, or nullptr
static const char *read(const char *s, uint8_t &modifiers, uint16_t &code, bool &media) {
  modifiers = 0; code = 0; media = false;
  for (;;) {
    char w[12]; int n = 0; while (*s == ' ') s++;
    while (*s && *s != ' ' && (*s != '+' || !n)) { if (n < 11) w[n++] = *s >= 'A' && *s <= 'Z' ? *s + 32 : *s; s++; }
    w[n] = 0; while (*s == ' ') s++;
    if (*s == '+') {
      s++; const Name *m = nullptr; for (const Name &x : MODIFIERS) if (!strcmp(x.name, w)) m = &x;
      if (!m) return "Before a + there can only be ctrl, shift, alt, altgr or win";
      modifiers |= m->code; continue;
    }
    if (*s) return "Put a + between the keys";
    if (n == 1 && w[0] >= 'a' && w[0] <= 'z') code = 4 + w[0] - 'a'; else if (n == 1 && w[0] >= '1' && w[0] <= '9') code = 0x1E + w[0] - '1'; else if (!strcmp(w, "0")) code = 0x27;
    else if (w[0] == 'f' && n > 1 && n < 4 && w[1] >= '1' && w[1] <= '9' && (n == 2 || (w[2] >= '0' && w[2] <= '9'))) { const int k = n == 2 ? w[1] - '0' : (w[1] - '0') * 10 + w[2] - '0'; if (k <= 12) code = 0x39 + k; else if (k <= 24) code = 0x68 + k - 13; }
    for (const Name &x : KEYS) if (!strcmp(x.name, w)) code = x.code;
    for (const Name &x : MEDIA) if (!strcmp(x.name, w)) { code = x.code; media = true; }
    if (!code) for (const Name &x : MODIFIERS) if (!strcmp(x.name, w)) { modifiers |= x.code; return nullptr; }   // such as win alone
    return code ? nullptr : "Aordos does not know this key";
  }
}
static int check(lua_State *L) { uint8_t m; uint16_t c; bool x; const char *wrong = read(luaL_checkstring(L, 1), m, c, x); lua_pushboolean(L, !wrong); if (!wrong) return 1; lua_pushstring(L, wrong); return 2; }
static int press(lua_State *L) {
  uint8_t m; uint16_t c; bool x; const char *wrong = read(luaL_checkstring(L, 1), m, c, x);
  if (!wrong && !(x ? keys::media(c) : keys::press(m, c))) wrong = "The PC does not answer";
  lua_pushboolean(L, !wrong); if (!wrong) return 1; lua_pushstring(L, wrong); return 2;
}
static int state(lua_State *L) { lua_pushstring(L, !keys::on() ? "off" : keys::ready() ? "ready" : "waiting"); return 1; }
static int connect(lua_State *) { storage::save("!shell", "open", "shortcuts", 10); net::leave(); hw::sleep(300); keys::connect(); return 0; }

void add(lua_State *L, const App &app) {
  if (!apps::trusted(app) || strcmp(app.id, "shortcuts")) return;
  static const luaL_Reg F[] = { { "state", state }, { "connect", connect }, { "check", check }, { "press", press }, { nullptr, nullptr } };
  luaL_register(L, "keys", F); lua_pop(L, 1);
}
}
