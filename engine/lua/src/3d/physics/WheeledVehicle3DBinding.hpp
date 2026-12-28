#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::WheeledVehicle3D>> {
    static constexpr const char* kName = "haylen.WheeledVehicle3D";
    using Storage = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::WheeledVehicle3D>;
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
    using ScriptedVehicle = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::WheeledVehicle3D>;
    using Vehicle = haylen::physics3d::WheeledVehicle3D;

    static constexpr std::array<std::string_view, 11> kVehicleFields{"wheels", "engine", "gearbox", "differentials", "differentialLimitedSlipRatio", "antiRollBars", "lean", "steeringSpeed", "highSpeedLock", "highSpeed", "tractionControl"};
    static constexpr std::array<std::string_view, 6> kWheelFields{"steeringAxis", "maxSteerAngle", "maxBrakeTorque", "maxHandBrakeTorque", "longitudinalFriction", "lateralFriction"};
    static constexpr std::array<std::string_view, 6> kDifferentialFields{"leftWheel", "rightWheel", "ratio", "leftRightSplit", "limitedSlipRatio", "engineTorqueRatio"};
    static constexpr std::array<std::string_view, 3> kAntiRollBarFields{"leftWheel", "rightWheel", "stiffness"};
    static constexpr std::array<std::string_view, 3> kLeanFields{"maxAngle", "springConstant", "springDamping"};

    static Vehicle::Options readOptions(lua_State* L, int index);
    static void readWheels(lua_State* L, int index, Vehicle::Options& options);
    static void readDifferentials(lua_State* L, int index, Vehicle::Options& options);
    static void readAntiRollBars(lua_State* L, int index, Vehicle::Options& options);
    static void readLean(lua_State* L, int index, Vehicle::Options& options);
    static int getSteering(lua_State* L);
};

} // namespace haylen::lua::physics3d
