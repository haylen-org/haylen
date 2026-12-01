#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::AmbientOcclusion3D> {
    static constexpr const char* name = "haylen.AmbientOcclusion3D";
    using Storage = std::shared_ptr<haylen::graphics3d::AmbientOcclusion3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `AmbientOcclusion3D` class of `haylen.graphics3d`, an ambient occlusion with options of its own that `addEffect` offers to cameras under a name.
class AmbientOcclusion3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an ambient occlusion with `newAmbientOcclusion([options])`, whose options are its properties.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"radius", "intensity", "bias"};

    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
};

} // namespace haylen::lua::graphics3d
