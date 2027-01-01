// Unpacks zstd, which today's Roblox Studio uses inside place files. Written after RFC 8878.
//
// The data comes in blocks. Each holds literals, which are new bytes packed with Huffman codes, and sequences: "copy so
// many literals, then repeat so many bytes from so far back". The numbers of the sequences are packed with FSE, which
// walks through a table of states: each state gives one symbol, and says how many bits lead to the next state.
#include <string.h>
#include "../memory.h"
#include "unpack.h"

namespace engine {
namespace place {
namespace {

inline int highest(uint32_t v) { int n = -1; while (v) { v >>= 1; n++; } return n; }   // the number of the highest bit that is set

// Most streams are read backwards: the last bit first
struct Backwards {
  const uint8_t *p; int size, at;   // at: how many bits are still unread. Below 0: too much was read, which gives zeros
  bool begin(const uint8_t *from, int n) { p = from; size = n; if (n < 1 || !from[n - 1]) return false; at = n * 8 - 8 + highest(from[n - 1]); return true; }   // the highest bit only marks the end
  uint32_t look(int start, int n) const {
    if (!n) return 0;
    int cut = 0; if (start < 0) { cut = -start; if (cut >= n) return 0; start = 0; }
    const int first = start >> 3, have = size - first; uint64_t v = 0;
    if (have >= 8) memcpy(&v, p + first, 8); else for (int i = 0; i < have; i++) v |= (uint64_t)p[first + i] << (8 * i);
    return (uint32_t)((v >> (start & 7) & ((1ull << (n - cut)) - 1)) << cut);
  }
  uint32_t read(int n) { at -= n; return look(at, n); }
};

struct State { uint16_t next; uint8_t symbol, bits; };
struct Fse { State *states; int log = -1; };   // log: there are 2^log states; -1 = no table yet

struct Zstd {
  const uint8_t *in, *end; uint8_t *out, *outBegin, *outEnd;
  State lengthStates[512], offsetStates[256], matchStates[512], weightStates[64];
  Fse lengths, offsets, matches;
  struct { uint8_t symbol, bits; } codes[2048]; int codeBits;
  uint32_t last[3];
  uint8_t literals[128 * 1024];

  static bool build(Fse &t, const int16_t *chance, int count, int log) {
    const int size = 1 << log, step = (size >> 1) + (size >> 3) + 3; int high = size, pos = 0; uint16_t next[64];
    for (int s = 0; s < count; s++) if (chance[s] < 0) { t.states[--high].symbol = s; next[s] = 1; } else next[s] = chance[s];
    for (int s = 0; s < count; s++) for (int i = 0; i < chance[s]; i++) { t.states[pos].symbol = s; do pos = (pos + step) & (size - 1); while (pos >= high); }
    if (pos) return false;
    for (int i = 0; i < size; i++) { State &x = t.states[i]; const int n = next[x.symbol]++; x.bits = log - highest(n); x.next = (n << x.bits) - size; }
    t.log = log;
    return true;
  }
  // The table itself is packed too: how often each symbol occurs
  static bool readTable(Fse &t, const uint8_t *&p, const uint8_t *end, int mostLog, int mostSymbols) {
    int at = 0; const int all = (int)(end - p) * 8;
    auto look = [&](int n) { uint32_t v = 0; for (int i = 0; i < n; i++) if (at + i < all) v |= (uint32_t)(p[(at + i) >> 3] >> ((at + i) & 7) & 1) << i; return v; };
    const int log = look(4) + 5; at += 4;
    if (log > mostLog) return false;
    int16_t chance[64]; int left = 1 << log, count = 0;
    while (left > 0 && count < mostSymbols) {
      const int bits = highest(left + 1) + 1; uint32_t v = look(bits); const uint32_t low = (1u << (bits - 1)) - 1, few = (1u << bits) - 1 - (left + 1);
      if ((v & low) < few) { at += bits - 1; v &= low; } else { at += bits; if (v > low) v -= few; }
      const int c = (int)v - 1; left -= c < 0 ? -c : c; chance[count++] = c;
      if (c == 0) for (uint32_t more = 3; more == 3;) { more = look(2); at += 2; for (uint32_t i = 0; i < more; i++) { if (count == mostSymbols) return false; chance[count++] = 0; } if (at > all) return false; }
    }
    if (left || at > all) return false;
    p += (at + 7) >> 3;
    return build(t, chance, count, log);
  }

  bool readCodes(const uint8_t *&p, const uint8_t *stop) {   // the Huffman codes: for every byte a weight, heavy ones have short codes
    uint8_t weight[256]; int count = 0;
    if (p >= stop) return false;
    const int head = *p++;
    if (head >= 128) {
      count = head - 127;
      if (stop - p < (count + 1) / 2) return false;
      for (int i = 0; i < count; i++) weight[i] = i & 1 ? p[i / 2] & 15 : p[i / 2] >> 4;
      p += (count + 1) / 2;
    } else {
      if (stop - p < head) return false;
      const uint8_t *q = p, *e = p + head; Fse t; t.states = weightStates; Backwards b;
      if (!readTable(t, q, e, 6, 13) || !b.begin(q, (int)(e - q))) return false;
      int one = b.read(t.log), two = b.read(t.log);
      if (b.at < 0) return false;
      for (;;) {   // two states take turns, until the bits run out
        if (count >= 254) return false;
        weight[count++] = t.states[one].symbol; one = t.states[one].next + b.read(t.states[one].bits); if (b.at < 0) { weight[count++] = t.states[two].symbol; break; }
        weight[count++] = t.states[two].symbol; two = t.states[two].next + b.read(t.states[two].bits); if (b.at < 0) { weight[count++] = t.states[one].symbol; break; }
      }
      p = e;
    }
    uint32_t sum = 0;
    for (int i = 0; i < count; i++) { if (weight[i] > 11) return false; if (weight[i]) sum += 1u << (weight[i] - 1); }
    if (!sum) return false;
    codeBits = highest(sum) + 1;
    const uint32_t rest = (1u << codeBits) - sum;
    if (codeBits > 11 || rest & (rest - 1) || count > 255) return false;
    weight[count++] = highest(rest) + 1;   // the last one is not in the file, it is what is missing
    int at = 0;
    for (int w = 1; w <= codeBits; w++) for (int s = 0; s < count; s++) if (weight[s] == w) for (int i = 1 << (w - 1); i > 0; i--) { codes[at].symbol = s; codes[at++].bits = codeBits + 1 - w; }
    return at == 1 << codeBits;
  }
  bool readStream(const uint8_t *p, int size, uint8_t *to, int count) {
    Backwards b;
    if (!b.begin(p, size)) return false;
    for (int i = 0; i < count; i++) { const auto &c = codes[b.look(b.at - codeBits, codeBits)]; to[i] = c.symbol; b.at -= c.bits; }
    return b.at == 0;
  }
  // Returns how many literals there are, or -1
  int readLiterals(const uint8_t *&p, const uint8_t *stop) {
    if (p >= stop) return -1;
    const int kind = *p & 3, form = *p >> 2 & 3;
    if (kind < 2) {
      const int head = form == 1 ? 2 : form == 3 ? 3 : 1;
      if (stop - p < head) return -1;
      const int n = head == 1 ? p[0] >> 3 : head == 2 ? p[0] >> 4 | p[1] << 4 : p[0] >> 4 | p[1] << 4 | p[2] << 12; p += head;
      if (n > (int)sizeof literals || stop - p < (kind ? 1 : n)) return -1;
      if (kind) memset(literals, *p++, n); else { memcpy(literals, p, n); p += n; }
      return n;
    }
    const int head = form < 2 ? 3 : form + 2, bits = form < 2 ? 10 : form == 2 ? 14 : 18;
    if (stop - p < head) return -1;
    uint64_t v = 0; for (int i = 0; i < head; i++) v |= (uint64_t)p[i] << (8 * i);
    const int n = (int)(v >> 4 & ((1 << bits) - 1)), packed = (int)(v >> (4 + bits) & ((1 << bits) - 1)); p += head;
    if (n > (int)sizeof literals || stop - p < packed) return -1;
    const uint8_t *q = p, *e = p + packed; p = e;
    if (kind == 2 ? !readCodes(q, e) : !codeBits) return -1;
    if (form == 0) return readStream(q, (int)(e - q), literals, n) ? n : -1;
    if (e - q < 6) return -1;
    const int a = q[0] | q[1] << 8, b = q[2] | q[3] << 8, c = q[4] | q[5] << 8, each = (n + 3) / 4; q += 6;
    if (a + b + c > e - q || each * 3 > n) return -1;
    return readStream(q, a, literals, each) && readStream(q + a, b, literals + each, each) && readStream(q + a + b, c, literals + each * 2, each) && readStream(q + a + b + c, (int)(e - q) - a - b - c, literals + each * 3, n - each * 3) ? n : -1;
  }

  bool chooseTable(Fse &t, int mode, const uint8_t *&p, const uint8_t *stop, const int16_t *usual, int usualCount, int usualLog, int mostLog, int mostSymbols) {
    if (mode == 0) return build(t, usual, usualCount, usualLog);
    if (mode == 1) { if (p >= stop || *p >= mostSymbols) return false; t.states[0] = { 0, *p++, 0 }; t.log = 0; return true; }   // always the same symbol
    return mode == 2 ? readTable(t, p, stop, mostLog, mostSymbols) : t.log >= 0;                                             // or the table of the last block
  }
  bool copyLiterals(const uint8_t *from, int n) { if (n > outEnd - out) return false; memcpy(out, from, n); out += n; return true; }

  bool block(const uint8_t *p, const uint8_t *stop) {
    const int all = readLiterals(p, stop);
    if (all < 0 || p >= stop) return false;
    const uint8_t *lit = literals; int left = all, count = *p++;
    if (!count) return p == stop && copyLiterals(lit, left);
    if (count == 255) { if (stop - p < 2) return false; count = p[0] + (p[1] << 8) + 0x7F00; p += 2; } else if (count > 127) { if (p >= stop) return false; count = ((count - 128) << 8) + *p++; }
    if (p >= stop) return false;
    static const int16_t LENGTH[] = { 4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1, -1, -1, -1, -1 }, OFFSET[] = { 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1 },
      MATCH[] = { 1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1 };
    const int modes = *p++;
    if (modes & 3) return false;
    if (!chooseTable(lengths, modes >> 6, p, stop, LENGTH, 36, 6, 9, 36) || !chooseTable(offsets, modes >> 4 & 3, p, stop, OFFSET, 29, 5, 8, 32) || !chooseTable(matches, modes >> 2 & 3, p, stop, MATCH, 53, 6, 9, 53)) return false;
    static const uint32_t LENGTH_FROM[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32, 40, 48, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536 },
      MATCH_FROM[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 37, 39, 41, 43, 47, 51, 59, 67, 83, 99, 131, 259, 515, 1027, 2051, 4099, 8195, 16387, 32771, 65539 };
    static const uint8_t LENGTH_BITS[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 },
      MATCH_BITS[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
    Backwards b;
    if (!b.begin(p, (int)(stop - p))) return false;
    uint32_t l = b.read(lengths.log), o = b.read(offsets.log), m = b.read(matches.log);
    for (int i = 0; i < count; i++) {
      const State &ls = lengths.states[l], &os = offsets.states[o], &ms = matches.states[m];
      if (os.symbol > 30) return false;
      uint32_t back = (1u << os.symbol) + b.read(os.symbol);
      const uint32_t match = MATCH_FROM[ms.symbol] + b.read(MATCH_BITS[ms.symbol]), fresh = LENGTH_FROM[ls.symbol] + b.read(LENGTH_BITS[ls.symbol]);
      if (i + 1 < count) { l = ls.next + b.read(ls.bits); m = ms.next + b.read(ms.bits); o = os.next + b.read(os.bits); }
      if (b.at < 0) return false;
      // 1 to 3 mean: as far back as one of the last three times
      if (back > 3) { back -= 3; last[2] = last[1]; last[1] = last[0]; last[0] = back; }
      else {
        const int which = back - 1 + (fresh == 0);
        back = which == 3 ? last[0] - 1 : last[which];
        if (which) { if (which > 1) last[2] = last[1]; last[1] = last[0]; last[0] = back; }
      }
      if (fresh > (uint32_t)left || !copyLiterals(lit, fresh)) return false;
      lit += fresh; left -= fresh;
      if (!back || back > (size_t)(out - outBegin) || match > (size_t)(outEnd - out)) return false;
      const uint8_t *from = out - back;
      if (back >= match) memcpy(out, from, match); else for (uint32_t k = 0; k < match; k++) out[k] = from[k];   // may overlap with itself
      out += match;
    }
    return b.at == 0 && copyLiterals(lit, left);
  }

  bool frame() {
    if (end - in < 5) return false;
    in += 4;
    const int head = *in++, whole = head >> 5 & 1, more = (whole ? 0 : 1) + "\0\1\2\4"[head & 3] + (head >> 6 ? 1 << (head >> 6) : whole);   // window size, dictionary, length of it all
    if (head & 8 || head & 3 || end - in < more) return false;   // dictionaries are not used here
    in += more; codeBits = 0; lengths.log = offsets.log = matches.log = -1; last[0] = 1; last[1] = 4; last[2] = 8;
    for (bool final = false; !final;) {
      if (end - in < 3) return false;
      const uint32_t h = in[0] | in[1] << 8 | in[2] << 16; in += 3; final = h & 1; const int kind = h >> 1 & 3, size = h >> 3, stored = kind == 1 ? 1 : size;
      if (kind == 3 || stored > end - in) return false;
      if (kind == 0) { if (!copyLiterals(in, size)) return false; }
      else if (kind == 1) { if (size > outEnd - out) return false; memset(out, *in, size); out += size; }
      else if (!block(in, in + size)) return false;
      in += stored;
    }
    if (head & 4) { if (end - in < 4) return false; in += 4; }   // a checksum
    return true;
  }
};

}

bool isZstd(const uint8_t *p, size_t size) { return size >= 4 && p[0] == 0x28 && p[1] == 0xB5 && p[2] == 0x2F && p[3] == 0xFD; }
const char *unpackZstd(const uint8_t *from, size_t size, uint8_t *to, size_t room) {
  Zstd *z = (Zstd *)take(sizeof(Zstd));
  if (!z) return NO_MEMORY;
  z->in = from; z->end = from + size; z->out = z->outBegin = to; z->outEnd = to + room;
  z->lengths.states = z->lengthStates; z->offsets.states = z->offsetStates; z->matches.states = z->matchStates;
  bool ok = true;
  while (ok && z->in < z->end) ok = isZstd(z->in, z->end - z->in) && z->frame();
  ok = ok && z->out == z->outEnd;
  giveBack(z, sizeof(Zstd));
  return ok ? nullptr : DAMAGED;
}

}
}
