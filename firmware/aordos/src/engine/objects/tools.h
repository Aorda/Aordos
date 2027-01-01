// What old Roblox levels live on: tools in the hand, explosions, rockets, messages, and small classes that are only
// there so that scripts do not stumble over them.
#pragma once
#include "classes.h"

namespace engine {

class Tool : public Model { public: bool enabled = true, needsHandle = true, canDrop = true; CF grip = IDENTITY; Text tip, texture; uint32_t born; Tool(World &w, const Class &c); void regrip(); protected: void changed(const Member &) override { regrip(); } };
class HopperBin : public Object { public: int kind = 0; Text texture; uint32_t born; HopperBin(World &w, const Class &c); };   // the oldest kind of tool: only a script
class MouseObject : public Object { public: V3 hit = {}, from = {}; Link target; float x = 400, y = 240; Text icon; using Object::Object; };
// The mouse that a tool gets when it is taken. It ends with the tool, and so do the connections that its script made
Object *newMouse(World &w, Player &p); void endMouse(World &w, Player &p);
class Explosion : public Object { public: V3 position = {}; float radius = 4, pressure = 500000, breaks = 1; int kind = 1; using Object::Object; protected: void entered() override; };
// Pushes the part it is in, in every physics step, unless that sleeps and it has nothing against it
class BodyMover : public Object { public: V3 goal = {}, limit = { 4000, 4000, 4000 }; float strength = 1250, damping = 1250; using Object::Object; void push(float dt); void pushPlayer(float dt); protected: void entered() override; void left() override; void changed(const Member &) override; };
class ClickDetector : public Object { public: float reach = 32; using Object::Object; };
class Message : public Object { public: Text text; using Object::Object; protected: void entered() override; void left() override; };

extern Class ToolClass, HopperBinClass, BackpackClass, MouseClass, ExplosionClass, BodyMoverClass, BodyVelocityClass, BodyForceClass, BodyPositionClass, ForceFieldClass, ClickDetectorClass, MessageClass, HintClass, LooseClass;
#define LOOSE_CLASSES(X) X(Decal) X(Texture) X(Sound) X(SpecialMesh) X(BlockMesh) X(CylinderMesh) X(Fire) X(Smoke) X(Sparkles) X(PointLight) X(SpotLight) X(SurfaceLight) X(Sky) X(ParticleEmitter) X(SelectionBox) \
  X(BodyGyro) X(BodyAngularVelocity) X(BodyThrust) X(Hat) X(Accessory) X(Shirt) X(Pants) X(ShirtGraphic) X(BodyColors) X(CharacterMesh) X(StarterGear) X(Animation) X(Animator) X(TouchTransmitter) \
  X(ScreenGui) X(BillboardGui) X(SurfaceGui) X(Frame) X(TextLabel) X(TextButton) X(ImageLabel) X(ImageButton) X(BrickColorValue) X(IntConstrainedValue) X(DoubleConstrainedValue)
// Services that have nothing to do here. Scripts can get them, and every call to them gives nothing
#define LOOSE_SERVICES(X) X(ContentProvider) X(InsertService) X(BadgeService) X(GamePassService) X(JointsService) X(MarketplaceService) X(TeleportService) X(PhysicsService) X(Chat) X(TestService) X(PointsService) X(ContextActionService) X(GuiService)
#define X(n) extern Class n##Class;
LOOSE_CLASSES(X) LOOSE_SERVICES(X)
#undef X

extern const Member TOOL_MEMBERS[], HOPPER_MEMBERS[], MOUSE_MEMBERS[], EXPLOSION_MEMBERS[], CLICK_MEMBERS[];
enum { TO_Activated, TO_Deactivated, TO_Equipped, TO_Unequipped };
enum { HB_Selected, HB_Deselected };
enum { MO_Button1Down, MO_Button1Up, MO_Move, MO_KeyDown, MO_KeyUp };
enum { EX_Hit };
enum { CD_MouseClick };

}
