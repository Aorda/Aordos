// Reads Roblox's binary place files (.rbxl) piece by piece, and says what is in them. It knows no world and makes no objects:
// place.cpp does that, and whoever wants something else from a file can use the same. The format is described at
// https://dom.rojo.space/binary.html
//   Pieces file(source);
//   while (file.next(Pieces::OBJECTS | Pieces::PROPERTY)) { ... Objects o(file.piece); or Property p(file.piece); }
//   if (file.problem) ...
#pragma once
#include "../objects/object.h"

namespace files { struct File; }
namespace engine {
namespace place {

extern const char UNREADABLE[];   // the other reasons are in unpack.h

// Where a file lies
struct Source {
  virtual size_t size() = 0;
  virtual bool read(size_t at, void *to, size_t n) = 0;                // false: not all of it could be read
  virtual const uint8_t *look(size_t, size_t) { return nullptr; }      // the same without a copy, for what is in the memory anyway. Otherwise nullptr
};
struct InMemory : Source {
  const uint8_t *data; size_t length;
  InMemory(const void *d = nullptr, size_t n = 0) : data((const uint8_t *)d), length(n) {}
  size_t size() override { return length; }
  bool read(size_t at, void *to, size_t n) override { const uint8_t *p = look(at, n); if (p) memcpy(to, p, n); return p; }
  const uint8_t *look(size_t at, size_t n) override { return at <= length && n <= length - at ? data + at : nullptr; }
};
struct OnChip : Source {          // a file by its name, see core/files.h
  OnChip() {}
  OnChip(const OnChip &) = delete;
  ~OnChip();
  bool open(const char *name);    // reads all of it once, to see if it is undamaged. When false, files::why() says why
  size_t size() override;
  bool read(size_t at, void *to, size_t n) override;
private:
  files::File *file = nullptr;
};

// Goes through one unpacked piece. Reading too far is noticed and gives zeros.
struct Reader {
  const uint8_t *at = nullptr, *end = nullptr; bool bad = false;
  bool has(size_t n) { if (n > (size_t)(end - at)) { bad = true; return false; } return true; }
  const uint8_t *skip(size_t n) { if (!has(n)) return nullptr; const uint8_t *p = at; at += n; return p; }
  uint8_t byte() { return has(1) ? *at++ : 0; }
  uint32_t number();
  const char *text(uint32_t &n);      // without a zero byte at the end
  void name(char (&to)[40]);          // a text as a name, cut off if it is too long
};

// The pieces of a file, one at a time. A file that was packed once more as a whole ('AORZ', its full size, zstd), like those
// that belong to Aordos, is unpacked first
class Pieces {
public:
  enum Kind : uint8_t { OBJECTS = 1, PROPERTY = 2, PARENTS = 4, ALL = 7 };
  explicit Pieces(Source &s, size_t largest = 16 * 1024 * 1024) : from(&s), largest(largest) {}   // larger pieces are refused
  Pieces(const Pieces &) = delete;
  ~Pieces();
  bool start();                       // only looks at the beginning. next() does it too
  bool next(int wanted = ALL);        // the next piece of these kinds. false at the end, and when something is wrong
  const char *problem = nullptr;      // what is wrong
  Kind kind = ALL; Reader piece;      // what next() has found. It is gone after the next call
  uint32_t objects = 0;               // how many there should be, but a damaged file may say anything
  float done() { const size_t n = from->size(); return over || !n ? 1 : (float)at / n; }   // how far it is, 0 to 1
private:
  Source *from; InMemory unpacked; void *whole = nullptr; size_t largest, at = 0; bool over = false;
  uint8_t *room = nullptr; size_t roomSize = 0;
  uint8_t *fetch(size_t from, size_t n); void letGo();
  bool unpackAll(); bool use(size_t from, uint32_t packed, uint32_t full);
};

// ---- The three kinds of pieces ----
struct Objects {                      // all objects of one class
  uint32_t group; char name[40];      // the other pieces know the class by the number of its group, below MOST_GROUPS
  int count; bool bad;                // bad: the piece is damaged. Look at it first
  explicit Objects(Reader r);
  int32_t next();                     // the number of the next object. Call it "count" times
  bool inOrder(int32_t &first) const; // are they first, first + 1, first + 2, ...? Most files are like that
private:
  const uint8_t *list = nullptr; int i = 0; int32_t sum = 0;
};
const uint32_t MOST_GROUPS = 4001;

struct Parents {                      // who belongs to whom
  int count; bool bad;
  explicit Parents(Reader r);
  void next(int32_t &child, int32_t &parent);   // parent -1: none
private:
  const uint8_t *a = nullptr, *b = nullptr; int i = 0;
  int32_t lastChild = 0, lastParent = 0;
};

struct Property {                     // one property of all objects of one class
  enum Kind : uint8_t { TEXT = 1, BOOL, INT, FLOAT, NUMBER, BRICK = 0x0B, COLOR, VECTOR2, VECTOR3, CFRAME = 0x10, ENUM = 0x12, REF, COLOR8 = 0x1A };
  uint32_t group; char name[40]; Kind kind;
  bool bad;                           // the piece is damaged. Look at it after the constructor, after begin() and after the last next()
  explicit Property(Reader r);
  bool begin(int count);              // before the first value; count: how many objects its group has. false: damaged, or a kind that no property of Aordos has
  // The value of the next object. A text lies in the piece, without a zero byte at the end. A BRICK becomes a colour, or NIL if
  // there is no such colour. ENUM and REF stay NIL, see fits() and "number"
  Value next();
  int32_t number = 0;                 // REF: the number of the object it means, or -1. ENUM: the number of the item. BRICK: the number of the colour
private:
  Reader rest; const uint8_t *list[3] = {}; int n = 0, i = 0;
};

// ---- What the names in a file mean for Aordos ----
bool isPlace(const uint8_t *file, size_t size);
const char *relative(const char *name);                            // the class that Aordos uses instead of this one, or the same name
const Class *classFor(const char *name);                           // of the objects that this class of a file becomes. nullptr: they are left out
const Member *propertyFor(const Class &c, const char *name);       // nullptr: Aordos has nothing like that, or it would have no effect
bool fits(const Member &m, const Property &p, Value &v);           // makes an ENUM complete. false: this property cannot have that value

}
}
