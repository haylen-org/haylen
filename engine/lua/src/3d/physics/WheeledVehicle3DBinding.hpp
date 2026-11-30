#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::WheeledVehicle3D>> {
    static constexpr const char* name = "haylen.WheeledVehicle3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::WheeledVehicle3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `WheeledVehicle3D` class of `haylen.physics3d`, cars and motorcycles that drive in C++ in every step.
class WheeledVehicle3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addWheeledVehicle` of `PhysicsWorld3D`, whose vehicles keep their world alive.
    static int addWheeledVehicle(lua_State* L);

  private:
    using ScriptedVehicle = ScriptedHelper3D<haylen::physics3d::WheeledVehicle3D>;
    using Vehicle = haylen::physics3d::WheeledVehicle3D;

    static constexpr std::array<std::string_view, 17> kVehicleFields{"shape", "position", "rotation", "mass", "centerOfMass", "category", "mask", "up", "forward", "maxPitchRollAngle", "wheels", "engine", "gearbox", "differentials", "differentialLimitedSlipRatio", "antiRollBars", "lean"};
    static constexpr std::array<std::string_view, 14> kWheelFields{"position", "suspensionDirection", "steeringAxis", "up", "forward", "suspensionMinLength", "suspensionMaxLength", "suspensionFrequency", "suspensionDamping", "radius", "width", "maxSteerAngle", "maxBrakeTorque", "maxHandBrakeTorque"};
    static constexpr std::array<std::string_view, 6> kDifferentialFields{"leftWheel", "rightWheel", "ratio", "leftRightSplit", "limitedSlipRatio", "engineTorqueRatio"};
    static constexpr std::array<std::string_view, 3> kAntiRollBarFields{"leftWheel", "rightWheel", "stiffness"};
    static constexpr std::array<std::string_view, 3> kLeanFields{"maxAngle", "springConstant", "springDamping"};

    // Returns the vehicle at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Vehicle& check(lua_State* L);

    static Vehicle::Options readOptions(lua_State* L, int index);
    static void readWheels(lua_State* L, int index, Vehicle::Options& options);
    static void readDifferentials(lua_State* L, int index, Vehicle::Options& options);
    static void readAntiRollBars(lua_State* L, int index, Vehicle::Options& options);
    static void readLean(lua_State* L, int index, Vehicle::Options& options);

    static int wheel(lua_State* L);
    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
    template <float Vehicle::Input::* Field> static int getInput(lua_State* L);
    template <float Vehicle::Input::* Field> static int setInput(lua_State* L);
    static int getRPM(lua_State* L);
    static int getGear(lua_State* L);
    static int setGear(lua_State* L);
    static int getWheelCount(lua_State* L);
    static int getBody(lua_State* L);
};

} // namespace haylen::lua::physics3d
