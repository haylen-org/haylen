#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::HeightField3D> {
    static constexpr const char* kName = "haylen.HeightField3D";
    using Storage = std::shared_ptr<haylen::particles3d::HeightField3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `HeightField3D` class of `haylen.particles3d`, the ground that the particles of `collision.type` `heights` fall on.
class HeightField3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a height field with `newHeightField(heights, sampleCount[, {scale, offset, holes}])`, whose arguments are those of `physics3d.newHeightField`.
    static int newHeightField(lua_State* L);

  private:
    // Returns the height of the ground at `x` and `z` and its normal with `field:ground(x, z)`, or nothing past the edges and in a hole.
    static int ground(lua_State* L);
};

} // namespace haylen::lua::particles3d
