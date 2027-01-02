// Wi-Fi and encrypted connections, with Mbed's own network parts. Arduino's WiFi library is not used: when something is
// wrong with the files of the radio, it stops the whole program and waits for ever.
#include <mbed.h>
#include <stdio.h>
#include <string.h>
#include "TLSSocketWrapper.h"
#include "WhdSTAInterface.h"
#include "hw.h"
#include "net.h"

// ---- The radio's own files, in the first megabyte of the built-in chip ----
// Mbed would start a second driver for the chip. This one goes through ours, and can only read
namespace {
struct WholeChip : mbed::BlockDevice {
  int init() override { return hw::chipBegin() ? 0 : -1; }
  int deinit() override { return 0; }
  int read(void *to, mbed::bd_addr_t at, mbed::bd_size_t size) override { return hw::chipLook((size_t)at, to, (size_t)size) ? 0 : -1; }
  int program(const void *, mbed::bd_addr_t, mbed::bd_size_t) override { return -1; }
  int erase(mbed::bd_addr_t, mbed::bd_size_t) override { return -1; }
  mbed::bd_size_t get_read_size() const override { return 1; }
  mbed::bd_size_t get_program_size() const override { return 1; }
  mbed::bd_size_t get_erase_size() const override { return hw::CHIP_BLOCK; }
  mbed::bd_size_t get_erase_size(mbed::bd_addr_t) const override { return hw::CHIP_BLOCK; }
  mbed::bd_size_t size() const override { return 16 * 1024 * 1024; }
  const char *get_type() const override { return "QSPIF"; }
};
}
mbed::BlockDevice *mbed::BlockDevice::get_default_instance() { static WholeChip c; return &c; }
static bool radioFiles = true;
void wiced_filesystem_mount_error() { radioFiles = false; }      // Mbed's own versions of these only print something
void wiced_filesystem_firmware_error() { radioFiles = false; }

namespace net {

static const char NO_FILES[] = "The files of the radio are missing on the built-in chip";

// A queue of bytes with one task that writes and one that reads
struct Pipe {
  uint8_t *data = nullptr; uint32_t size = 0; volatile uint32_t in = 0, out = 0;
  bool open(uint32_t n) { if (!data) { data = (uint8_t *)hw::slowAlloc(n); size = n; } return data; }   // n: a power of two
  uint32_t used() const { return in - out; }
  uint32_t room() const { return size - used(); }
  uint32_t put(const void *from, uint32_t n) { const uint8_t *p = (const uint8_t *)from; if (n > room()) n = room(); for (uint32_t i = 0; i < n; i++) data[(in + i) & (size - 1)] = p[i]; __DMB(); in = in + n; return n; }
  uint32_t take(void *to, uint32_t n) { uint8_t *p = (uint8_t *)to; if (n > used()) n = used(); for (uint32_t i = 0; i < n; i++) p[i] = data[(out + i) & (size - 1)]; __DMB(); out = out + n; return n; }
  void empty() { out = in; }
};

static rtos::EventFlags todo;
enum Todo : uint32_t { SCAN = 1, JOIN = 2, LEAVE = 4, OPEN = 8, ANY = 15 };
static rtos::Thread *thread = nullptr;
static Pipe arrived;                                    // what the server sent, already decrypted
static volatile State status = OFF;
static volatile bool looking = false, wanted = false;   // wanted: it should be connected
static char wantedName[33], wantedPassword[65], ip[20];
static const char *volatile trouble = "";
static Network *list = nullptr; static volatile int listed = 0; static const int MOST = 24;
static volatile int signal = 0;
static volatile int64_t timeNow = 0;

static struct { char host[80]; int port; const char *text; size_t size; bool plain; } job;
static volatile bool over = true, stopping = false; static char why[90];
static const char *roots = nullptr;

// ---- Through the cable ----
static const uint32_t WINDOW = 16384;                   // the PC sends no more than this before we have read it
static Pipe fromPc, toPc; static volatile bool plugged = false, tellOpen = false, tellClose = false;
static volatile enum : uint8_t { NO, ASKED, YES, GONE, REFUSED } line = NO;
static uint32_t told = 0;
static mbed::Callback<void()> onChange;
static void changed() { if (onChange) onChange(); }
struct Cable : Socket {
  nsapi_error_t close() override { if (line != NO) { line = NO; tellClose = true; } return 0; }
  nsapi_size_or_error_t send(const void *p, nsapi_size_t n) override { if (line != YES) return NSAPI_ERROR_CONNECTION_LOST; const uint32_t k = toPc.put(p, n); return k ? (nsapi_size_or_error_t)k : NSAPI_ERROR_WOULD_BLOCK; }
  nsapi_size_or_error_t recv(void *p, nsapi_size_t n) override { const uint32_t k = fromPc.take(p, n); return k ? (nsapi_size_or_error_t)k : line == YES ? NSAPI_ERROR_WOULD_BLOCK : 0; }
  void sigio(mbed::Callback<void()> f) override { onChange = f; }
  nsapi_error_t connect(const SocketAddress &) override { return 0; }
  nsapi_size_or_error_t sendto(const SocketAddress &, const void *p, nsapi_size_t n) override { return send(p, n); }
  nsapi_size_or_error_t recvfrom(SocketAddress *, void *p, nsapi_size_t n) override { return recv(p, n); }
  nsapi_size_or_error_t sendto_control(const SocketAddress &, const void *p, nsapi_size_t n, nsapi_msghdr_t *, nsapi_size_t) override { return send(p, n); }
  nsapi_size_or_error_t recvfrom_control(SocketAddress *, void *p, nsapi_size_t n, nsapi_msghdr_t *, nsapi_size_t) override { return recv(p, n); }
  nsapi_error_t bind(const SocketAddress &) override { return NSAPI_ERROR_UNSUPPORTED; }
  void set_blocking(bool) override {}
  void set_timeout(int) override {}
  nsapi_error_t setsockopt(int, int, const void *, unsigned) override { return NSAPI_ERROR_UNSUPPORTED; }
  nsapi_error_t getsockopt(int, int, void *, unsigned *) override { return NSAPI_ERROR_UNSUPPORTED; }
  Socket *accept(nsapi_error_t *e) override { if (e) *e = NSAPI_ERROR_UNSUPPORTED; return nullptr; }
  nsapi_error_t listen(int) override { return NSAPI_ERROR_UNSUPPORTED; }
  nsapi_error_t getpeername(SocketAddress *) override { return NSAPI_ERROR_UNSUPPORTED; }
};
static const char CODE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int valueOf(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; }

static bool awake();
bool cable() { return plugged; }
void cableLine(const char *s) {   // ~+ and ~- the PC begins and stops, ~o open, ~e refused, ~r DATA, ~c the server closed it
  switch (s[1]) {
    case '+': plugged = awake(); break;
    case '-': plugged = false; if (line != NO) line = GONE; break;
    case 'o': if (line == ASKED) line = YES; break;
    case 'e': if (line != NO) line = REFUSED; break;
    case 'c': if (line == YES) line = GONE; break;
    case 'r': {
      if (line != YES) break;
      uint8_t part[48]; int k = 0;
      for (const char *p = s + 2; ; ) {
        while (*p == ' ') p++;
        int v[4], n = 0; while (n < 4 && (v[n] = valueOf(p[n])) >= 0) n++;
        if (n > 1) part[k++] = v[0] << 2 | v[1] >> 4;
        if (n > 2) part[k++] = v[1] << 4 | v[2] >> 2;
        if (n > 3) part[k++] = v[2] << 6 | v[3];
        if (k > 44 || n < 4) { if (fromPc.put(part, k) < (uint32_t)k) line = REFUSED; k = 0; }   // it should have waited
        if (n < 4) break;
        p += 4;
      }
      break;
    }
  }
  changed();
}
bool cableOut(char *to, size_t size) {
  if (!plugged) return false;
  if (tellClose) { tellClose = false; toPc.empty(); snprintf(to, size, "~c"); return true; }
  if (tellOpen) { tellOpen = false; told = fromPc.out; snprintf(to, size, "~o %s %d", job.host, job.port); return true; }
  if (line != YES) return false;
  if (fromPc.out - told >= WINDOW / 4 || (fromPc.out != told && !fromPc.used())) { snprintf(to, size, "~a %lu", (unsigned long)(fromPc.out - told)); told = fromPc.out; return true; }
  if (!toPc.used()) return false;
  uint8_t part[600]; const uint32_t most = (size - 8) / 4 * 3, n = toPc.take(part, most < sizeof part ? most : sizeof part);
  char *p = to; *p++ = '~'; *p++ = 's'; *p++ = ' ';
  for (uint32_t i = 0; i < n; i += 3) {
    const uint32_t v = part[i] << 16 | (i + 1 < n ? part[i + 1] << 8 : 0) | (i + 2 < n ? part[i + 2] : 0);
    *p++ = CODE[v >> 18]; *p++ = CODE[v >> 12 & 63]; *p++ = i + 1 < n ? CODE[v >> 6 & 63] : '='; *p++ = i + 2 < n ? CODE[v & 63] : '=';
  }
  *p = 0; changed();
  return true;
}

// ---- In the network's own task ----
static WhdSTAInterface &wifi() { return *(WhdSTAInterface *)WiFiInterface::get_default_instance(); }
static void askTime() {
  UDPSocket u; if (u.open(&wifi())) return;
  SocketAddress at;
  for (const char *server : { "pool.ntp.org", "time.google.com" }) {
    if (wifi().gethostbyname(server, &at)) continue;
    at.set_port(123); u.set_timeout(3000);
    uint8_t p[48] = { 0x1B };
    if (u.sendto(at, p, sizeof p) != sizeof p || u.recvfrom(nullptr, p, sizeof p) < (int)sizeof p) continue;
    const uint32_t s = (uint32_t)p[40] << 24 | p[41] << 16 | p[42] << 8 | p[43];
    if (s > 3900000000u) { timeNow = (int64_t)s - 2208988800LL; break; }   // it counts from 1900
  }
  u.close();
}
static bool link() { return wifi().get_connection_status() == NSAPI_STATUS_GLOBAL_UP; }
static void doScan() {
  WiFiAccessPoint *found = new (std::nothrow) WiFiAccessPoint[40]; int k = 0;
  const int n = found ? wifi().scan(found, 40) : 0;
  if (!radioFiles) trouble = NO_FILES;
  listed = 0;
  for (int i = 0; i < n; i++) {
    const char *name = found[i].get_ssid(); const int8_t s = found[i].get_rssi();
    if (!name[0]) continue;                             // hidden ones have no name
    int j = 0; while (j < k && strcmp(list[j].name, name)) j++;
    if (j == k) { if (k == MOST) continue; k++; list[j].strength = -127; snprintf(list[j].name, sizeof list[j].name, "%s", name); }
    if (s > list[j].strength) list[j].strength = s;
    list[j].locked = found[i].get_security() != NSAPI_SECURITY_NONE;
  }
  delete[] found;
  for (int i = 1; i < k; i++) for (int j = i; j > 0 && list[j].strength > list[j - 1].strength; j--) { const Network t = list[j]; list[j] = list[j - 1]; list[j - 1] = t; }
  listed = k; looking = false;
}
static void doJoin() {
  status = JOINING; trouble = "";
  wifi().disconnect(); wifi().set_timeout(20000);
  // Right after a restart the router often refuses once, which looks like a wrong password. So it is tried more than once
  static uint32_t proven = 0; uint32_t sum = 5381; for (const char *s = wantedName; *s; s++) sum = sum * 33 + *s; for (const char *s = wantedPassword; *s; s++) sum = sum * 33 + *s;
  nsapi_error_t e = 0;
  for (int i = 0; i < (proven == sum ? 4 : 3) && wanted; i++) {
    if (i && plugged && todo.get() & OPEN) { todo.set(JOIN); return; }   // the cable does not have to wait for this
    if (i) { wifi().disconnect(); rtos::ThisThread::sleep_for(std::chrono::milliseconds(700)); }
    e = wifi().connect(wantedName, wantedPassword, wantedPassword[0] ? NSAPI_SECURITY_WPA_WPA2 : NSAPI_SECURITY_NONE);
    if (!e || e == NSAPI_ERROR_IS_CONNECTED) { proven = sum; break; }
  }
  if (!wanted) return;
  if (e && e != NSAPI_ERROR_IS_CONNECTED) {
    status = FAILED;
    trouble = !radioFiles ? NO_FILES : e == NSAPI_ERROR_NO_SSID ? "This network is not in reach" : e == NSAPI_ERROR_AUTH_FAILURE ? "The password is not right" : e == NSAPI_ERROR_DHCP_FAILURE ? "The router gives no address" : e == NSAPI_ERROR_CONNECTION_TIMEOUT ? "The router does not answer" : "It did not work. Is the password right?";
    return;
  }
  SocketAddress a; if (!wifi().get_ip_address(&a)) snprintf(ip, sizeof ip, "%s", a.get_ip_address());
  status = ONLINE; signal = wifi().get_rssi();
  askTime();
}
static bool fail(const char *text) { snprintf(why, sizeof why, "%s", text); return false; }
// Sends the request and passes on what comes back
static void talk(Socket &s, int patience) {
  for (size_t at = 0; at < job.size && !stopping; ) {
    const int n = s.send(job.text + at, job.size - at < 1400 ? job.size - at : 1400);
    if (n > 0) { at += n; patience = 0; } else if (n == NSAPI_ERROR_WOULD_BLOCK && patience < 30000) { rtos::ThisThread::sleep_for(std::chrono::milliseconds(5)); patience += 5; } else { fail("The connection broke while sending"); return; }
  }
  static char part[1024]; uint32_t last = hw::millis(); bool any = false;
  while (!stopping) {
    const int n = s.recv(part, sizeof part);
    if (n > 0) {
      last = hw::millis(); any = true;
      for (int k = 0; k < n && !stopping; ) { k += arrived.put(part + k, n - k); if (k < n) rtos::ThisThread::sleep_for(std::chrono::milliseconds(5)); }
    } else if (n == NSAPI_ERROR_WOULD_BLOCK) {
      if (hw::millis() - last > 90000) { fail("The server does not answer any more"); return; }
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
    } else { if (n < 0 && !any) fail("The connection broke"); return; }
  }
}
static bool connected(Socket &s) {
  if (job.plain) { talk(s, 0); return true; }
  TLSSocketWrapper *t = new (std::nothrow) TLSSocketWrapper(&s, job.host, TLSSocketWrapper::TRANSPORT_KEEP);
  if (!t) return fail("There is not enough memory for the connection");
  int e = roots ? t->set_root_ca_cert(roots) : NSAPI_ERROR_PARAMETER;
  if (!e) { t->set_timeout(20000); e = t->connect(); }
  if (e && e != NSAPI_ERROR_IS_CONNECTED) fail(!roots ? "The list of trusted certificates is missing" : e == NSAPI_ERROR_AUTH_FAILURE ? "The server could not prove who it is, so nothing was sent" : e == NSAPI_ERROR_NO_MEMORY ? "There is not enough memory for the connection" : "No encrypted connection was possible");
  else { t->set_timeout(200); talk(*t, 0); }
  t->close(); delete t;
  return true;
}
static void doOpen() {
  if (plugged) {
    Cable s; fromPc.empty(); toPc.empty(); tellClose = false; line = ASKED; tellOpen = true;
    for (int i = 0; i < 3000 && line == ASKED && !stopping; i++) rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
    if (line == YES) connected(s); else fail("The PC could not reach the server");
    s.sigio(nullptr); s.close();
  } else if (status != ONLINE) fail(wanted ? "Wi-Fi is not connected at the moment" : "Aordos is not connected to the internet. Choose a network in Settings");
  else {
    TCPSocket s; SocketAddress a;
    if (wifi().gethostbyname(job.host, &a)) fail("The server was not found. Does the router have internet?");
    else {
      a.set_port(job.port); s.open(&wifi()); s.set_timeout(15000);
      if (s.connect(a)) fail("The server does not answer"); else connected(s);
      s.close();
    }
  }
  __DMB(); over = true;
}
static void work() {
  for (uint32_t last = hw::millis(); ; ) {
    const uint32_t f = todo.wait_any_for(ANY, std::chrono::milliseconds(1000)), t = hw::millis();
    if (!(f & osFlagsError)) {
      if (f & LEAVE) { wifi().disconnect(); status = OFF; trouble = ""; signal = 0; }
      if (f & SCAN) doScan();
      const bool quick = f & OPEN && plugged; if (quick) doOpen();
      if (f & JOIN && wanted) { doJoin(); last = hw::millis(); }
      if (f & OPEN && !quick) doOpen();
      continue;
    }
    if (!wanted || t - last < (status == ONLINE ? 5000u : 30000u)) continue;   // is it still there? After a failure it tries again every 30 seconds
    last = t;
    if (status == ONLINE && link()) signal = wifi().get_rssi(); else { signal = 0; doJoin(); last = hw::millis(); }
  }
}

// ---- For the rest of Aordos ----
static bool awake() {
  if (thread) return true;
  if (!list) list = (Network *)hw::slowAlloc(MOST * sizeof *list);
  if (!list || !arrived.open(32768) || !fromPc.open(WINDOW) || !toPc.open(4096)) return false;
  thread = new (std::nothrow) rtos::Thread(osPriorityNormal, 12 * 1024, nullptr, "net");
  if (thread && thread->start(work) == osOK) return true;
  delete thread; thread = nullptr;
  return false;
}
void scan() { if (!looking && awake()) { looking = true; todo.set(SCAN); } }
bool scanning() { return looking; }
int networks(Network *to, int most) { if (looking) return 0; const int n = listed < most ? listed : most; for (int i = 0; i < n; i++) to[i] = list[i]; return n; }
void join(const char *name, const char *password) {
  if (!awake()) return;
  snprintf(wantedName, sizeof wantedName, "%s", name); snprintf(wantedPassword, sizeof wantedPassword, "%s", password);
  wanted = true; status = JOINING; trouble = ""; todo.set(JOIN);
}
void leave() { if (!wanted) return; wanted = false; memset(wantedPassword, 0, sizeof wantedPassword); wantedName[0] = 0; todo.set(LEAVE); }
State state() { return status; }
const char *problem() { return trouble; }
const char *network() { return wantedName; }
int strength() { return status == ONLINE ? signal : 0; }
const char *address() { return status == ONLINE ? ip : ""; }
int64_t takeTime() { const int64_t t = timeNow; if (t) timeNow = 0; return t; }

void useRoots(const char *pem, size_t) { roots = pem; }
bool open(const char *host, int port, const char *request, size_t size, bool plain) {
  if (!over || !awake()) return false;
  snprintf(job.host, sizeof job.host, "%s", host); job.port = port; job.text = request; job.size = size; job.plain = plain;
  arrived.empty(); why[0] = 0; stopping = false; over = false; __DMB(); todo.set(OPEN);
  return true;
}
int receive(char *to, int most) { return arrived.data ? arrived.take(to, most) : 0; }
bool closed() { return over && (!arrived.data || !arrived.used()); }
const char *failure() { return why; }
void stop() { if (!over) stopping = true; changed(); }

void describe(char *to, size_t size) {
  static const char *const STATES[] = { "off", "connecting", "online", "failed" };
  mbed_stats_heap_t h; mbed_stats_heap_get(&h);
  snprintf(to, size, "Wi-Fi %s%s%s%s%s, signal %d | cable %s | stack %lu of %lu bytes | fast memory free %u KB", STATES[status], status == ONLINE ? ", address " : "", address(), trouble[0] ? ": " : "", trouble, strength(), plugged ? "on" : "off",
    (unsigned long)(thread ? thread->max_stack() : 0), (unsigned long)(thread ? thread->stack_size() : 0), (unsigned)(hw::fastFree() / 1024));
}
}
