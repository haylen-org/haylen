#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::PointCloud3D> {
    static constexpr const char* kName = "haylen.PointCloud3D";
    using Storage = std::shared_ptr<haylen::graphics3d::PointCloud3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `PointCloud3D` class of `haylen.graphics3d`, whose properties are the options that `world:addPointCloud` takes. A cloud keeps its render world alive.
class PointCloud3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a cloud to the render world with `world:addPointCloud(options)`.
    static int addPointCloud(lua_State* L);

    // Shows data in a `pointCloud3d` component with `graphics3d.setPointCloudData(component, data)`.
    static int setComponentData(lua_State* L);

    // Returns the most points that every cloud of the app draws together with `graphics3d.maxPoints()`, and changes it with `graphics3d.setMaxPoints(count)`.
    static int getMaxPoints(lua_State* L);
    static int setMaxPoints(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"data", "pixelSpacing", "size", "shape", "color", "transform"};

    static int getData(lua_State* L);
    static int setData(lua_State* L);
};

} // namespace haylen::lua::graphics3d
