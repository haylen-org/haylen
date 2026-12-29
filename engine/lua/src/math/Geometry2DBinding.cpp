#include "math/Geometry2DBinding.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::lua::math {

void Geometry2DBinding::checkRadius(float radius) {
    if (!std::isfinite(radius) || radius < 0.0F) {
        throw std::invalid_argument("A radius must be a finite number of 0 or more.");
    }
}

haylen::math::Circle2D Geometry2DBinding::newCircle(haylen::math::Vec2 center, float radius) {
    checkRadius(radius);
    return {center, radius};
}

haylen::math::Segment2D Geometry2DBinding::newSegment(haylen::math::Vec2 start, haylen::math::Vec2 end) {
    return {start, end};
}

haylen::math::Rect2D Geometry2DBinding::pointBounds(std::vector<haylen::math::Vec2> points) {
    return haylen::math::Geometry2D::bounds(points);
}

float Geometry2DBinding::segmentLength(const haylen::math::Segment2D& self) {
    return haylen::math::Vec2::distance(self.start, self.end);
}

haylen::math::Vec2 Geometry2DBinding::segmentClosestPoint(const haylen::math::Segment2D& self, haylen::math::Vec2 point) {
    return haylen::math::Geometry2D::closestPoint(self, point);
}

float Geometry2DBinding::segmentDistance(const haylen::math::Segment2D& self, haylen::math::Vec2 point) {
    return haylen::math::Geometry2D::distanceToSegment(self, point);
}

std::optional<haylen::math::Vec2> Geometry2DBinding::segmentIntersection(const haylen::math::Segment2D& self, haylen::math::Segment2D other) {
    return haylen::math::Geometry2D::intersection(self, other);
}

// Tells circles and rectangles apart by the forms that each of them takes.
int Geometry2DBinding::circleIntersects(lua_State* L) {
    const haylen::math::Circle2D& self = lua::Userdata::check<haylen::math::Circle2D>(L, 1);
    const bool round = lua::Stack::is<haylen::math::Circle2D>(L, 2);
    lua::Stack::push(L, round ? haylen::math::Geometry2D::intersects(self, lua::Stack::read<haylen::math::Circle2D>(L, 2)) : haylen::math::Geometry2D::intersects(self, lua::Stack::read<haylen::math::Rect2D>(L, 2)));
    return 1;
}

void Geometry2DBinding::install(lua_State* L) {
    using haylen::math::Circle2D;
    using haylen::math::Segment2D;

    lua::ClassBuilder<Circle2D>(L).field<&Circle2D::center>("center").checkedField<&Circle2D::radius, &checkRadius>("radius").method<&Circle2D::contains>("contains").function("intersects", &lua::Binding::native<&circleIntersects>).method<&Circle2D::getBounds>("bounds").install();

    lua::ClassBuilder<Segment2D>(L).field<&Segment2D::start>("start").field<&Segment2D::end>("end").function("length", &lua::Binding::function<&segmentLength>).function("closestPoint", &lua::Binding::function<&segmentClosestPoint>).function("distance", &lua::Binding::function<&segmentDistance>).function("intersection", &lua::Binding::function<&segmentIntersection>).install();
}

void Geometry2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"circle2d", &lua::Binding::function<&newCircle>},
        {"segment2d", &lua::Binding::function<&newSegment>},
        {"rect2dFromMinMax", &lua::Binding::function<&haylen::math::Rect2D::fromMinMax>},
        {"rect2dFromCenter", &lua::Binding::function<&haylen::math::Rect2D::fromCenter>},
        {"rect2dBounds", &lua::Binding::function<&pointBounds>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::math
