#include "3d/graphics/Lines3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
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

using haylen::graphics3d::LineData3D;
using haylen::graphics3d::Lines3D;

void Lines3DBinding::readData(lua_State* L, const lua::Options& fields) {
    const std::optional<std::size_t> count = Strokes3DBinding::readCount(L, fields);
    Strokes3DBinding::readList(L, fields, "points", count, scratch.points);
    Strokes3DBinding::readList(L, fields, "colors", count, scratch.colors);
    Strokes3DBinding::readList(L, fields, "widths", count, scratch.widths);
    scratch.starts.clear();
    scratch.closed = false;
    scratch.segments = false;
    fields.read("starts", scratch.starts);
    fields.read("closed", scratch.closed);
    fields.read("segments", scratch.segments);
    for (std::uint32_t& start : scratch.starts) {
        if (start == 0) {
            throw std::invalid_argument("The \"starts\" of the lines of 3D count the points from 1.");
        }

        --start;
    }
}

int Lines3DBinding::addLines(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields, kDataFields, Strokes3DBinding::kDrawFields});

    Lines3D::Options options;
    readData(L, fields);
    if (fields.push("data")) {
        if (!scratch.points.empty()) {
            throw std::invalid_argument("Lines take their \"points\", or in \"data\" the lines whose points they share, and not both.");
        }

        options.data = lua::Userdata::check<Lines3D>(L, -1).getOptions().data;
        lua_pop(L, 1);
    } else {
        options.data = std::make_shared<const LineData3D>(std::move(scratch));
    }

    fields.read("width", options.width);
    fields.read("join", options.join);
    fields.read("cap", options.cap);
    fields.read("miterLimit", options.miterLimit);
    fields.read("dashes", options.dashes);
    fields.read("dashOffset", options.dashOffset);
    fields.read("color", options.color);
    fields.read("transform", options.transform);
    Strokes3DBinding::readDraw(fields, options.draw);
    return Billboard3DBinding::add(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().createLines(std::move(options)));
}

int Lines3DBinding::setComponentData(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const lua::Options fields(L, 2, {kDataFields});
    readData(L, fields);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setLineData(component, std::make_shared<const LineData3D>(std::move(scratch)));
    return 0;
}

int Lines3DBinding::setData(lua_State* L) {
    Lines3D& lines = lua::Userdata::check<Lines3D>(L, 1);
    const lua::Options fields(L, 2, {kDataFields});
    readData(L, fields);
    lines.setData(scratch);
    return 0;
}

int Lines3DBinding::getDashOffset(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Lines3D>(L, 1).getOptions().dashOffset);
    return 1;
}

int Lines3DBinding::setDashOffset(lua_State* L) {
    lua::Userdata::check<Lines3D>(L, 1).setDashOffset(lua::Stack::read<float>(L, 3));
    return 0;
}

void Lines3DBinding::install(lua_State* L) {
    using Options = Lines3D::Options;
    lua::ClassBuilder<Lines3D> builder(L);
    builder.function("setData", &lua::Binding::native<&setData>);
    builder.property("dashOffset", &lua::Binding::native<&getDashOffset>, &lua::Binding::native<&setDashOffset>);
    Billboard3DBinding::addOption<Lines3D, &Options::width>(builder, "width");
    Billboard3DBinding::addOption<Lines3D, &Options::join>(builder, "join");
    Billboard3DBinding::addOption<Lines3D, &Options::cap>(builder, "cap");
    Billboard3DBinding::addOption<Lines3D, &Options::miterLimit>(builder, "miterLimit");
    Billboard3DBinding::addOption<Lines3D, &Options::dashes>(builder, "dashes");
    Strokes3DBinding::addProperties(builder);
    builder.meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Lines3D>>).install();
}

} // namespace haylen::lua::graphics3d
