#include "json.h"
#include <Luau.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace json {
static const int DEEPEST = 60;
static char nothing;                                     // json.null is a pointer to this
static int listMeta = 0;                                 // its address is the key of the metatable that marks a list, so that an empty one stays a list

static bool isMarked(lua_State *L, int t) {
  if (!lua_getmetatable(L, t)) return false;
  lua_pushlightuserdata(L, &listMeta); lua_rawget(L, LUA_REGISTRYINDEX);
  const bool same = lua_rawequal(L, -1, -2); lua_pop(L, 2);
  return same;
}
static void mark(lua_State *L) { lua_pushlightuserdata(L, &listMeta); lua_rawget(L, LUA_REGISTRYINDEX); lua_setmetatable(L, -2); }   // the table on top

// ---- Writing: goes through everything twice, first only to count. So no memory has to grow, and none can get lost
struct Writer {
  char *to; size_t n; const char *problem;
  void put(const char *s, size_t k) { if (to) memcpy(to + n, s, k); n += k; }
  void put(char c) { if (to) to[n] = c; n++; }
  void text(const char *s, size_t k) {
    put('"');
    for (size_t i = 0; i < k; i++) {
      const unsigned char c = s[i];
      if (c == '"' || c == '\\') { put('\\'); put(c); } else if (c == '\n') put("\\n", 2); else if (c == '\t') put("\\t", 2); else if (c == '\r') put("\\r", 2);
      else if (c < 32) { char h[8]; put(h, snprintf(h, sizeof h, "\\u%04x", c)); } else put(c);
    }
    put('"');
  }
  void value(lua_State *L, int i, int deep) {
    if (problem) return;
    switch (lua_type(L, i)) {
      case LUA_TNIL: put("null", 4); return;
      case LUA_TBOOLEAN: if (lua_toboolean(L, i)) put("true", 4); else put("false", 5); return;
      case LUA_TNUMBER: {
        const double d = lua_tonumber(L, i); char s[32];
        if (!(fabs(d) < 1e300)) { problem = "a number is not finite"; return; }
        put(s, d == floor(d) && fabs(d) < 1e15 ? snprintf(s, sizeof s, "%lld", (long long)d) : snprintf(s, sizeof s, "%.14g", d)); return;
      }
      case LUA_TSTRING: { size_t k; const char *s = lua_tolstring(L, i, &k); text(s, k); return; }
      case LUA_TLIGHTUSERDATA: if (lua_tolightuserdata(L, i) == &nothing) { put("null", 4); return; } break;
      case LUA_TTABLE: {
        if (deep > DEEPEST) { problem = "it is nested too deeply, or in a circle"; return; }
        lua_rawcheckstack(L, 6);
        const int k = lua_objlen(L, i);
        if (k || isMarked(L, i)) {
          put('[');
          for (int j = 1; j <= k && !problem; j++) { if (j > 1) put(','); lua_rawgeti(L, i, j); value(L, lua_gettop(L), deep + 1); lua_pop(L, 1); }
          put(']'); return;
        }
        put('{'); bool first = true;
        for (lua_pushnil(L); lua_next(L, i); lua_pop(L, 1)) {
          if (lua_type(L, -2) != LUA_TSTRING) { problem = "the names in a table must be texts"; lua_pop(L, 2); return; }
          if (!first) put(','); first = false;
          size_t m; const char *s = lua_tolstring(L, -2, &m); text(s, m); put(':'); value(L, lua_gettop(L), deep + 1);
          if (problem) { lua_pop(L, 2); return; }
        }
        put('}'); return;
      }
    }
    problem = "only texts, numbers, true, false, tables and json.null can be written";
  }
};
static int encode(lua_State *L) {
  luaL_checkany(L, 1); lua_settop(L, 1);
  Writer w = { nullptr, 0, nullptr }; w.value(L, 1, 0);
  if (w.problem) luaL_error(L, "%s", w.problem);
  w.to = (char *)lua_newuserdata(L, w.n + 1); w.n = 0; w.value(L, 1, 0);
  lua_pushlstring(L, w.to, w.n);
  return 1;
}

// ---- Reading
struct Reader {
  lua_State *L; const char *p, *end; char *spare; const char *problem;
  void gap() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  bool word(const char *w) { const size_t n = strlen(w); if ((size_t)(end - p) < n || memcmp(p, w, n)) return false; p += n; return true; }
  int hex() { if (end - p < 4) return -1; int v = 0; for (int i = 0; i < 4; i++) { const char c = *p++; const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return -1; v = v << 4 | d; } return v; }
  bool text() {                                          // p is behind the first "
    const char *from = p; while (p < end && *p != '"' && *p != '\\') p++;
    if (p < end && *p == '"') { lua_pushlstring(L, from, p - from); p++; return true; }
    size_t n = p - from; memcpy(spare, from, n);         // it never gets longer than it was
    while (p < end && *p != '"') {
      if (*p != '\\') { spare[n++] = *p++; continue; }
      if (++p >= end) break;
      const char c = *p++;
      if (c != 'u') { spare[n++] = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c; continue; }
      int v = hex(); if (v < 0) return false;
      if (v >= 0xD800 && v < 0xDC00 && end - p > 6 && p[0] == '\\' && p[1] == 'u') { p += 2; const int w = hex(); if (w < 0) return false; v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00); }
      if (v < 0x80) spare[n++] = v; else if (v < 0x800) { spare[n++] = 0xC0 | v >> 6; spare[n++] = 0x80 | (v & 63); }
      else if (v < 0x10000) { spare[n++] = 0xE0 | v >> 12; spare[n++] = 0x80 | (v >> 6 & 63); spare[n++] = 0x80 | (v & 63); }
      else { spare[n++] = 0xF0 | (v >> 18 & 7); spare[n++] = 0x80 | (v >> 12 & 63); spare[n++] = 0x80 | (v >> 6 & 63); spare[n++] = 0x80 | (v & 63); }
    }
    if (p >= end) return false;
    p++; lua_pushlstring(L, spare, n); return true;
  }
  bool value(int deep) {                                 // leaves it on the stack
    gap(); if (p >= end || deep > DEEPEST) return false;
    luaL_checkstack(L, 5, "json");
    const char c = *p;
    if (c == '"') { p++; return text(); }
    if (c == '{') {
      p++; lua_newtable(L); gap(); if (p < end && *p == '}') { p++; return true; }
      for (;;) {
        gap(); if (p >= end || *p++ != '"' || !text()) return false;
        gap(); if (p >= end || *p++ != ':' || !value(deep + 1)) return false;
        lua_rawset(L, -3); gap(); if (p >= end) return false;
        if (*p == '}') { p++; return true; } if (*p++ != ',') return false;
      }
    }
    if (c == '[') {
      p++; lua_newtable(L); mark(L); gap(); if (p < end && *p == ']') { p++; return true; }
      for (int i = 1; ; i++) {
        if (!value(deep + 1)) return false;
        lua_rawseti(L, -2, i); gap(); if (p >= end) return false;
        if (*p == ']') { p++; return true; } if (*p++ != ',') return false;
      }
    }
    if (c == '-' || (c >= '0' && c <= '9')) { char *e; const double d = strtod(p, &e); if (e == p || e > end) return false; p = e; lua_pushnumber(L, d); return true; }   // the text ends with a zero byte, as all texts in Luau
    if (word("true")) { lua_pushboolean(L, 1); return true; }
    if (word("false")) { lua_pushboolean(L, 0); return true; }
    if (word("null")) { lua_pushlightuserdata(L, &nothing); return true; }
    return false;
  }
};
// json.decode(text) gives the value, or nil and what is wrong
static int decode(lua_State *L) {
  size_t n; const char *s = luaL_checklstring(L, 1, &n); lua_settop(L, 1);
  Reader r = { L, s, s + n, (char *)lua_newuserdata(L, n + 4), nullptr };
  bool ok = r.value(0); if (ok) { r.gap(); ok = r.p == r.end; }
  if (ok) return 1;
  lua_pushnil(L); lua_pushfstring(L, "this is no JSON, at character %d", (int)(r.p - s) + 1);
  return 2;
}
static int list(lua_State *L) { if (lua_isnoneornil(L, 1)) { lua_settop(L, 0); lua_newtable(L); } else luaL_checktype(L, 1, LUA_TTABLE); lua_settop(L, 1); mark(L); return 1; }

void add(lua_State *L) {
  lua_pushlightuserdata(L, &listMeta); lua_newtable(L); lua_rawset(L, LUA_REGISTRYINDEX);
  static const luaL_Reg F[] = { { "encode", encode }, { "decode", decode }, { "list", list }, { nullptr, nullptr } };
  luaL_register(L, "json", F); lua_pushlightuserdata(L, &nothing); lua_setfield(L, -2, "null"); lua_pop(L, 1);
}
}
