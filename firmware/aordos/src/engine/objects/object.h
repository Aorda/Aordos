// The base of everything a game can create, and the table that describes each class. See docs/engine.md.
#pragma once
#include "value.h"

namespace engine {

class World;
class Object;

struct Member {
  enum Kind : uint8_t { PROPERTY, EVENT } kind;
  enum Flag : uint8_t { READ_ONLY = 1, NO_SAVE = 2, NO_EFFECT = 4, SHARED = 8, FRAME = 16 };   // NO_EFFECT: remembered, but Aordos does nothing with it yet. SHARED: it lies in the Look of a part. FRAME: it is stored as a Frame
  const char *name;
  Type type;
  uint8_t flags;
  uint16_t offset;                                  // where the value is stored in the object, or in the Look, unless there are functions
  int8_t enumId;                                    // for ENUM
  Value (*get)(const Object &);                     // for values that are worked out
  void (*set)(Object &, const Value &);
};
struct Class {
  enum Flag : uint8_t { CREATABLE = 1, SERVICE = 2, LOOSE = 4 };   // LOOSE: only there so that scripts can use it. It remembers any property and does nothing
  const char *name; Class *base; uint8_t flags;
  const Member *members; int memberCount;
  Object *(*create)(World &);
  int first = 0, last = 0;                          // a class and everything below it have neighbouring numbers
};
inline bool isA(const Class &c, const Class &base) { return c.first >= base.first && c.first <= base.last; }

// Points to an object without keeping it alive. Gives nullptr once it is gone.
struct Link { uint32_t id = 0; };

// A value that a script attached to an object under a name of its own
struct Attribute { Text name, text; Value value; Link link; };

class Object {
public:
  const Class &cls;
  static World &world;                                          // there is only ever one game
  const uint32_t id;
  Object *parent = nullptr;
  Few<Object *> children;
  bool archivable = true;                                       // not a single bit like the others: the class table points to it
  bool destroyed : 1, watched : 1, late : 1, inWorkspace : 1;   // watched: a script listens to one of its events. late: see releaseLater
  bool jointed : 1;                                             // for parts: a joint may name it, so Physics has to ask all joints when it comes, goes or changes
  void *listeners = nullptr;                                    // belongs to the script layer
  Few<Attribute *> attributes;

  Object(World &w, const Class &c);
  virtual ~Object();
  static void *operator new(size_t n) noexcept { return take(n); }
  static void operator delete(void *p, size_t n) { giveBack(p, n); }

  const char *name() const { return ownName.size() ? ownName.get() : cls.name; }
  bool setName(const char *s, int n);                           // false when there is no memory
  void path(char *out, int size) const;                         // "Workspace.Tower.Door"

  void hold() { owners++; }
  void release();                                               // may delete the object
  void releaseLater();                                          // for moments when nothing may be deleted, such as Luau's clean-up. Cannot fail

  // Each returns nullptr when it worked, or the reason as text
  const char *setParent(Object *p);
  void destroy();
  void clearChildren();
  Object *clone();                                              // without parent, held once by the caller; nullptr if it cannot be copied or there is no memory
  bool stays() const;                                           // a service, or the game itself: cannot be moved, destroyed or copied
  bool canBeCopied() const { return archivable && !stays(); }

  bool isUnder(const Object *ancestor) const;
  Object *findChild(const char *name, bool deep = false) const;
  Object *findClass(const Class &c, bool exact = false, bool deep = false) const;

  Value get(const Member &m) const;
  const char *set(const Member &m, const Value &v);
  bool setAttribute(const char *name, const Value &v);          // NIL removes it; false when there is no memory
  Value getAttribute(const Attribute &a) const;
  void fire(const Member &event, const Value *args = nullptr, int count = 0);
  void changedProperty(const Member &m);                        // tells scripts; set() does this by itself

protected:
  virtual void changed(const Member &) {}                       // a stored property has a new value
  virtual void entered() {}                                     // it is now part of the Workspace
  virtual void left() {}
  virtual void childAdded(Object *) {}
  virtual void childRemoved(Object *) {}
  friend class World;
private:
  int owners = 0;
  Text ownName;
  void tell(bool nowIn);
  const char *move(Object *p);
  void finish();
};

// Holds an object while this lives, for code that fires events and goes on with it afterwards. A handler may remove anything
struct Held { Object *o; Held(Object *x) : o(x) { if (o) o->hold(); } ~Held() { if (o) o->release(); } Held(const Held &) = delete; };

extern Class ObjectClass;
extern const Member OBJECT_MEMBERS[];
enum { M_ClassName, M_Name, M_Parent, M_Archivable, M_Changed, M_ChildAdded, M_ChildRemoved, M_DescendantAdded, M_DescendantRemoving, M_AncestryChanged, M_Destroying };

// Shorthands for the tables
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#define STORED(cls, field, name, type) { Member::PROPERTY, name, Type::type, 0, (uint16_t)offsetof(cls, field), 0, nullptr, nullptr }
#define UNUSED(cls, field, name, type) { Member::PROPERTY, name, Type::type, Member::NO_EFFECT, (uint16_t)offsetof(cls, field), 0, nullptr, nullptr }
#define ENUMERATED(cls, field, name, e) { Member::PROPERTY, name, Type::ENUM, 0, (uint16_t)offsetof(cls, field), e, nullptr, nullptr }
#define FRAMED(cls, field, name) { Member::PROPERTY, name, Type::CFRAME, Member::FRAME, (uint16_t)offsetof(cls, field), 0, nullptr, nullptr }
// The same three for what parts have in common
#define LOOKS(field, name, type) { Member::PROPERTY, name, Type::type, Member::SHARED, (uint16_t)offsetof(Look, field), 0, nullptr, nullptr }
#define LOOKU(field, name, type) { Member::PROPERTY, name, Type::type, Member::SHARED | Member::NO_EFFECT, (uint16_t)offsetof(Look, field), 0, nullptr, nullptr }
#define LOOKE(field, name, e) { Member::PROPERTY, name, Type::ENUM, Member::SHARED, (uint16_t)offsetof(Look, field), e, nullptr, nullptr }
// A property that holds another object, which must be of this class. Others are refused, so that the engine can rely on it
enum Needed { ANY_OBJECT, NEEDS_PART, NEEDS_MODEL, NEEDS_CAMERA };
#define REFERENCE(cls, field, name, needed) { Member::PROPERTY, name, Type::OBJECT, 0, (uint16_t)offsetof(cls, field), needed, nullptr, nullptr }
#define WORKED_OUT(name, type, get, set) { Member::PROPERTY, name, Type::type, Member::NO_SAVE, 0, 0, get, set }
#define COPIED(name, type, get, set) { Member::PROPERTY, name, Type::type, 0, 0, 0, get, set }   // the same, but nothing else holds this value, so a clone needs it
#define READABLE(name, type, get) { Member::PROPERTY, name, Type::type, Member::READ_ONLY | Member::NO_SAVE, 0, 0, get, nullptr }
#define EVENT(name) { Member::EVENT, name, Type::NIL, 0, 0, 0, nullptr, nullptr }
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define BUILDER(T, C) [](World &w) -> Object * { return new T(w, C); }
#define CLASS(var, name, base, flags, members, T) Class var = { name, &base, flags, members, COUNT(members), BUILDER(T, var) }
#define PLAIN(var, name, base, flags, T) Class var = { name, &base, flags, nullptr, 0, BUILDER(T, var) }

}
