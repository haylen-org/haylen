#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::Ragdoll3D>> {
    static constexpr const char* kName = "haylen.Ragdoll3D";
    using Storage = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::Ragdoll3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Ragdoll3D` class of `haylen.physics3d`, ragdolls of the bones of a skeleton that fall limp, follow a pose with their motors or move along an animation. Parts count from one like a Lua array, and the user value of a ragdoll is the Lua world object, which hands out its bodies and joints.
class Ragdoll3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addRagdoll` of `PhysicsWorld3D`.
    static int addRagdoll(lua_State* L);

  private:
    using ScriptedRagdoll = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::Ragdoll3D>;
    using Ragdoll = haylen::physics3d::Ragdoll3D;

    static constexpr std::array<std::string_view, 12> kOptionFields{"skeleton", "parts", "position", "rotation", "motorFrequency", "motorDamping", "maxMotorTorque", "linearDamping", "angularDamping", "category", "mask", "group"};
    static constexpr std::array<std::string_view, 9> kPartFields{"bone", "shape", "position", "rotation", "mass", "axis", "swingLimit", "twistLower", "twistUpper"};
    static constexpr std::array<std::string_view, 2> kPlacementFields{"position", "rotation"};

    // Returns the ragdoll at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Ragdoll& check(lua_State* L);
    [[nodiscard]] static Ragdoll::Part readPart(lua_State* L, int index);

    // Reads an optional table `{position, rotation}` at the index.
    [[nodiscard]] static haylen::physics3d::Body3D::Transform readPlacement(lua_State* L, int index);

    // Reads a part counted from one at the index.
    [[nodiscard]] static std::size_t readPartIndex(lua_State* L, int index, const Ragdoll& ragdoll);

    static int getBody(lua_State* L);
    static int getJoint(lua_State* L);
    static int findPart(lua_State* L);
    static int setPose(lua_State* L);
    static int moveToPose(lua_State* L);
    static int driveToPose(lua_State* L);
    static int readPose(lua_State* L);
    static int getPartCount(lua_State* L);
    static int isKinematic(lua_State* L);
    static int setKinematic(lua_State* L);
    static int getModifier(lua_State* L);
    static int getMotorStrength(lua_State* L);
    static int setMotorStrength(lua_State* L);
    static int isValid(lua_State* L);
    static int destroy(lua_State* L);
};

} // namespace haylen::lua::physics3d
