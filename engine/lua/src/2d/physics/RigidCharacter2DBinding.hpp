#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::physics2d {
class RigidCharacter2D;
}

namespace haylen::lua::physics2d {
// Installs the `RigidCharacter2D` class of `haylen.physics2d`, a character that is a dynamic body which the solver moves.
class RigidCharacter2DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addRigidCharacter`, which takes the world at index 1.
    static int addRigidCharacter(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 9> kFields{"shape", "position", "maxSlopeAngle", "mass", "friction", "gravityScale", "category", "mask", "group"};

    [[nodiscard]] static haylen::physics2d::RigidCharacter2D& check(lua_State* L);

    static int switchShape(lua_State* L);
    static int ground(lua_State* L);
    static int getVelocity(lua_State* L);
    static int setVelocity(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getX(lua_State* L);
    static int getY(lua_State* L);
    static int isOnGround(lua_State* L);
    static int getShape(lua_State* L);
    static int getBody(lua_State* L);
    static int getMaxSlopeAngle(lua_State* L);
    static int setMaxSlopeAngle(lua_State* L);
};

} // namespace haylen::lua::physics2d
