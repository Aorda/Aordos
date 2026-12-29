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

enum class Type : uint8_t { NIL, BOOL, INT, FLOAT, NUMBER, TEXT, VECTOR3, VECTOR2, CFRAME, COLOR, ENUM, OBJECT };

struct Value {
  Type type = Type::NIL;
  int length = 0;                 // TEXT: bytes, without the 0 at the end
  union { bool b; double n; const char *text; V3 v; CF cf; const EnumItem *item; Object *object; };
  Value() : n(0) {}
  static Value of(bool x) { Value v; v.type = Type::BOOL; v.b = x; return v; }
  static Value of(double x) { Value v; v.type = Type::NUMBER; v.n = x; return v; }
  static Value of(int x) { Value v; v.type = Type::INT; v.n = x; return v; }
  static Value of(V3 x) { Value v; v.type = Type::VECTOR3; v.v = x; return v; }
  static Value of(const CF &x) { Value v; v.type = Type::CFRAME; v.cf = x; return v; }
  static Value color(V3 x) { Value v; v.type = Type::COLOR; v.v = x; return v; }
  static Value of(Object *x) { Value v; v.type = Type::OBJECT; v.object = x; return v; }
  static Value of(const EnumItem *x) { Value v; v.type = Type::ENUM; v.item = x; return v; }
  static Value of(const char *x) { Value v; v.type = Type::TEXT; v.text = x; v.length = strlen(x); return v; }
};

// A piece of text that belongs to an object
class Text {
public:
  ~Text() { set(nullptr, 0); }
  bool set(const char *s, int n) {
    char *copy = nullptr;
    if (n) { copy = (char *)take(n + 1); if (!copy) return false; memcpy(copy, s, n); }
    giveBack(chars, length + 1);
    chars = copy; length = n;
    return true;
  }
  const char *get() const { return chars ? chars : ""; }
  int size() const { return length; }
private:
  char *chars = nullptr; int length = 0;
};

}
