#include "3d/graphics/PointCloud3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/PointCloudData3DBinding.hpp"
#include "3d/graphics/Strokes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::PointCloud3D;
using haylen::graphics3d::PointCloudData3D;

int PointCloud3DBinding::addPointCloud(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields, Strokes3DBinding::kDrawFields});
    if (!fields.push("data")) {
        throw std::invalid_argument("A point cloud needs its points in \"data\", which \"graphics3d.newPointCloudData\" makes and the clouds of a model hold.");
    }

    PointCloud3D::Options options;
    options.data = lua::Userdata::checkShared<const PointCloudData3D>(L, lua_gettop(L));
    lua_pop(L, 1);

    fields.read("pixelSpacing", options.pixelSpacing);
    fields.read("size", options.size);
    fields.read("shape", options.shape);
    fields.read("color", options.color);
    fields.read("transform", options.transform);
    Strokes3DBinding::readDraw(fields, options.draw);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().createPointCloud(std::move(options)));
}

int PointCloud3DBinding::setComponentData(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().setPointCloudData(component, lua::Userdata::checkShared<const PointCloudData3D>(L, 2));
    return 0;
}

int PointCloud3DBinding::getMaxPoints(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().getMaxPoints());
    return 1;
}

int PointCloud3DBinding::setMaxPoints(lua_State* L) {
    lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().setMaxPoints(lua::Stack::read<std::uint32_t>(L, 1));
    return 0;
}

int PointCloud3DBinding::getData(lua_State* L) {
    PointCloudData3DBinding::push(L, lua::Userdata::check<PointCloud3D>(L, 1).getOptions().data);
    return 1;
}

int PointCloud3DBinding::setData(lua_State* L) {
    PointCloud3D& cloud = lua::Userdata::check<PointCloud3D>(L, 1);
    PointCloud3D::Options options = cloud.getOptions();
    options.data = lua::Userdata::checkShared<const PointCloudData3D>(L, 3);
    cloud.setOptions(std::move(options));
    return 0;
}

void PointCloud3DBinding::install(lua_State* L) {
    using Options = PointCloud3D::Options;
    lua::ClassBuilder<PointCloud3D> builder(L);
    builder.property("data", &lua::Binding::native<&getData>, &lua::Binding::native<&setData>);
    Billboard3DBinding::addOption<PointCloud3D, &Options::pixelSpacing>(builder, "pixelSpacing");
    Billboard3DBinding::addOption<PointCloud3D, &Options::size>(builder, "size");
    Billboard3DBinding::addOption<PointCloud3D, &Options::shape>(builder, "shape");
    Strokes3DBinding::addDrawProperties(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<PointCloud3D>>).install();
    lua::RenderParts3D::add<PointCloud3D>(L);
}

} // namespace haylen::lua::graphics3d
