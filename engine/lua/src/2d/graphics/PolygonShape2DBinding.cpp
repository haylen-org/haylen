#include "2d/graphics/PolygonShape2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "2d/graphics/Path2DBinding.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::lua::graphics2d {

using haylen::graphics2d::PolygonShape2D;
using haylen::math::RoundedPolygon2D;

int PolygonShape2DBinding::create(lua_State* L) {
    lua::Userdata::emplace<PolygonShape2D>(L, std::make_shared<PolygonShape2D>(readPolygon(L, 1)));
    return 1;
}

int PolygonShape2DBinding::createMorph(lua_State* L) {
    const std::shared_ptr<PolygonShape2D> start = read(L, 1);
    const std::shared_ptr<PolygonShape2D> finish = read(L, 2);
    lua::Userdata::emplace<PolygonShape2D>(L, std::make_shared<PolygonShape2D>(*start, *finish));
    return 1;
}

std::shared_ptr<PolygonShape2D> PolygonShape2DBinding::read(lua_State* L, int index) {
    if (lua::Userdata::test<PolygonShape2D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<PolygonShape2D>(L, index);
    }

    if (!lua_istable(L, index)) {
        throw std::invalid_argument("A polygon is a shape that \"graphics2d.newPolygon\" or \"graphics2d.newMorph\" made, or a table with the options of \"graphics2d.newPolygon\".");
    }

    return std::make_shared<PolygonShape2D>(readPolygon(L, index));
}

RoundedPolygon2D PolygonShape2DBinding::readPolygon(lua_State* L, int index) {
    RoundedPolygon2D::Description description;
    const lua::Options options(L, index, {kFields});
    options.read("kind", description.kind);
    options.read("points", description.points);
    options.read("innerRadius", description.innerRadius);
    options.read("rounding", description.rounding);
    options.read("innerRounding", description.innerRounding);
    options.read("smoothing", description.smoothing);
    options.read("rotation", description.rotation);
    if (options.push("vertices")) {
        readVertices(L, description);
        lua_pop(L, 1);
    }

    return RoundedPolygon2D(std::move(description));
}

// The list of vertices lies on top of the stack.
void PolygonShape2DBinding::readVertices(lua_State* L, RoundedPolygon2D::Description& description) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The option \"vertices\" of a polygon is a list of tables with \"x\", \"y\" and an optional \"rounding\" and \"smoothing\".");
    }

    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    description.vertices.reserve(count);
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(vertex) + 1);
        const lua::Options options(L, lua_gettop(L), {kVertexFields});
        RoundedPolygon2D::Vertex read;
        options.read("x", read.position.x);
        options.read("y", read.position.y);
        options.read("rounding", read.rounding);
        options.read("smoothing", read.smoothing);
        description.vertices.push_back(read);
        lua_pop(L, 1);
    }
}

// Tells with `contains(rect, x, y)` whether the point lies inside the shape that fills the rectangle.
int PolygonShape2DBinding::contains(lua_State* L) {
    const PolygonShape2D& shape = lua::Userdata::check<PolygonShape2D>(L, 1);
    const bool inside = shape.contains(lua::Stack::read<haylen::math::Rect2D>(L, 2), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)});
    lua_pushboolean(L, inside ? 1 : 0);
    return 1;
}

// Adds the outline of the shape that fills the rectangle to a path with `trace(rect, path)`, and returns the path.
int PolygonShape2DBinding::trace(lua_State* L) {
    const PolygonShape2D& shape = lua::Userdata::check<PolygonShape2D>(L, 1);
    shape.trace(lua::Stack::read<haylen::math::Rect2D>(L, 2), lua::Userdata::check<haylen::graphics2d::Path2D>(L, 3));
    lua_settop(L, 3);
    return 1;
}

int PolygonShape2DBinding::isMorph(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<PolygonShape2D>(L, 1).isMorph() ? 1 : 0);
    return 1;
}

void PolygonShape2DBinding::install(lua_State* L) {
    lua::ClassBuilder<PolygonShape2D>(L).accessor<&PolygonShape2D::getProgress, &PolygonShape2D::setProgress>("progress").property("morph", &lua::Binding::native<&isMorph>).function("contains", &lua::Binding::native<&contains>).function("trace", &lua::Binding::native<&trace>).install();
}

} // namespace haylen::lua::graphics2d
