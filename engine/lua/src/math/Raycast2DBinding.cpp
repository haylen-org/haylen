#include "math/Raycast2DBinding.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Raycast2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::math {

void Raycast2DBinding::pushHit(lua_State* L, const haylen::math::RayHit2D& hit, float length) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, hit.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit.normal);
    lua_setfield(L, -2, "normal");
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

const haylen::math::Ray2D& Raycast2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::math::Ray2D>(L, 1);
}

// Casts against the shape at index 2, which its type names.
int Raycast2DBinding::cast(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    if (const auto* rect = lua::Userdata::test<haylen::math::Rect2D>(L, 2)) {
        pushResult(L, haylen::math::Raycast2D::rect(ray, *rect), ray.length, false);
    } else if (const auto* circle = lua::Userdata::test<haylen::math::Circle2D>(L, 2)) {
        pushResult(L, haylen::math::Raycast2D::circle(ray, *circle), ray.length, false);
    } else if (const auto* segment = lua::Userdata::test<haylen::math::Segment2D>(L, 2)) {
        pushResult(L, haylen::math::Raycast2D::segment(ray, *segment), ray.length, false);
    } else {
        throw std::runtime_error(std::format("A ray casts against a Rect2D, a Circle2D or a Segment2D, not a {}.", luaL_typename(L, 2)));
    }

    return 1;
}

int Raycast2DBinding::castPolygon(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    pushResult(L, haylen::math::Raycast2D::polygon(ray, lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2)), ray.length, true);
    return 1;
}

// Casts against a polyline with `ray:castChain(points, {closed})`, where a closed chain also joins the last point to the first.
int Raycast2DBinding::castChain(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    const std::vector<haylen::math::Vec2> points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2);
    bool closed = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kChainFields})) {
        fields->read("closed", closed);
    }

    pushResult(L, haylen::math::Raycast2D::chain(ray, points, closed), ray.length, true);
    return 1;
}

int Raycast2DBinding::castSegments(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    pushResult(L, haylen::math::Raycast2D::segments(ray, lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 2)), ray.length, true);
    return 1;
}

// Returns every crossed segment with `ray:castSegmentsAll(segments, {limit})`, sorted by distance and cut to the limit.
int Raycast2DBinding::castSegmentsAll(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    const std::vector<haylen::math::Segment2D> walls = lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 2);
    std::size_t limit = 0;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kSegmentsFields})) {
        fields->read("limit", limit);
    }

    std::vector<haylen::math::RayHit2D> hits;
    haylen::math::Raycast2D::segmentsAll(ray, walls, limit, hits);

    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, hits[index], ray.length);
        setIndex(L, hits[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Bounces the ray off segments with `ray:bounce(segments, bounces)` and returns the bounce hits and the point where the path ends. Hit distances and fractions measure the whole path up to each bounce.
int Raycast2DBinding::bounce(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    const std::vector<haylen::math::Segment2D> walls = lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 2);
    const auto bounces = lua::Stack::read<int>(L, 3);
    luaL_argcheck(L, bounces >= 0, 2, "the bounce count must not be negative");

    std::vector<haylen::math::RayHit2D> hits;
    const haylen::math::Ray2D last = haylen::math::Raycast2D::bounce(ray, bounces, [&walls](const haylen::math::Ray2D& leg) { return haylen::math::Raycast2D::segments(leg, walls); }, hits);

    lua_createtable(L, static_cast<int>(hits.size()), 0);
    float traveled = 0.0F;
    for (std::size_t index = 0; index < hits.size(); ++index) {
        traveled += hits[index].distance;
        haylen::math::RayHit2D along = hits[index];
        along.distance = traveled;
        pushHit(L, along, ray.length);
        setIndex(L, along);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua::Stack::push(L, last.getEndPoint());
    return 2;
}

// Casts a fan of rays around the ray against segments with `ray:castFan(segments, spread, count)`. Each entry is the hit of one ray, or `false` when that ray hit nothing.
int Raycast2DBinding::castFan(lua_State* L) {
    const haylen::math::Ray2D& ray = check(L);
    const std::vector<haylen::math::Segment2D> walls = lua::Stack::read<std::vector<haylen::math::Segment2D>>(L, 2);
    const auto spread = lua::Stack::read<float>(L, 3);
    const auto count = lua::Stack::read<std::size_t>(L, 4);

    std::vector<std::optional<haylen::math::RayHit2D>> results;
    haylen::math::Raycast2D::fan(ray.origin, ray.direction.getAngle(), spread, count, ray.length, [&walls](const haylen::math::Ray2D& cast) { return haylen::math::Raycast2D::segments(cast, walls); }, results);

    lua_createtable(L, static_cast<int>(results.size()), 0);
    for (std::size_t index = 0; index < results.size(); ++index) {
        if (results[index]) {
            pushHit(L, *results[index], ray.length);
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
    lua::ClassBuilder<Ray2D>(L).field<&Ray2D::origin>("origin").checkedField<&Ray2D::direction, &checkDirection>("direction").field<&Ray2D::length>("length").method<&Ray2D::at>("at").method<&Ray2D::getEndPoint>("endPoint").method<&Ray2D::fractionAt>("fractionAt").function("cast", &lua::Binding::native<&cast>).function("castPolygon", &lua::Binding::native<&castPolygon>).function("castChain", &lua::Binding::native<&castChain>).function("castSegments", &lua::Binding::native<&castSegments>).function("castSegmentsAll", &lua::Binding::native<&castSegmentsAll>).function("bounce", &lua::Binding::native<&bounce>).function("castFan", &lua::Binding::native<&castFan>).install();
}

void Raycast2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"ray2d", &lua::Binding::function<&newRay>},
        {"ray2dBetween", &lua::Binding::function<&haylen::math::Ray2D::between>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::math
