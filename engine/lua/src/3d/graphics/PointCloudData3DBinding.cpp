#include "3d/graphics/PointCloudData3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <utility>

#include "3d/graphics/Strokes3DBinding.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::PointCloudData3D;

PointCloudData3D::Points PointCloudData3DBinding::readPoints(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    const std::optional<std::size_t> count = Strokes3DBinding::readCount(L, fields);
    PointCloudData3D::Points cloud;
    Strokes3DBinding::readList(L, fields, "points", count, cloud.points);
    Strokes3DBinding::readList(L, fields, "colors", count, cloud.colors);
    Strokes3DBinding::readList(L, fields, "normals", count, cloud.normals);
    return cloud;
}

int PointCloudData3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<const PointCloudData3D>(L, PointCloudData3D::create(readPoints(L)));
    return 1;
}

// The lists copy on the frame thread, since a script may change its buffers, and the octree builds on a worker.
int PointCloudData3DBinding::createAsync(lua_State* L) {
    return lua::AsyncJob::run(L, 2, "graphics3d.newPointCloudDataAsync", [cloud = readPoints(L)] { return PointCloudData3D::create(cloud); }, &push);
}

void PointCloudData3DBinding::push(lua_State* L, const std::shared_ptr<const PointCloudData3D>& data) {
    if (!data) {
        lua_pushboolean(L, 0);
        return;
    }

    lua::Userdata::emplace<const PointCloudData3D>(L, data);
}

int PointCloudData3DBinding::getPointCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const PointCloudData3D>(L, 1).getPointCount());
    return 1;
}

int PointCloudData3DBinding::getNodeCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const PointCloudData3D>(L, 1).getNodeCount());
    return 1;
}

int PointCloudData3DBinding::getHasNormals(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const PointCloudData3D>(L, 1).hasNormals());
    return 1;
}

int PointCloudData3DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<const PointCloudData3D>(L, 1).getBounds());
    return 1;
}

void PointCloudData3DBinding::install(lua_State* L) {
    lua::ClassBuilder<const PointCloudData3D> builder(L);
    builder.property("pointCount", &lua::Binding::native<&getPointCount>).property("nodeCount", &lua::Binding::native<&getNodeCount>);
    builder.property("hasNormals", &lua::Binding::native<&getHasNormals>).property("bounds", &lua::Binding::native<&getBounds>);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<const PointCloudData3D>>).install();
}

} // namespace haylen::lua::graphics3d
