#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Fxaa3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Fxaa3D> {
    static constexpr const char* kName = "haylen.Fxaa3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Fxaa3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Fxaa3D` class of `haylen.graphics3d`, fast approximate antialiasing with options of its own, which are its properties, that `addAntialiasing` offers to cameras under a name.
class Fxaa3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates fast approximate antialiasing with `newFxaa([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"edgeThreshold", "edgeThresholdMin", "subpixel"};
};

} // namespace haylen::lua::graphics3d
