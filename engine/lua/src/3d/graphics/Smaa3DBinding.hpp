#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Smaa3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Smaa3D> {
    static constexpr const char* kName = "haylen.Smaa3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Smaa3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Smaa3D` class of `haylen.graphics3d`, subpixel morphological antialiasing with options of its own, which are its properties, that `addAntialiasing` offers to cameras under a name.
class Smaa3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates subpixel morphological antialiasing with `newSmaa([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"threshold", "localContrast", "searchSteps", "cornerRounding", "diagonalSteps"};
};

} // namespace haylen::lua::graphics3d
