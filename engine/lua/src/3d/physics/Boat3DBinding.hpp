#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Boat3D>> {
    static constexpr const char* kName = "haylen.Boat3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Boat3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Boat3D` class of `haylen.physics3d`, boats that float on water and that their propeller and rudder drive in C++ in every step.
class Boat3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addBoat` of `PhysicsWorld3D`, whose boats keep their world, their body and their water alive.
    static int addBoat(lua_State* L);

  private:
    using ScriptedBoat = ScriptedHelper3D<haylen::physics3d::Boat3D>;
    using Boat = haylen::physics3d::Boat3D;

    // The places in the user value of a boat, a table that keeps the Lua objects it refers to.
    static constexpr int kWorldSlot = 1;
    static constexpr int kBodySlot = 2;
    static constexpr int kWaterSlot = 3;

    static constexpr std::array<std::string_view, 10> kBoatFields{"body", "water", "thrustPoint", "forward", "up", "maxThrust", "maxRudderAngle", "forwardDrag", "sideDrag", "turnDrag"};

    // Returns the boat at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Boat& check(lua_State* L);

    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
    template <float Boat::Input::* Field> static int getInput(lua_State* L);
    template <float Boat::Input::* Field> static int setInput(lua_State* L);
    static int isInWater(lua_State* L);

    // Pushes the Lua object at the slot of the user value of the boat at index 1.
    template <int Slot> static int getSlot(lua_State* L);
};

} // namespace haylen::lua::physics3d
