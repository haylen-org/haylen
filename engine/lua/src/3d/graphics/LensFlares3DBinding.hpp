#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/LensFlares3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::LensFlares3D> {
    static constexpr const char* kName = "haylen.LensFlares3D";
    using Storage = std::shared_ptr<haylen::graphics3d::LensFlares3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `LensFlares3D` class of `haylen.graphics3d`, lens flares with options of their own, which are their properties, that `addPostEffect` offers to cameras under a name.
class LensFlares3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates lens flares with `newLensFlares([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"intensity", "occlusionRadius", "elements"};
    static constexpr std::array<std::string_view, 4> kElementFields{"distance", "size", "color", "image"};

    // The elements are a list of tables with the fields of `kElementFields`, each read with the defaults of `LensFlares3D::Element`.
    [[nodiscard]] static std::vector<haylen::graphics3d::LensFlares3D::Element> readElements(lua_State* L, int index);
    // Reads the options of lens flares from the table at the index, or the defaults for `nil`, as `newLensFlares` and the settings of `camera.post` take them, and pushes them as that table.
    [[nodiscard]] static haylen::graphics3d::LensFlares3D::Options readOptions(lua_State* L, int index);
    static void pushOptions(lua_State* L, const haylen::graphics3d::LensFlares3D::Options& options);
    static void pushElements(lua_State* L, const std::vector<haylen::graphics3d::LensFlares3D::Element>& elements);

    static int getElements(lua_State* L);
    static int setElements(lua_State* L);
};

} // namespace haylen::lua::graphics3d
