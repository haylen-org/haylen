#include "math/Raycast2DBinding.hpp"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Raycast2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

void Raycast2DBinding::pushHit(lua_State* L, const haylen::math::RayHit2D& hit, float length) {
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, hit.point.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, hit.point.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, hit.normal.x);
    lua_setfield(L, -2, "normalX");
    lua::Stack::push(L, hit.normal.y);
    lua_setfield(L, -2, "normalY");
    lua::Stack::push(L, hit.distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, std::isfinite(length) && length > 0.0F ? hit.distance / length : 0.0F);
    lua_setfield(L, -2, "fraction");
}

void Raycast2DBinding::setIndex(lua_State* L, const haylen::math::RayHit2D& hit) {
    lua_pushinteger(L, static_cast<lua_Integer>(hit.index + 1));
    lua_setfield(L, -2, "index");
}

void Raycast2DBinding::pushResult(lua_State* L, const std::optional<haylen::math::RayHit2D>& hit, float length, bool indexed) {
    if (!hit) {
        lua_pushnil(L);
        return;
    }

    pushHit(L, *hit, length);

    if (indexed) {
        setIndex(L, *hit);
    }
}

int Raycast2DBinding::raycastSegment(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    pushResult(L, haylen::math::Raycast2D::segment(ray, lua::Stack::read<haylen::math::Segment2D>(L, 3)), ray.length, false);
    return 1;
}

int Raycast2DBinding::raycastRect(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    pushResult(L, haylen::math::Raycast2D::rect(ray, lua::Stack::read<haylen::math::Rect2D>(L, 3)), ray.length, false);
    return 1;
}

int Raycast2DBinding::raycastCircle(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    pushResult(L, haylen::math::Raycast2D::circle(ray, lua::Stack::read<haylen::math::Circle2D>(L, 3)), ray.length, false);
    return 1;
}

int Raycast2DBinding::raycastPolygon(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    pushResult(L, haylen::math::Raycast2D::polygon(ray, lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 3)), ray.length, true);
    return 1;
}

// Casts against a polyline with `raycastChain(from, to, points[, loop])`, where a loop also joins the last point to the first.
int Raycast2DBinding::raycastChain(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    const bool loop = !lua_isnoneornil(L, 4) && lua::Stack::read<bool>(L, 4);
    pushResult(L, haylen::math::Raycast2D::chain(ray, lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 3), loop), ray.length, true);
    return 1;
}

int Raycast2DBinding::raycastSegments(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    pushResult(L, haylen::math::Raycast2D::segments(ray, lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 3)), ray.length, true);
    return 1;
}

// Returns every crossed segment with `raycastSegmentsAll(from, to, segments[, limit])`, sorted by distance and cut to the limit.
int Raycast2DBinding::raycastSegmentsAll(lua_State* L) {
    const haylen::math::Ray2D ray = haylen::math::Ray2D::between(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2));
    const auto limit = lua_isnoneornil(L, 4) ? std::size_t{0} : lua::Stack::read<std::size_t>(L, 4);
    std::vector<haylen::math::RayHit2D> hits;
    haylen::math::Raycast2D::segmentsAll(ray, lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 3), limit, hits);

    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, hits[index], ray.length);
        setIndex(L, hits[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Bounces a ray off segments with `bounceRay(origin, direction, length, bounces, segments)` and returns the bounce hits and the point where the path ends. Hit distances and fractions measure the whole path up to each bounce.
int Raycast2DBinding::bounceRay(lua_State* L) {
    const haylen::math::Vec2 origin = lua::Stack::read<haylen::math::Vec2>(L, 1);
    const haylen::math::Vec2 aim = lua::Stack::read<haylen::math::Vec2>(L, 2);
    luaL_argcheck(L, !aim.isZero(), 2, "the direction must not be zero");
    const haylen::math::Vec2 direction = aim.getNormalized();
    const auto length = lua::Stack::read<float>(L, 3);
    const auto bounces = lua::Stack::read<int>(L, 4);
    luaL_argcheck(L, bounces >= 0, 4, "the bounce count must not be negative");
    const std::vector<haylen::math::Segment2D> walls = lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 5);

    std::vector<haylen::math::RayHit2D> hits;
    const haylen::math::Ray2D last = haylen::math::Raycast2D::bounce(haylen::math::Ray2D{origin, direction, length}, bounces, [&walls](const haylen::math::Ray2D& ray) { return haylen::math::Raycast2D::segments(ray, walls); }, hits);

    lua_createtable(L, static_cast<int>(hits.size()), 0);
    float traveled = 0.0F;
    for (std::size_t index = 0; index < hits.size(); ++index) {
        traveled += hits[index].distance;
        haylen::math::RayHit2D along = hits[index];
        along.distance = traveled;
        pushHit(L, along, length);
        setIndex(L, along);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    const haylen::math::Vec2 end = last.getEndPoint();
    lua::Stack::push(L, end.x);
    lua::Stack::push(L, end.y);
    return 3;
}

// Casts a fan of rays against segments with `rayFan(origin, angle, spread, count, length, segments)`. Each entry is the hit of one ray, or `false` when that ray hit nothing.
int Raycast2DBinding::rayFan(lua_State* L) {
    const haylen::math::Vec2 origin = lua::Stack::read<haylen::math::Vec2>(L, 1);
    const auto angle = lua::Stack::read<float>(L, 2);
    const auto spread = lua::Stack::read<float>(L, 3);
    const auto count = lua::Stack::read<std::size_t>(L, 4);
    const auto length = lua::Stack::read<float>(L, 5);
    const std::vector<haylen::math::Segment2D> walls = lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 6);

    std::vector<std::optional<haylen::math::RayHit2D>> results;
    haylen::math::Raycast2D::fan(origin, angle, spread, count, length, [&walls](const haylen::math::Ray2D& ray) { return haylen::math::Raycast2D::segments(ray, walls); }, results);

    lua_createtable(L, static_cast<int>(results.size()), 0);
    for (std::size_t index = 0; index < results.size(); ++index) {
        if (results[index]) {
            pushHit(L, *results[index], length);
            setIndex(L, *results[index]);
        } else {
            lua_pushboolean(L, 0);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void Raycast2DBinding::checkDirection(haylen::math::Vec2 direction) {
    if (!(std::fabs(direction.getLength() - 1.0F) <= 1e-4F)) {
        throw std::invalid_argument("The direction of a ray must have a length of one. Make the ray with \"ray2d\" of \"haylen.math\", which scales its direction.");
    }
}

// A ray without a length has no end.
haylen::math::Ray2D Raycast2DBinding::newRay(haylen::math::Vec2 origin, haylen::math::Vec2 direction, std::optional<float> length) {
    return {origin, direction.getNormalized(), length.value_or(std::numeric_limits<float>::infinity())};
}

void Raycast2DBinding::install(lua_State* L) {
    using haylen::math::Ray2D;
    lua::ClassBuilder<Ray2D>(L).field<&Ray2D::origin>("origin").checkedField<&Ray2D::direction, &checkDirection>("direction").field<&Ray2D::length>("length").method<&Ray2D::at>("at").method<&Ray2D::getEndPoint>("endPoint").method<&Ray2D::fractionAt>("fractionAt").install();
}

void Raycast2DBinding::addFunctions(lua_State* L) {
    const luaL_Reg functions[] = {
        {"ray2d", &lua::Binding::function<&newRay>}, {"ray2dBetween", &lua::Binding::function<&haylen::math::Ray2D::between>}, {"raycastSegment", &lua::Binding::native<&raycastSegment>}, {"raycastRect", &lua::Binding::native<&raycastRect>}, {"raycastCircle", &lua::Binding::native<&raycastCircle>}, {"raycastPolygon", &lua::Binding::native<&raycastPolygon>}, {"raycastChain", &lua::Binding::native<&raycastChain>}, {"raycastSegments", &lua::Binding::native<&raycastSegments>}, {"raycastSegmentsAll", &lua::Binding::native<&raycastSegmentsAll>}, {"bounceRay", &lua::Binding::native<&bounceRay>}, {"rayFan", &lua::Binding::native<&rayFan>}, {nullptr, nullptr},
    };
    luaL_setfuncs(L, functions, 0);
}

} // namespace haylen::lua::math
