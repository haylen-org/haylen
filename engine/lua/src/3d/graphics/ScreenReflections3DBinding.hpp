#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ScreenReflections3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ScreenReflections3D> {
    static constexpr const char* kName = "haylen.ScreenReflections3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ScreenReflections3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ScreenReflections3D` class of `haylen.graphics3d`, reflections of the screen with options of its own, which are its properties, that `addEffect` offers to cameras under a name.
class ScreenReflections3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates reflections of the screen with `newScreenReflections([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"distance", "thickness", "maxRoughness", "history"};
};

} // namespace haylen::lua::graphics3d
