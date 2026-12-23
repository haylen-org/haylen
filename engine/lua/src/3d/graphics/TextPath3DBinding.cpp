#include "3d/graphics/TextPath3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::TextPath3D;

int TextPath3DBinding::create(lua_State* L) {
    haylen::math::Vec3 up = haylen::math::Vec3::up();
    TextPath3D::Alignment alignment = TextPath3D::Alignment::Start;
    float offset = 0.0F;
    float distance = 0.0F;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields})) {
        fields->read("up", up);
        fields->read("alignment", alignment);
        fields->read("offset", offset);
        fields->read("distance", distance);
    }

    TextPath3D path = readCurve(L, 1, up);
    path.setAlignment(alignment);
    path.setOffset(offset);
    path.setDistance(distance);
    lua::Userdata::emplace<TextPath3D>(L, std::move(path));
    return 1;
}

TextPath3D TextPath3DBinding::readCurve(lua_State* L, int index, haylen::math::Vec3 up) {
    if (const haylen::math::Spline3D* spline = lua::Userdata::test<haylen::math::Spline3D>(L, index)) {
        return TextPath3D::fromSpline(*spline, up);
    }

    if (const haylen::math::CurvePath3D* path = lua::Userdata::test<haylen::math::CurvePath3D>(L, index)) {
        return TextPath3D::fromPath(*path, up);
    }

    if (const haylen::math::ParametricCurve3D* curve = lua::Userdata::test<haylen::math::ParametricCurve3D>(L, index)) {
        return TextPath3D::fromCurve(*curve, up);
    }

    throw std::invalid_argument("A text path of 3D follows a curve of \"haylen.math\", such as one of \"spline3d\", \"curvePath3d\" or \"helix\".");
}

// Returns the frame of the path at the distance as `{position, tangent, normal, binormal}`.
int TextPath3DBinding::frame(lua_State* L) {
    lua::math::Curve3DBinding::pushFrame(L, lua::Userdata::check<TextPath3D>(L, 1).getFrame(lua::Stack::read<float>(L, 2)));
    return 1;
}

void TextPath3DBinding::install(lua_State* L) {
    lua::ClassBuilder<TextPath3D>(L).property("length", &lua::Binding::method<&TextPath3D::getLength>).property("closed", &lua::Binding::method<&TextPath3D::isClosed>).accessor<&TextPath3D::getAlignment, &TextPath3D::setAlignment>("alignment").accessor<&TextPath3D::getOffset, &TextPath3D::setOffset>("offset").accessor<&TextPath3D::getDistance, &TextPath3D::setDistance>("distance").function("frame", &lua::Binding::native<&frame>).function("textStart", &lua::Binding::method<&TextPath3D::getTextStart>).install();
}

} // namespace haylen::lua::graphics3d
