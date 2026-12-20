#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/LightShafts3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::LightShafts3D> {
    static constexpr const char* kName = "haylen.LightShafts3D";
    using Storage = std::shared_ptr<haylen::graphics3d::LightShafts3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `LightShafts3D` class of `haylen.graphics3d`, light shafts with options of their own, which are their properties, that `addPostEffect` offers to cameras under a name.
class LightShafts3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates light shafts with `newLightShafts([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"intensity", "radius", "length"};

    // Reads the options of light shafts from the table at the index, or the defaults for `nil`, as `newLightShafts` and the settings of `camera.post` take them, and pushes them as that table.
    [[nodiscard]] static haylen::graphics3d::LightShafts3D::Options readOptions(lua_State* L, int index);
    static void pushOptions(lua_State* L, const haylen::graphics3d::LightShafts3D::Options& options);
};

} // namespace haylen::lua::graphics3d
