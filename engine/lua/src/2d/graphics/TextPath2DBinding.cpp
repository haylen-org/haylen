#include "2d/graphics/TextPath2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <utility>

#include "2d/graphics/Path2DBinding.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Spline2DBinding.hpp"

namespace haylen::lua::graphics2d {

using haylen::graphics2d::TextPath2D;

// The source is a `Path2D` with one outline, a `Spline2D`, or a list of points that `closed` closes.
int TextPath2DBinding::create(lua_State* L) {
    const haylen::graphics2d::Path2D* path = lua::Userdata::test<haylen::graphics2d::Path2D>(L, 1);
    const haylen::math::Spline2D* spline = lua::Userdata::test<haylen::math::Spline2D>(L, 1);
    const bool curve = path != nullptr || spline != nullptr;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {curve ? kCurveFields : kPointsFields, kPlacementFields});

    float tolerance = TextPath2D::kTolerance;
    bool closed = false;
    if (fields) {
        fields->read("tolerance", tolerance);
        fields->read("closed", closed);
    }

    std::optional<TextPath2D> made;
    if (path != nullptr) {
        made.emplace(TextPath2D::fromPath(*path, tolerance));
    } else if (spline != nullptr) {
        made.emplace(TextPath2D::fromSpline(*spline, tolerance));
    } else {
        lua::Stack::readInto(L, 1, polyline);
        made.emplace(polyline, closed);
    }

    if (fields) {
        TextPath2D::Alignment alignment = TextPath2D::Alignment::Start;
        float offset = 0.0F;
        float distance = 0.0F;
        fields->read("alignment", alignment);
        fields->read("offset", offset);
        fields->read("distance", distance);
        made->setAlignment(alignment);
        made->setOffset(offset);
        made->setDistance(distance);
    }

    lua::Userdata::emplace<TextPath2D>(L, std::move(*made));
    return 1;
}

// Returns the point of the path at the distance and the direction of the path there as `{point, tangent}`.
int TextPath2DBinding::frame(lua_State* L) {
    const TextPath2D::Frame at = lua::Userdata::check<TextPath2D>(L, 1).getFrame(lua::Stack::read<float>(L, 2));
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, at.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, at.tangent);
    lua_setfield(L, -2, "tangent");
    return 1;
}

// Returns the points of the path as a list of `Vec2`, where a closed path ends with its first point again.
int TextPath2DBinding::points(lua_State* L) {
    const std::span<const haylen::math::Vec2> list = lua::Userdata::check<TextPath2D>(L, 1).getPoints();
    lua_createtable(L, static_cast<int>(list.size()), 0);
    for (std::size_t index = 0; index < list.size(); ++index) {
        lua::Stack::push(L, list[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void TextPath2DBinding::install(lua_State* L) {
    lua::ClassBuilder<TextPath2D>(L).property("points", &lua::Binding::native<&points>).property("length", &lua::Binding::method<&TextPath2D::getLength>).property("closed", &lua::Binding::method<&TextPath2D::isClosed>).accessor<&TextPath2D::getAlignment, &TextPath2D::setAlignment>("alignment").accessor<&TextPath2D::getOffset, &TextPath2D::setOffset>("offset").accessor<&TextPath2D::getDistance, &TextPath2D::setDistance>("distance").function("frame", &lua::Binding::native<&frame>).function("lineEnd", &lua::Binding::method<&TextPath2D::getLineEnd>).function("wrap", &lua::Binding::method<&TextPath2D::wrap>).function("textStart", &lua::Binding::method<&TextPath2D::getTextStart>).install();
}

} // namespace haylen::lua::graphics2d
