#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ScreenGlobalIllumination3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ScreenGlobalIllumination3D> {
    static constexpr const char* kName = "haylen.ScreenGlobalIllumination3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ScreenGlobalIllumination3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ScreenGlobalIllumination3D` class of `haylen.graphics3d`, a global illumination of the screen with options of its own, which are its properties, that `addEffect` offers to cameras under a name.
class ScreenGlobalIllumination3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a global illumination of the screen with `newScreenGlobalIllumination([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"distance", "thickness", "history"};
};

} // namespace haylen::lua::graphics3d
