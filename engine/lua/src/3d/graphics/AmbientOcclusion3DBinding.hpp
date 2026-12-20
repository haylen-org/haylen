#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::AmbientOcclusion3D> {
    static constexpr const char* kName = "haylen.AmbientOcclusion3D";
    using Storage = std::shared_ptr<haylen::graphics3d::AmbientOcclusion3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `AmbientOcclusion3D` class of `haylen.graphics3d`, an ambient occlusion with options of its own, which are its properties, that `addEffect` offers to cameras under a name.
class AmbientOcclusion3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an ambient occlusion with `newAmbientOcclusion([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"radius", "intensity", "bias", "method", "history"};
};

} // namespace haylen::lua::graphics3d
