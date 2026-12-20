#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Chain3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Chain3D>> {
    static constexpr const char* kName = "haylen.Chain3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Chain3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Chain3D` class of `haylen.physics3d`, chains of rigid links whose tethers hold them at their length. Links count from one like a Lua array, and the user value of a chain is the Lua world object, which hands out its bodies and joints.
class Chain3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addChain` of `PhysicsWorld3D`.
    static int addChain(lua_State* L);

  private:
    using ScriptedChain = ScriptedHelper3D<haylen::physics3d::Chain3D>;
    using Chain = haylen::physics3d::Chain3D;

    static constexpr std::array<std::string_view, 17> kOptionFields{"start", "end", "links", "shape", "radius", "mass", "linearDamping", "angularDamping", "pinStart", "pinEnd", "startBody", "endBody", "tethers", "breakForce", "category", "mask", "group"};

    // Returns the chain at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Chain& check(lua_State* L);

    static int getLink(lua_State* L);
    static int getJoint(lua_State* L);
    static int getLinkCount(lua_State* L);
    static int getLinkLength(lua_State* L);
    static int getLength(lua_State* L);
    static int getStretch(lua_State* L);
    static int isTethered(lua_State* L);
    static int setTethered(lua_State* L);
    static int isValid(lua_State* L);
    static int destroy(lua_State* L);
};

} // namespace haylen::lua::physics3d
