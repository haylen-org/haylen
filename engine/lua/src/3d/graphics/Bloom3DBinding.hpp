#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Bloom3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Bloom3D> {
    static constexpr const char* kName = "haylen.Bloom3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Bloom3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Bloom3D` class of `haylen.graphics3d`, a bloom with options of its own, which are its properties, that `addPostEffect` offers to cameras under a name.
class Bloom3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a bloom with `newBloom([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kFields{"intensity", "threshold", "knee", "radius", "levels", "dirt", "dirtIntensity"};

    // Reads the options of a bloom from the table at the index, or the defaults for `nil`, as `newBloom` and the settings of `camera.post` take them, and pushes them as that table.
    [[nodiscard]] static haylen::graphics3d::Bloom3D::Options readOptions(lua_State* L, int index);
    static void pushOptions(lua_State* L, const haylen::graphics3d::Bloom3D::Options& options);

    // The dirt of the lens reads `nil` without an image, which also takes it away.
    static int getDirt(lua_State* L);
    static int setDirt(lua_State* L);
};

} // namespace haylen::lua::graphics3d
