#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::TrackedVehicle3D>> {
    static constexpr const char* kName = "haylen.TrackedVehicle3D";
    using Storage = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::TrackedVehicle3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `TrackedVehicle3D` class of `haylen.physics3d`, tanks and other vehicles on two tracks that drive in C++ in every step.
class TrackedVehicle3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addTrackedVehicle` of `PhysicsWorld3D`, whose vehicles keep their world alive.
    static int addTrackedVehicle(lua_State* L);

  private:
    using ScriptedVehicle = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::TrackedVehicle3D>;
    using Vehicle = haylen::physics3d::TrackedVehicle3D;

    static constexpr std::array<std::string_view, 5> kVehicleFields{"wheels", "leftTrack", "rightTrack", "engine", "gearbox"};
    static constexpr std::array<std::string_view, 2> kWheelFields{"longitudinalFriction", "lateralFriction"};
    static constexpr std::array<std::string_view, 6> kTrackFields{"wheels", "drivenWheel", "inertia", "angularDamping", "maxBrakeTorque", "differentialRatio"};

    static Vehicle::Options readOptions(lua_State* L, int index);
    static void readWheels(lua_State* L, int index, Vehicle::Options& options);
    static void readTrack(lua_State* L, int index, const char* field, Vehicle::Track& track);
};

} // namespace haylen::lua::physics3d
