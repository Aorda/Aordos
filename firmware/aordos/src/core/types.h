// Luau types that apps and games share. They behave exactly like Roblox's.
#pragma once
#include <stdint.h>

struct lua_State;

namespace types {

// Every kind of userdata in Aordos has its own number, so a wrong one is noticed at once
enum Tag { COLOR3 = 1, CFRAME, VECTOR2, OBJECT, SIGNAL, CONNECTION, ENUM_ITEM, ENUM_TYPE, ENUMS_, RANDOM, RAYCAST_PARAMS, RAYCAST_RESULT, BRICK_COLOR, TWEEN_INFO };

struct Color3 { float r, g, b; };
void add(lua_State *L);
void pushColor3(lua_State *L, Color3 c);
Color3 toColor3(lua_State *L, int arg);   // raises an error if it is not one

// Makes the metatable for a tag: functions by name, plus the name typeof shows
struct Function { const char *name; int (*f)(lua_State *); };
void newType(lua_State *L, Tag tag, const char *name, const Function *meta);
void *check(lua_State *L, int arg, Tag tag, const char *name);
[[noreturn]] void wrongMember(lua_State *L, const char *type, const char *key);

}
