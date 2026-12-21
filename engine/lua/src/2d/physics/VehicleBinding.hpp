#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::physics2d {
class TopDownVehicle2D;
}

namespace haylen::physics2d {
class Vehicle2D;
}

namespace haylen::lua::physics2d {
// Installs the `Vehicle2D` and `TopDownVehicle2D` classes of `haylen.physics2d`: a car seen from the side on springy suspension and a car seen from above with tires that grip and drift. Both own their bodies, which go with them.
class VehicleBinding final {
  public:
    static void install(lua_State* L);

    // The methods `world:addVehicle` and `world:addTopDownVehicle`, which take the world at index 1.
    static int addVehicle(lua_State* L);
    static int addTopDownVehicle(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 23> kVehicleFields{"position", "chassisWidth", "chassisHeight", "wheelRadius", "rearWheel", "frontWheel", "density", "wheelDensity", "wheelFriction", "suspensionFrequency", "suspensionDamping", "suspensionTravel", "acceleration", "topSpeed", "brakeAcceleration", "centerOfMass", "airControl", "antiRoll", "drive", "category", "mask", "group", "bullet"};
    static constexpr std::array<std::string_view, 26> kTopDownFields{"position", "rotation", "length", "width", "density", "friction", "restitution", "frontAxle", "rearAxle", "acceleration", "reverseAcceleration", "topSpeed", "reverseSpeed", "brakeAcceleration", "grip", "handBrakeGrip", "maxSteerAngle", "steeringSpeed", "highSpeedLock", "rollingDrag", "angularDamping", "drive", "category", "mask", "group", "bullet"};

    [[nodiscard]] static haylen::physics2d::Vehicle2D& checkVehicle(lua_State* L);
    [[nodiscard]] static haylen::physics2d::TopDownVehicle2D& checkTopDown(lua_State* L);

    static int vehicleBody(lua_State* L);
    static int vehicleRearWheel(lua_State* L);
    static int vehicleFrontWheel(lua_State* L);
    static int vehicleJoints(lua_State* L);
    static int vehicleGetForward(lua_State* L);
    static int vehicleSetForward(lua_State* L);
    static int vehicleGetBrake(lua_State* L);
    static int vehicleSetBrake(lua_State* L);
    static int vehicleOnGround(lua_State* L);
    static int vehicleSpeed(lua_State* L);
    static int vehicleDrive(lua_State* L);
    static int vehicleDestroy(lua_State* L);
    static int vehicleValid(lua_State* L);

    static int topDownBody(lua_State* L);
    static int topDownGetForward(lua_State* L);
    static int topDownSetForward(lua_State* L);
    static int topDownGetRight(lua_State* L);
    static int topDownSetRight(lua_State* L);
    static int topDownGetBrake(lua_State* L);
    static int topDownSetBrake(lua_State* L);
    static int topDownGetHandBrake(lua_State* L);
    static int topDownSetHandBrake(lua_State* L);
    static int topDownSteeringAngle(lua_State* L);
    static int topDownSpeed(lua_State* L);
    static int topDownSlip(lua_State* L);
    static int topDownDrifting(lua_State* L);
    static int topDownDestroy(lua_State* L);
    static int topDownValid(lua_State* L);
};

} // namespace haylen::lua::physics2d
