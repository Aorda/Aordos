#include "web.h"
#include <Luau.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../hw/hw.h"
#include "../hw/net.h"
#include "apps.h"
#include "files.h"
#include "shell.h"
#include "storage.h"
#include "zone.h"

namespace web {
static const char OWNER[] = "!web";                      // no app can have this name, so none can ask storage for these
static const size_t MOST_BODY = 1024 * 1024, MOST_TEXT = 1536 * 1024;
static const int WAITING = 6;
static bool pretending = false;
bool pretend() { return pretending; }
void pretend(bool on) { pretending = on; }

// ---- What is remembered ----
bool useNetwork(const char *name, const char *password) {
  char v[100]; const size_t n = strlen(name), m = strlen(password);
  if (n > 32 || m > 64) return false;
  if (!n) { net::leave(); return storage::save(OWNER, "network", nullptr, 0); }
  memcpy(v, name, n + 1); memcpy(v + n + 1, password, m + 1);
  const bool ok = storage::save(OWNER, "network", v, n + m + 2); net::join(name, password);
  memset(v, 0, sizeof v);
  return ok;
}
bool keepKey(const char *key) { const size_t n = strlen(key); return n < 300 && storage::save(OWNER, "key", n ? key : nullptr, n ? n + 1 : 0); }
bool hasKey() { size_t n; return storage::load(OWNER, "key", n) != nullptr; }
void begin() {
  size_t n; const char *v = (const char *)storage::load(OWNER, "network", n);
  if (v && n > 2 && !v[n - 1] && strlen(v) + 2 <= n) net::join(v, v + strlen(v) + 1, true);
}

// ---- Requests, one after the other ----
struct Ask {
  Ask *next; int id, port, done, line; bool plain, sent;
  char host[80]; char *text; size_t size;
  enum At : uint8_t { HEAD, BODY, CHUNK, AFTER_CHUNK, END } at; int status; bool chunked; long left;   // left: of the body or the chunk, -1 = until the server closes
  char head[300]; int headSize; char retry[16];
  char *body; size_t n, room, from; bool tooLarge;       // from: before this, everything was given to "line" already
};
static Ask *first = nullptr; static int lastId = 0;
static char *oldText = nullptr;                          // the request of an app that is gone, while the connection still uses it
static char *roots = nullptr;
static bool trusted = false, isClaude = false;

static bool room(Ask &a, size_t more) {
  if (a.from > 16384) { memmove(a.body, a.body + a.from, a.n - a.from); a.n -= a.from; a.from = 0; }
  if (a.n + more <= a.room) return true;
  size_t want = a.room * 2; if (want < 8192) want = 8192; if (want < a.n + more) want = a.n + more;
  if (want > MOST_BODY) want = MOST_BODY;
  char *b = a.n + more <= want ? (char *)hw::slowAlloc(want) : nullptr;
  if (!b) { a.tooLarge = true; return false; }
  if (a.n) memcpy(b, a.body, a.n); hw::slowFree(a.body); a.body = b; a.room = want; return true;
}
static bool is(const char *line, const char *name) { for (; *name; line++, name++) if ((*line | 32) != (*name | 32)) return false; return true; }
static void headLine(Ask &a) {
  a.head[a.headSize] = 0; const char *h = a.head;
  if (!a.status) { const char *s = strchr(h, ' '); a.status = s ? atoi(s) : -1; }
  else if (!h[0]) { a.at = a.status == 100 ? Ask::HEAD : a.chunked ? Ask::CHUNK : a.left ? Ask::BODY : Ask::END; if (a.status == 100) a.status = 0; }
  else if (is(h, "content-length:")) a.left = strtol(h + 15, nullptr, 10);
  else if (is(h, "transfer-encoding:") && strstr(h, "chunked")) a.chunked = true;
  else if (is(h, "retry-after:")) snprintf(a.retry, sizeof a.retry, "%s", h + 12 + (h[12] == ' '));
  a.headSize = 0;
}
static void feed(Ask &a, const char *p, int k) {
  while (k > 0 && a.at != Ask::END) {
    if (a.at == Ask::BODY || (a.at == Ask::CHUNK && a.left > 0)) {
      const long part = a.left < 0 || a.left > k ? k : a.left;
      if (room(a, part)) { memcpy(a.body + a.n, p, part); a.n += part; } else { a.at = Ask::END; return; }
      p += part; k -= part; if (a.left > 0 && !(a.left -= part)) a.at = a.at == Ask::CHUNK ? Ask::AFTER_CHUNK : Ask::END;
      continue;
    }
    const char c = *p++; k--;
    if (c != '\n') { if (c != '\r' && a.headSize < (int)sizeof a.head - 1) a.head[a.headSize++] = c; continue; }
    if (a.at == Ask::HEAD) headLine(a);
    else if (a.at == Ask::AFTER_CHUNK) { a.at = Ask::CHUNK; a.headSize = 0; a.left = -1; }
    else { a.head[a.headSize] = 0; a.headSize = 0; a.left = strtol(a.head, nullptr, 16); if (a.left <= 0) a.at = Ask::END; }   // the size of the next chunk
  }
}
static void drop(Ask *a) { hw::slowFree(a->text); hw::slowFree(a->body); hw::slowFree(a); }
static bool send(Ask &a) {
  if (oldText || !net::closed()) return false;
  if (!roots && !a.plain) { size_t n; if ((roots = files::load("system/lib/roots.pem", n))) net::useRoots(roots, n); }
  return a.sent = net::open(a.host, a.port, a.text, a.size, a.plain);
}
void step() {
  if (oldText) { char away[256]; while (net::receive(away, sizeof away) > 0) {} if (net::closed()) { hw::slowFree(oldText); oldText = nullptr; } }
  if (const int64_t t = net::takeTime()) { zone::setUtc(t); shell::log("The clock is set from the internet"); }
}
void deliver(lua_State *L) {
  Ask *a = first;
  if (!a || (!a->sent && !send(*a))) return;
  char part[1024];
  for (int i = 0, k; i < 32 && (k = net::receive(part, sizeof part)) > 0; i++) feed(*a, part, k);
  if (a->line != LUA_NOREF) while (const char *e = a->n > a->from ? (const char *)memchr(a->body + a->from, '\n', a->n - a->from) : nullptr) {
    const char *s = a->body + a->from; size_t n = e - s; a->from += n + 1; if (n && s[n - 1] == '\r') n--;
    lua_getref(L, a->line); lua_pushinteger(L, a->status); lua_pushlstring(L, s, n); lua_insert(L, -2); lua_call(L, 2, 0);
    if (first != a) return;                              // the app has cancelled it
  }
  const bool over = net::closed();
  if (a->at != Ask::END && !over) return;
  const bool whole = a->at == Ask::END || (a->at == Ask::BODY && a->left < 0);
  const char *wrong = a->tooLarge ? "The answer is too large" : whole ? "" : net::failure()[0] ? net::failure() : a->status > 0 ? "The answer broke off" : "The server closed the connection";
  if (!over) { net::stop(); oldText = a->text; a->text = nullptr; }
  lua_newtable(L);
  lua_pushboolean(L, whole && !a->tooLarge && a->status >= 200 && a->status < 300); lua_setfield(L, -2, "ok");
  lua_pushinteger(L, a->status > 0 ? a->status : 0); lua_setfield(L, -2, "status");
  if (wrong[0]) { lua_pushstring(L, wrong); lua_setfield(L, -2, "error"); }
  if (a->retry[0]) { lua_pushstring(L, a->retry); lua_setfield(L, -2, "retryAfter"); }
  lua_pushlstring(L, a->body ? a->body + a->from : "", a->n - a->from); lua_setfield(L, -2, "body");
  const int done = a->done, line = a->line; first = a->next; drop(a);
  if (line != LUA_NOREF) lua_unref(L, line);
  if (done == LUA_NOREF) return;
  lua_getref(L, done); lua_unref(L, done); lua_insert(L, -2); lua_call(L, 1, 0);
}
void close() {
  for (Ask *a = first, *n; a; a = n) { n = a->next; if (a->sent && !net::closed()) { net::stop(); oldText = a->text; a->text = nullptr; } drop(a); }
  first = nullptr;
}

// ---- What apps can use ----
static const char *field(lua_State *L, const char *name, const char *otherwise, size_t *n = nullptr) {   // stays on the stack, so the text stays too
  lua_getfield(L, 1, name);
  if (lua_isnil(L, -1)) { if (n) *n = otherwise ? strlen(otherwise) : 0; return otherwise; }
  if (lua_type(L, -1) != LUA_TSTRING) luaL_error(L, "%s must be a text", name);
  return lua_tolstring(L, -1, n);
}
static int function(lua_State *L, int i) { if (lua_isnoneornil(L, i)) return LUA_NOREF; luaL_checktype(L, i, LUA_TFUNCTION); return lua_ref(L, i); }
// web.request({ url, method, headers, body, line, key }, done)
static int request(lua_State *L) {
  luaL_checktype(L, 1, LUA_TTABLE); lua_settop(L, 2);
  if (!lua_isnil(L, 2)) luaL_checktype(L, 2, LUA_TFUNCTION);
  int waiting = 0; for (Ask *a = first; a; a = a->next) waiting++;
  if (waiting >= WAITING) luaL_error(L, "too many requests are waiting already");
  size_t bodySize; const char *url = field(L, "url", nullptr), *method = field(L, "method", nullptr), *body = field(L, "body", nullptr, &bodySize), *key = field(L, "key", nullptr);
  if (!method) method = body ? "POST" : "GET";
  if (!url || strncmp(url, "https://", 8)) luaL_error(L, "url must begin with https://");
  const char *host = url + 8, *path = strchr(host, '/'); if (!path) path = host + strlen(host);
  const char *colon = (const char *)memchr(host, ':', path - host), *hostEnd = colon ? colon : path; const int port = colon ? atoi(colon + 1) : 443;
  if (hostEnd == host || hostEnd - host >= (int)sizeof first->host || port < 1 || port > 65535 || strpbrk(url, " \r\n") || strpbrk(method, " \r\n")) luaL_error(L, "this url cannot be used");
  const char *secret = nullptr;
  if (key) {   // only Claude, only for Aordos' own app, and only to its own server
    if (!isClaude || strcmp(key, "claude") || hostEnd - host != 17 || memcmp(host, "api.anthropic.com", 17)) luaL_error(L, "this app may not use a key");
    size_t n; secret = pretending ? "none" : (const char *)storage::load(OWNER, "key", n);
    if (!secret) luaL_error(L, "there is no key");
  }
  lua_getfield(L, 1, "headers"); const int headers = lua_gettop(L); size_t size = strlen(method) + strlen(path) + strlen(url) + bodySize + 250 + (secret ? strlen(secret) + 20 : 0);
  if (!lua_isnil(L, headers)) {
    luaL_checktype(L, headers, LUA_TTABLE);
    for (lua_pushnil(L); lua_next(L, headers); lua_pop(L, 1)) {
      if (lua_type(L, -1) != LUA_TSTRING || lua_type(L, -2) != LUA_TSTRING || strpbrk(lua_tostring(L, -1), "\r\n") || strpbrk(lua_tostring(L, -2), ": \r\n")) luaL_error(L, "headers must be texts without line breaks");
      size += strlen(lua_tostring(L, -1)) + strlen(lua_tostring(L, -2)) + 4;
    }
  }
  if (size > MOST_TEXT) luaL_error(L, "the request is too large");
  lua_getfield(L, 1, "line"); const int line = function(L, lua_gettop(L)), done = function(L, 2);
  Ask *a = (Ask *)hw::slowAlloc(sizeof(Ask)); char *text = (char *)hw::slowAlloc(size);
  if (!a || !text) { hw::slowFree(a); hw::slowFree(text); luaL_error(L, "there is not enough memory for the request"); }
  memset(a, 0, sizeof *a); a->id = ++lastId; a->port = port; a->done = done; a->line = line; a->left = -1; a->text = text;
  snprintf(a->host, sizeof a->host, "%.*s", (int)(hostEnd - host), host);
  size_t n = snprintf(text, size, "%s %s%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\nUser-Agent: http-client/1.0\r\nAccept-Encoding: identity\r\n", method, *path ? "" : "/", path, a->host);
  if (!lua_isnil(L, headers)) for (lua_pushnil(L); lua_next(L, headers); lua_pop(L, 1)) n += snprintf(text + n, size - n, "%s: %s\r\n", lua_tostring(L, -2), lua_tostring(L, -1));
  if (secret) n += snprintf(text + n, size - n, "x-api-key: %s\r\n", secret);
  if (body) n += snprintf(text + n, size - n, "Content-Length: %u\r\n", (unsigned)bodySize);
  text[n++] = '\r'; text[n++] = '\n'; if (body) { memcpy(text + n, body, bodySize); n += bodySize; }
  a->size = n;
  if (key && pretending) { strcpy(a->host, "pretend"); a->port = 1; a->plain = true; }
  Ask **p = &first; while (*p) p = &(*p)->next; *p = a;
  lua_pushinteger(L, a->id); return 1;
}
static int cancel(lua_State *L) {
  const int id = luaL_checkinteger(L, 1);
  for (Ask **p = &first; *p; p = &(*p)->next) if ((*p)->id == id) {
    Ask *a = *p; *p = a->next;
    if (a->sent && !net::closed()) { net::stop(); oldText = a->text; a->text = nullptr; }
    if (a->done != LUA_NOREF) lua_unref(L, a->done); if (a->line != LUA_NOREF) lua_unref(L, a->line);
    drop(a); lua_pushboolean(L, 1); return 1;
  }
  lua_pushboolean(L, 0); return 1;
}
static int state(lua_State *L) {
  static const char *const STATES[] = { "off", "joining", "online", "failed" };
  lua_newtable(L);
  lua_pushboolean(L, net::cable() || net::state() == net::ONLINE); lua_setfield(L, -2, "online");
  lua_pushstring(L, STATES[net::state()]); lua_setfield(L, -2, "wifi");
  lua_pushboolean(L, net::cable()); lua_setfield(L, -2, "cable");
  lua_pushinteger(L, net::strength()); lua_setfield(L, -2, "strength");
  if (!trusted) return 1;
  lua_pushstring(L, net::network()); lua_setfield(L, -2, "network");
  lua_pushstring(L, net::address()); lua_setfield(L, -2, "address");
  lua_pushstring(L, net::problem()); lua_setfield(L, -2, "problem");
  lua_pushboolean(L, net::scanning()); lua_setfield(L, -2, "scanning");
  lua_pushboolean(L, pretending || hasKey()); lua_setfield(L, -2, "key");
  if (pretending) { lua_pushboolean(L, 1); lua_setfield(L, -2, "pretend"); }
  return 1;
}
static void own(lua_State *L) { if (!trusted) luaL_error(L, "only Aordos' own apps may do this"); }
static int scan(lua_State *L) { own(L); net::scan(); return 0; }
static int networks(lua_State *L) {
  own(L); net::Network l[24]; const int n = net::networks(l, 24);
  lua_newtable(L);
  for (int i = 0; i < n; i++) {
    lua_newtable(L); lua_pushstring(L, l[i].name); lua_setfield(L, -2, "name"); lua_pushinteger(L, l[i].strength); lua_setfield(L, -2, "strength");
    lua_pushboolean(L, l[i].locked); lua_setfield(L, -2, "locked"); lua_rawseti(L, -2, i + 1);
  }
  return 1;
}
static int join(lua_State *L) { own(L); lua_pushboolean(L, useNetwork(luaL_checkstring(L, 1), luaL_optstring(L, 2, ""))); return 1; }
static int leave(lua_State *L) { own(L); useNetwork("", ""); return 0; }
static int setKey(lua_State *L) { if (!isClaude) luaL_error(L, "only the Claude app may do this"); lua_pushboolean(L, keepKey(luaL_optstring(L, 1, ""))); return 1; }

void add(lua_State *L, const App &app) {
  trusted = apps::trusted(app); isClaude = trusted && !strcmp(app.id, "claude");
  static const luaL_Reg F[] = { { "request", request }, { "cancel", cancel }, { "state", state }, { "scan", scan }, { "networks", networks }, { "join", join }, { "leave", leave }, { "setKey", setKey }, { nullptr, nullptr } };
  luaL_register(L, "web", F); lua_pop(L, 1);
}
}
