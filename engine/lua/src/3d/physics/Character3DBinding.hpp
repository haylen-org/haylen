#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Character3D>> {
    static constexpr const char* name = "haylen.Character3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Character3D>;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Character3D::GroundState> {
    static std::optional<haylen::physics3d::Character3D::GroundState> fromName(std::string_view name) {
        return haylen::physics3d::Character3D::groundStateFromName(name);
    }
    static std::string_view name(haylen::physics3d::Character3D::GroundState value) {
        return haylen::physics3d::Character3D::groundStateName(value);
    }
};

} // namespace haylen::core

namespace haylen::lua::physics3d {

// Installs the `Character3D` class of `haylen.physics3d`, characters that walk on slopes and stairs, ride platforms and push bodies, moved in C++ before every step.
class Character3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addCharacter` of `PhysicsWorld3D`, whose characters keep their world alive.
    static int addCharacter(lua_State* L);

  private:
    using ScriptedCharacter = ScriptedHelper3D<haylen::physics3d::Character3D>;
    using Options = haylen::physics3d::Character3D::Options;

    static constexpr std::array<std::string_view, 17> kCharacterFields{"shape", "position", "rotation", "up", "maxSlopeAngle", "stepHeight", "floorDistance", "mass", "strength", "padding", "recoverySpeed", "predictiveDistance", "gravity", "category", "mask", "innerShape", "enabled"};

    // Returns the character at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static haylen::physics3d::Character3D& check(lua_State* L);

    static void readInnerShape(lua_State* L, Options& options);
    static int setShape(lua_State* L);
    static int update(lua_State* L);
    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
    static int getVelocity(lua_State* L);
    static int setVelocity(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getRotation(lua_State* L);
    static int setRotation(lua_State* L);
    static int isOnGround(lua_State* L);
    static int ground(lua_State* L);
    static int getShape(lua_State* L);
    static int getBody(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field, typename Value> static int setOption(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
};

} // namespace haylen::lua::physics3d
