#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<const haylen::graphics3d::PointCloudData3D> {
    static constexpr const char* kName = "haylen.PointCloudData3D";
    using Storage = std::shared_ptr<const haylen::graphics3d::PointCloudData3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `PointCloudData3D` class of `haylen.graphics3d`, the points of a large cloud in an octree, which `graphics3d.newPointCloudData` makes, the clouds of models hold and point clouds draw.
class PointCloudData3DBinding final {
  public:
    static void install(lua_State* L);

    // Splits points into an octree with `newPointCloudData({points, colors, normals, count})`, and on a worker with `newPointCloudDataAsync(cloud, {owner, cancel})`.
    static int create(lua_State* L);
    static int createAsync(lua_State* L);

    // Pushes the data of a cloud, or `false` for none, as the lists of the clouds of a model hold it.
    static void push(lua_State* L, const std::shared_ptr<const haylen::graphics3d::PointCloudData3D>& data);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"points", "colors", "normals", "count"};

    [[nodiscard]] static haylen::graphics3d::PointCloudData3D::Points readPoints(lua_State* L);

    static int getPointCount(lua_State* L);
    static int getNodeCount(lua_State* L);
    static int getHasNormals(lua_State* L);
    static int getBounds(lua_State* L);
};

} // namespace haylen::lua::graphics3d
