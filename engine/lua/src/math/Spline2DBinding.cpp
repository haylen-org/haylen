#include "math/Spline2DBinding.hpp"

#include <optional>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Spline2D.hpp"

namespace haylen::lua::math {

// Creates a spline with `spline2d(points, {kind = 'catmullRom', closed = false})`.
int Spline2DBinding::newSpline(lua_State* L) {
    auto points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1);
    haylen::math::Spline2D::Kind kind = haylen::math::Spline2D::Kind::CatmullRom;
    bool closed = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kSplineFields});
        fields.read("kind", kind);
        fields.read("closed", closed);
    }

    lua::Userdata::emplace<haylen::math::Spline2D>(L, std::move(points), kind, closed);
    return 1;
}

int Spline2DBinding::point(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getPoint(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::tangent(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getTangent(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::pointAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getPointAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::tangentAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getTangentAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::parameterAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getParameterAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::distanceAtParameter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getDistanceAtParameter(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::sample(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).sample(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Spline2DBinding::flatten(lua_State* L) {
    std::vector<haylen::math::Vec2> flattened;
    lua::Userdata::check<haylen::math::Spline2D>(L, 1).flatten(lua::Stack::read<float>(L, 2), flattened);
    lua::Stack::push(L, flattened);
    return 1;
}

int Spline2DBinding::sampleByDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).sampleByDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Spline2DBinding::getLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getLength());
    return 1;
}

int Spline2DBinding::getKind(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getKind());
    return 1;
}

int Spline2DBinding::isClosed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).isClosed());
    return 1;
}

int Spline2DBinding::getPoints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getPoints());
    return 1;
}

int Spline2DBinding::getSegmentCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline2D>(L, 1).getSegmentCount());
    return 1;
}

void Spline2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::math::Spline2D>(L).function("point", &lua::Binding::native<&point>).function("tangent", &lua::Binding::native<&tangent>).function("pointAtDistance", &lua::Binding::native<&pointAtDistance>).function("tangentAtDistance", &lua::Binding::native<&tangentAtDistance>).function("parameterAtDistance", &lua::Binding::native<&parameterAtDistance>).function("distanceAtParameter", &lua::Binding::native<&distanceAtParameter>).function("sample", &lua::Binding::native<&sample>).function("sampleByDistance", &lua::Binding::native<&sampleByDistance>).function("flatten", &lua::Binding::native<&flatten>).property("length", &lua::Binding::native<&getLength>).property("kind", &lua::Binding::native<&getKind>).property("closed", &lua::Binding::native<&isClosed>).property("points", &lua::Binding::native<&getPoints>).property("segmentCount", &lua::Binding::native<&getSegmentCount>).install();
}

void Spline2DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newSpline>);
    lua_setfield(L, -2, "spline2d");
}

} // namespace haylen::lua::math
