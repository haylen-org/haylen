#pragma once

#include "haylen/2d/animation/BoneMask2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::BoneMask2D> {
    static constexpr const char* kName = "haylen.BoneMask2D";
    using Storage = haylen::animation2d::BoneMask2D;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `BoneMask2D` class of `haylen.animation2d`, the share of a clip that each bone of a skeleton takes when a clip player samples it into a pose.
class BoneMask2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a mask of a skeleton with `animation2d.newBoneMask(skeleton, {bone = weight})`.
    static int create(lua_State* L);

  private:
    static int skeleton(lua_State* L);
    static int weight(lua_State* L);
};

} // namespace haylen::lua::animation2d
