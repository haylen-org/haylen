#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::RigidCharacter3D>> {
    static constexpr const char* kName = "haylen.RigidCharacter3D";
    using Storage = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::RigidCharacter3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `RigidCharacter3D` class of `haylen.physics3d`, characters that are dynamic bodies, which the solver moves, and that find the ground they stand on after every step.
class RigidCharacter3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addRigidCharacter` of `PhysicsWorld3D`, whose characters keep their world alive.
    static int addRigidCharacter(lua_State* L);

  private:
    using ScriptedCharacter = lua::physics::SharedHelper<haylen::physics3d::PhysicsWorld3D, haylen::physics3d::RigidCharacter3D>;
    using Options = haylen::physics3d::RigidCharacter3D::Options;

    static constexpr std::array<std::string_view, 10> kCharacterFields{"shape", "position", "rotation", "up", "maxSlopeAngle", "mass", "friction", "gravityScale", "category", "mask"};

    // Returns the character at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static haylen::physics3d::RigidCharacter3D& check(lua_State* L);

    static int switchShape(lua_State* L);
    static int ground(lua_State* L);
    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
    static int getVelocity(lua_State* L);
    static int setVelocity(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getRotation(lua_State* L);
    static int setRotation(lua_State* L);
    static int isOnGround(lua_State* L);
    static int getShape(lua_State* L);
    static int getBody(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field, typename Value> static int setOption(lua_State* L);
};

} // namespace haylen::lua::physics3d
