#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::physics2d {
class Character2D;
struct CharacterGround2D;
} // namespace haylen::physics2d

namespace haylen::lua::physics2d {
// Installs the `Character2D` class of `haylen.physics2d`, a kinematic character that slides, climbs steps and rides platforms, which owns the body that follows it.
class Character2DBinding final {
  public:
    static void install(lua_State* L);

    // The method `addCharacter` of a world.
    static int addCharacter(lua_State* L);

    // Pushes `{state, position, normal, velocity, body}`, where `body` is `nil` without a body under the character, whose handle belongs to the world object at the index.
    static void pushGround(lua_State* L, int worldIndex, const haylen::physics2d::CharacterGround2D& standing);

  private:
    static constexpr std::array<std::string_view, 10> kFields{"position", "radius", "height", "maxSlopeAngle", "stepHeight", "floorDistance", "strength", "category", "mask", "group"};

    [[nodiscard]] static haylen::physics2d::Character2D& check(lua_State* L);

    static int move(lua_State* L);
    static int clip(lua_State* L);
    static int dropThrough(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getX(lua_State* L);
    static int getY(lua_State* L);
    static int isOnGround(lua_State* L);
    static int ground(lua_State* L);
    static int isOnWall(lua_State* L);
    static int isOnCeiling(lua_State* L);
    static int getBody(lua_State* L);
    static int getRadius(lua_State* L);
    static int getHeight(lua_State* L);
    static int getMaxSlopeAngle(lua_State* L);
    static int setMaxSlopeAngle(lua_State* L);
    static int getStepHeight(lua_State* L);
    static int getFloorDistance(lua_State* L);
    static int setFloorDistance(lua_State* L);
    static int getStrength(lua_State* L);
};

} // namespace haylen::lua::physics2d
