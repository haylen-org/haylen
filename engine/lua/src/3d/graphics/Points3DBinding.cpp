#include "3d/graphics/Points3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Billboard3DBinding.hpp"
#include "3d/graphics/Strokes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::PointData3D;
using haylen::graphics3d::Points3D;

void Points3DBinding::readData(lua_State* L, const lua::Options& fields) {
    const std::optional<std::size_t> count = Strokes3DBinding::readCount(L, fields);
    Strokes3DBinding::readList(L, fields, "points", count, scratch.points);
    Strokes3DBinding::readList(L, fields, "colors", count, scratch.colors);
    Strokes3DBinding::readList(L, fields, "sizes", count, scratch.sizes);
    Strokes3DBinding::readList(L, fields, "rotations", count, scratch.rotations);
}

int Points3DBinding::addPoints(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields, kDataFields, Strokes3DBinding::kDrawFields});

    Points3D::Options options;
    readData(L, fields);
    if (fields.push("data")) {
        if (!scratch.points.empty()) {
            throw std::invalid_argument("Points take their \"points\", or in \"data\" the points of the world that they share them with, and not both.");
        }

        options.data = lua::Userdata::check<Points3D>(L, -1).getOptions().data;
        lua_pop(L, 1);
    } else {
        options.data = std::make_shared<const PointData3D>(std::move(scratch));
    }

    fields.read("size", options.size);
    fields.read("shape", options.shape);
    fields.read("texture", options.texture);
    fields.read("rotation", options.rotation);
    fields.read("color", options.color);
    fields.read("transform", options.transform);
    Strokes3DBinding::readDraw(fields, options.draw);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createPoints(std::move(options)));
}

int Points3DBinding::setComponentData(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const lua::Options fields(L, 2, {kDataFields});
    readData(L, fields);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setPointData(component, std::make_shared<const PointData3D>(std::move(scratch)));
    return 0;
}

int Points3DBinding::setData(lua_State* L) {
    Points3D& points = lua::Userdata::check<Points3D>(L, 1);
    const lua::Options fields(L, 2, {kDataFields});
    readData(L, fields);
    points.setData(scratch);
    return 0;
}

void Points3DBinding::install(lua_State* L) {
    using Options = Points3D::Options;
    lua::ClassBuilder<Points3D> builder(L);
    builder.function("setData", &lua::Binding::native<&setData>);
    Billboard3DBinding::addOption<Points3D, &Options::size>(builder, "size");
    Billboard3DBinding::addOption<Points3D, &Options::shape>(builder, "shape");
    Billboard3DBinding::addOption<Points3D, &Options::texture>(builder, "texture");
    Billboard3DBinding::addOption<Points3D, &Options::rotation>(builder, "rotation");
    Strokes3DBinding::addProperties(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Points3D>>).install();
}

} // namespace haylen::lua::graphics3d
