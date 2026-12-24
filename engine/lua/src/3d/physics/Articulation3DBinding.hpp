#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Articulation3D>> {
    static constexpr const char* kName = "haylen.Articulation3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Articulation3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Articulation3D` class of `haylen.physics3d`, trees of links in reduced coordinates whose joints never open. Links count from one like a Lua array, and the user value of an articulation is the Lua world object, which hands out the bodies of its links.
class Articulation3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addArticulation` of `PhysicsWorld3D`.
    static int addArticulation(lua_State* L);

  private:
    using ScriptedArticulation = ScriptedHelper3D<haylen::physics3d::Articulation3D>;
    using Articulation = haylen::physics3d::Articulation3D;
    using Body = haylen::physics3d::Body3D;

    static constexpr std::array<std::string_view, 8> kOptionFields{"links", "substeps", "iterations", "category", "mask", "group", "parent", "sleepEnabled"};
    static constexpr std::array<std::string_view, 14> kLinkFields{"parent", "joint", "shape", "position", "rotation", "mass", "point", "axis", "lower", "upper", "swingLimit", "damping", "stiffness", "friction"};

    // Returns the articulation at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Articulation& check(lua_State* L);
    [[nodiscard]] static Articulation::Link readLink(lua_State* L, int index);

    // Reads a link counted from one at the index.
    [[nodiscard]] static std::size_t readLinkIndex(lua_State* L, int index, const Articulation& articulation);

    static int getLink(lua_State* L);
    static int getJointType(lua_State* L);
    static int getJointPosition(lua_State* L);
    static int setJointPosition(lua_State* L);
    static int getJointVelocity(lua_State* L);
    static int setJointVelocity(lua_State* L);
    static int getJointRotation(lua_State* L);
    static int setJointRotation(lua_State* L);
    static int getJointAngularVelocity(lua_State* L);
    static int setJointAngularVelocity(lua_State* L);
    static int setJointTarget(lua_State* L);
    static int applyForce(lua_State* L);
    static int applyTorque(lua_State* L);
    static int setRootTransform(lua_State* L);
    static int getRootPosition(lua_State* L);
    static int setRootPosition(lua_State* L);
    static int getRootRotation(lua_State* L);
    static int setRootRotation(lua_State* L);
    static int getRootLinearVelocity(lua_State* L);
    static int setRootLinearVelocity(lua_State* L);
    static int getRootAngularVelocity(lua_State* L);
    static int setRootAngularVelocity(lua_State* L);
    static int isAwake(lua_State* L);
    static int setAwake(lua_State* L);
    static int getLinkCount(lua_State* L);
    static int isValid(lua_State* L);
    static int destroy(lua_State* L);
};

} // namespace haylen::lua::physics3d
