#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::particles3d::Trail3D> {
    static constexpr const char* kName = "haylen.Trail3D";
    using Storage = haylen::particles3d::Trail3D;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `Trail3D` class of `haylen.particles3d`, the trails and ribbons that a moving point leaves behind.
class Trail3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newTrail` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"maxPoints", "lifetime", "minDistance", "startWidth", "endWidth", "startColor", "endColor", "textureMode", "tileLength", "facing", "alignment"};

    // Makes a trail with its dynamic mesh with `newTrail(options)`, whose options take the fields of `particles3d::Trail3D::Options`.
    static int newTrail(lua_State* L);
    [[nodiscard]] static haylen::particles3d::Trail3D::Options readOptions(lua_State* L, int index, haylen::particles3d::Trail3D::Options options);
    static void readOption(lua_State* L, std::string_view key, haylen::particles3d::Trail3D::Options& options);

    // Moves the head of the trail to a point and writes the strip into its mesh with `trail:update(deltaSeconds, head)`.
    static int update(lua_State* L);
    static int clear(lua_State* L);
    static int setOptions(lua_State* L);
    static int mesh(lua_State* L);
    static int pointCount(lua_State* L);
    static int getEmitting(lua_State* L);
    static int setEmitting(lua_State* L);
};

} // namespace haylen::lua::particles3d
