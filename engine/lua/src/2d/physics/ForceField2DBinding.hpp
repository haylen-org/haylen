#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/ForceField2D.hpp"

struct lua_State;

namespace haylen::lua::physics2d {
// Installs the `ForceField2D` class of `haylen.physics2d`: areas that pull, push, swirl and float the bodies inside them every step.
class ForceField2DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addForceField`, which takes the world at index 1.
    static int addForceField(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 21> kFieldFields{"kind", "position", "radius", "size", "points", "strength", "direction", "falloff", "minDistance", "acceleration", "density", "linearDrag", "angularDrag", "airDrag", "lift", "flow", "exclusions", "category", "mask", "group", "enabled"};
    static constexpr std::array<std::string_view, 4> kExclusionFields{"body", "position", "rotation", "size"};

    [[nodiscard]] static haylen::physics2d::ForceField2D& check(lua_State* L);

    // Reads a list of `{body, position, rotation, size}` at the index. The field itself checks the body of an exclusion.
    [[nodiscard]] static std::vector<haylen::physics2d::ForceField2D::Exclusion> readExclusions(lua_State* L, int index);

    static int getKind(lua_State* L);
    static int isEnabled(lua_State* L);
    static int setEnabled(lua_State* L);
    static int getStrength(lua_State* L);
    static int setStrength(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getDirection(lua_State* L);
    static int setDirection(lua_State* L);
    static int getFlow(lua_State* L);
    static int setFlow(lua_State* L);
    static int getDensity(lua_State* L);
    static int setDensity(lua_State* L);
    static int getLinearDrag(lua_State* L);
    static int setLinearDrag(lua_State* L);
    static int getAngularDrag(lua_State* L);
    static int setAngularDrag(lua_State* L);
    static int getAirDrag(lua_State* L);
    static int setAirDrag(lua_State* L);
    static int getLift(lua_State* L);
    static int setLift(lua_State* L);
    static int getExclusions(lua_State* L);
    static int setExclusions(lua_State* L);
    static int getBounds(lua_State* L);
    static int getBodyCount(lua_State* L);
};

} // namespace haylen::lua::physics2d
