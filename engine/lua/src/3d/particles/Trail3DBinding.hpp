#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::Trail3D> {
    static constexpr const char* kName = "haylen.Trail3D";
    using Storage = std::shared_ptr<haylen::particles3d::Trail3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `Trail3D` class of `haylen.particles3d`, the ribbon that a moving point leaves behind.
class Trail3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int configure(lua_State* L);
    static int getConfig(lua_State* L);

    // Returns the place of a point from the head at 1 to the tail with `trail:point(index)`.
    static int point(lua_State* L);
};

} // namespace haylen::lua::particles3d
