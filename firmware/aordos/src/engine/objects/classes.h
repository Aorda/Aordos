// The classes Aordos supports. Each has a table in classes.cpp; adding a property there is one line.
#pragma once
#include "../physics/physics.h"
#include "object.h"
#include "shared.h"

namespace engine {

class Model;
class Humanoid;

class BasePart : public Object {
public:
  const Look *look = &PLAIN_LOOK;             // size, colour and all that: shared with the parts that are like it
  V3 spot = {}; const Turn *turn = &PLAIN_TURN;   // its place, but only while it is not in the Workspace
  int body = -1;                              // its number in the scene while it is in the Workspace
  using Object::Object;
  ~BasePart() { letGo(look); letGo(turn); }
  CF where() const;                           // where it is now
  float mass() const { const V3 s = look->size; return s.x * s.y * s.z * 0.7f; }   // without what it is joined to
  bool keep(const CF &c);                     // remembers its place. false: no memory for the rotation, and the old one stays
  bool wear(Look l) { l.size = { fmaxf(l.size.x, 0.05f), fmaxf(l.size.y, 0.05f), fmaxf(l.size.z, 0.05f) }; return become(look, l); }   // false: no memory, and nothing has changed
  template <class F> bool restyle(F f) { Look l = *look; f(l); return wear(l); }   // the same, and f changes what it should
  virtual Shape shape() const { return BOX; }
  void place(const CF &c, bool tell = true);  // moves it
  void tellPlace();                           // scripts hear that it was moved
  int leader();                               // the body that leads it and everything it is joined to; -1 if that cannot move, or it is not in the Workspace
  static void add(Class &c);
protected:
  void changed(const Member &m) override;
  void entered() override; void left() override;
  void childAdded(Object *c) override { around(c); } void childRemoved(Object *c) override { around(c); }
  void show();                                // copies everything to the body
  void around(Object *child);                 // it came or went: perhaps it is a face, or pushes this part
};
class Part : public BasePart { public: using BasePart::BasePart; Shape shape() const override; };
class WedgePart : public BasePart { public: using BasePart::BasePart; Shape shape() const override { return WEDGE; } };
class CornerWedgePart : public BasePart { public: using BasePart::BasePart; Shape shape() const override { return CORNER_WEDGE; } };
class SpawnLocation : public Part { public: bool enabled = true, neutral = true, changes = false; int duration = 10, team = 194; using Part::Part; };

class Model : public Object {
public:
  Link primary; Frame worldPivot;
  Humanoid *human = nullptr;                  // remembered, so that no part has to search for it
  using Object::Object;
  CF pivot() const; bool pivotTo(const CF &c);   // false when there is no memory; then nothing has moved
  bool bounds(CF &cf, V3 &size) const;        // false when it has no parts
protected:
  void childAdded(Object *c) override; void childRemoved(Object *c) override;
};

class JointInstance : public Object, public Joint {
public:
  bool measured = false;                      // WeldConstraint: knows how the parts lie to each other
  Link part0, part1; Frame c0, c1;
  using Object::Object;
  void refresh();                             // looks up the bodies again
  void name();                                // tells both parts that a joint names them
  CF between() const override { return c0.get() * inverse(c1.get()); }
protected:
  void changed(const Member &) override;
  void entered() override; void left() override;
};
class MotorInstance : public JointInstance {   // it can move in every step
public:
  float current = 0, desired = 0, fastest = 0;  // CurrentAngle, DesiredAngle and MaxVelocity, which is per step of 1/30 second
  CF transform = IDENTITY;
  MotorInstance(World &w, const Class &c) : JointInstance(w, c) { moves = true; }
  CF between() const override { return c0.get() * transform * inverse(c1.get()); }
protected:
  void changed(const Member &) override;
};

class Humanoid : public Object {
public:
  float health = 100, maxHealth = 100, walkSpeed = 16, jumpPower = 50, jumpHeight = 7.2f, hipHeight = 0;
  bool useJumpPower = true, autoRotate = true, jump = false, platformStand = false, sit = false, dead = false;
  int state = 8;
  bool breaks = true, needsNeck = true;       // BreakJointsOnDeath, RequiresNeck
  V3 moveDirection = {}, goal = {}; bool hasGoal = false; float goalTime = 0;
  Walker walker; float stride = 0, amount = 0;
  using Object::Object;
  ~Humanoid();
  void before();                              // before a physics step: wishes go to the walker
  void after(float dt);                       // after it: events and falling
  void animate(float dt);                     // swings arms and legs
  void setHealth(float h);
  BasePart *root() const;
protected:
  void changed(const Member &m) override;
  void entered() override; void left() override;
private:
  bool attach(); void detach(); void setState(int s);
  Link limbs[4], neck; bool attached = false; void fallApart();
public:
  V3 target = {}; float toldPace = 0; bool holding = false; float swing = 0;   // where it aims, whether a tool is in its right hand, and how much is left of a blow with it, from 1 to 0
};

class Camera : public Object { public: CF cf = lookAt({ 0, 20, 30 }, { 0, 5, 0 }), focus = IDENTITY; float fov = 70; int type = 5; Link subject; using Object::Object; };
class Team : public Object { public: int color = 1, score = 0; bool assigns = true, colors = true; using Object::Object; };
class Player : public Object { public: Link character, team, mouse, toolMouse, held; int side = 194; bool neutral = true; double userId = 1; float respawn = -1; using Object::Object; };   // side: the colour of their team
class Players : public Object { public: Link local; bool autoLoad = true; float respawnTime = 5; using Object::Object; Player *join(const char *name); void announce(Player &p); void spawn(Player &p); void step(float dt); void holdTool(Player &p); void equip(Player &p, Object *tool); };
class Workspace : public Model { public: Link camera; float gravity = 196.2f, bottom = -500; bool falling = true; int signals = 2; using Model::Model; protected: void changed(const Member &m) override; };
class Lighting : public Object {
public:
  float clock = 14, brightness = 2, fogStart = 0, fogEnd = 100000, latitude = 0; V3 ambient = { 0.27f, 0.27f, 0.27f }, outdoor = { 0.5f, 0.5f, 0.5f }, fog = { 0.75f, 0.75f, 0.75f }; bool shadows = true;
  using Object::Object; void apply();
protected: void changed(const Member &) override { apply(); }
};
class DataModel : public Object { public: using Object::Object; };
class Service : public Object { public: using Object::Object; };
class Folder : public Object { public: using Object::Object; };

class BoolValue : public Object { public: bool value = false; using Object::Object; };
class IntValue : public Object { public: int value = 0; using Object::Object; };
class NumberValue : public Object { public: double value = 0; using Object::Object; };
class StringValue : public Object { public: Text value; using Object::Object; };
class ObjectValue : public Object { public: Link value; using Object::Object; };
class Vector3Value : public Object { public: V3 value = {}; using Object::Object; };
class CFrameValue : public Object { public: CF value = IDENTITY; using Object::Object; };
class Color3Value : public Object { public: V3 value = {}; using Object::Object; };

class BaseScript : public Object { public: Text source; bool enabled = true, started = false; using Object::Object; protected: void entered() override; void changed(const Member &) override; };
class InputObject : public Object { public: int key = 0, input = 22, state = 4; V3 position = {}, delta = {}; using Object::Object; };
class Bindable : public Object { public: using Object::Object; };   // BindableEvent, RemoteEvent: on Aordos both ends are here

class Tween : public Object {
public:
  struct Track { const Member *property; Value from, to; };
  Link target; List<Track> tracks; float length = 1, delay = 0; int style = 3, direction = 1, repeats = 0; bool reverses = false;
  float time = 0; int state = 0;
  using Object::Object;
  void play(); void stop(bool cancel); bool step(float dt);   // false when it is finished
};
float ease(int style, int direction, float t);
void breakJoints(Object *const *of, int n);   // removes all joints and bonds of these parts, of all parts below them, and all joints below them

extern Class TeamClass, StringValueClass, PVInstanceClass, BasePartClass, PartClass, WedgePartClass, CornerWedgeClass, SpawnClass, TerrainClass, ModelClass, WorkspaceClass, JointClass, MotorClass, WeldClass, WeldConstraintClass,
  HumanoidClass, CameraClass, PlayerClass, PlayersClass, LightingClass, DataModelClass, BaseScriptClass, ScriptClass, LocalScriptClass, ModuleScriptClass, InputObjectClass, TweenClass,
  RunServiceClass, UserInputServiceClass, BindableEventClass, RemoteEventClass, ValueBaseClass, LuaSourceClass;
// Events that the engine itself fires
extern const Member BASEPART_MEMBERS[], HUMANOID_MEMBERS[], PLAYERS_MEMBERS[], PLAYER_MEMBERS[], RUN_MEMBERS[], INPUT_MEMBERS[], TWEEN_MEMBERS[], BINDABLE_MEMBERS[], REMOTE_MEMBERS[], VALUE_CHANGED[];
enum { P_CFrame, P_Position, P_Touched, P_TouchEnded, P_Size, P_Color };
enum { H_Health, H_Died, H_HealthChanged, H_StateChanged, H_Running, H_Jumping, H_FreeFalling, H_MoveToFinished, H_Touched };
enum { PS_PlayerAdded, PS_PlayerRemoving };
enum { PL_CharacterAdded, PL_CharacterRemoving, PL_Character };
enum { R_Heartbeat, R_Stepped, R_RenderStepped, R_PreSimulation, R_PostSimulation, R_PreRender, R_PreAnimation };
enum { I_Began, I_Changed, I_Ended, I_JumpRequest };
enum { T_Completed, T_PlaybackState };

}
