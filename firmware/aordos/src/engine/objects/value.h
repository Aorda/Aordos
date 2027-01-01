// The kinds of values a property can have, and one value of any kind.
#pragma once
#include <stdint.h>
#include <string.h>
#include "../math.h"
#include "../memory.h"

namespace engine {

class Object;
struct EnumType;
struct EnumItem { const char *name; int value; const EnumType *type; };
struct EnumType { const char *name; const EnumItem *items; int count; };
extern const EnumType ENUMS[];
#include "enum_ids.h"
const EnumItem *findItem(const EnumType &type, int value);
const EnumItem *findItem(const EnumType &type, const char *name);

// Roblox's old named colours. palette: its place in BrickColor.palette, or -1
struct BrickColor { int16_t number, palette; struct { uint8_t r, g, b; } color; const char *name; };
inline V3 colorFrom(uint8_t r, uint8_t g, uint8_t b) { return { r / 255.0f, g / 255.0f, b / 255.0f }; }   // exactly what Color3.fromRGB gives, so that == works
const BrickColor *brickColor(int number);                // nullptr when there is none
const BrickColor *brickColor(const char *name);
const BrickColor *nearestBrickColor(V3 color);           // of the palette
const BrickColor *brickColorAt(int i);                   // all of them, until it returns nullptr

enum class Type : uint8_t { NIL, BOOL, INT, FLOAT, NUMBER, TEXT, VECTOR3, VECTOR2, CFRAME, COLOR, ENUM, OBJECT, BRICK };

struct Value {
  Type type = Type::NIL;
  int length = 0;                 // TEXT: bytes, without the 0 at the end
  union { bool b; double n; const char *text; V3 v; CF cf; const EnumItem *item; Object *object; const BrickColor *brick; };
  Value() : n(0) {}
  static Value of(bool x) { Value v; v.type = Type::BOOL; v.b = x; return v; }
  static Value of(double x) { Value v; v.type = Type::NUMBER; v.n = x; return v; }
  static Value of(int x) { Value v; v.type = Type::INT; v.n = x; return v; }
  static Value of(V3 x) { Value v; v.type = Type::VECTOR3; v.v = x; return v; }
  static Value of(const CF &x) { Value v; v.type = Type::CFRAME; v.cf = x; return v; }
  static Value color(V3 x) { Value v; v.type = Type::COLOR; v.v = x; return v; }
  static Value of(Object *x) { Value v; v.type = Type::OBJECT; v.object = x; return v; }
  static Value of(const EnumItem *x) { Value v; v.type = Type::ENUM; v.item = x; return v; }
  static Value of(const BrickColor *x) { Value v; v.type = Type::BRICK; v.brick = x; return v; }
  static Value of(const char *x) { Value v; v.type = Type::TEXT; v.text = x; v.length = strlen(x); return v; }
};

// A piece of text that belongs to an object. Equal ones are kept only once: a level has hundreds of parts with the same name,
// and every robot has the same scripts
struct SharedText { SharedText *next; uint32_t hash; int users, length; char chars[4]; };
class Text {
public:
  Text() {}
  Text(const Text &) = delete;
  ~Text() { set(nullptr, 0); }
  bool set(const char *s, int n);   // false: no memory, and the old text stays
  const char *get() const { return shared ? shared->chars : ""; }
  int size() const { return shared ? shared->length : 0; }
private:
  SharedText *shared = nullptr;
};

}
