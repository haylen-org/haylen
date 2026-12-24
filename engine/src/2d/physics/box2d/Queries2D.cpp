#include "2d/physics/box2d/Queries2D.hpp"

#include <algorithm>
#include <array>
#include <variant>

#include "2d/physics/box2d/Converter2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics2d::box2d {

bool Queries2D::Gather::sees(b2ShapeId shape) const {
    if (!filter->sensors && b2Shape_IsSensor(shape)) {
        return false;
    }

    const BodyId body = b2StoreBodyId(b2Shape_GetBody(shape));
    return std::ranges::find(filter->ignored, body) == filter->ignored.end();
}

Queries2D::Hit Queries2D::makeHit(b2ShapeId shape, b2Pos point, b2Vec2 normal, float distance, float scale) {
    return {.body = b2StoreBodyId(b2Shape_GetBody(shape)), .shape = Converter2D::toChild(shape), .point = Converter2D::toPixels(point, scale), .normal = {normal.x, normal.y}, .distance = distance};
}

// Box2D clips the cast at the fraction that the callback answers, so the closest hit clips it at its own fraction, the first hit ends it at 0, and a cast that keeps every hit goes on to the end.
float Queries2D::report(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
        Gather& gather = *static_cast<Gather*>(context);
        if ((gather.skipStart && fraction == 0.0F) || !gather.sees(shape)) {
            return -1.0F;
        }

        const Hit hit = makeHit(shape, point, normal, fraction * gather.length, gather.scale);
        if (gather.found != nullptr) {
            gather.found->push_back(hit);
            return 1.0F;
        }

        if (!gather.best || hit.distance < gather.best->distance) {
            gather.best = hit;
        }

        return gather.collect == Collect::Any ? 0.0F : fraction;
    });
    // clang-format on
}

bool Queries2D::overlap(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&] {
        const Overlap& found = *static_cast<Overlap*>(context);
        if (!found.filter->sensors && b2Shape_IsSensor(shape)) {
            return true;
        }

        const BodyId body = b2StoreBodyId(b2Shape_GetBody(shape));
        if (std::ranges::find(found.filter->ignored, body) == found.filter->ignored.end()) {
            found.parts->push_back(b2StoreShapeId(shape));
        }

        return true;
    });
    // clang-format on
}

bool Queries2D::collectNearby(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&]() -> bool {
        const Nearest& nearby = *static_cast<Nearest*>(context);
        const b2BodyId bodyId = b2Shape_GetBody(shape);
        const BodyId body = b2StoreBodyId(bodyId);
        if (body == nearby.self || std::ranges::find(*nearby.found, body, &Nearby::body) != nearby.found->end()) {
            return true;
        }

        const b2AABB bounds = b2Body_ComputeBounds(bodyId);
        const math::Vec2 middle = Converter2D::toRect(bounds, nearby.scale).getCenter();
        nearby.found->push_back({.body = body, .point = middle, .category = Converter2D::toCollisionFilter(b2Shape_GetFilter(shape)).category});
        return true;
    });
    // clang-format on
}

// The closest part of a body that the line does not skip clips the line there, so the cast ends at the first blocker.
float Queries2D::clipLine(b2ShapeId shape, b2Pos, b2Vec2, float fraction, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
        Line& line = *static_cast<Line*>(context);
        const BodyId body = b2StoreBodyId(b2Shape_GetBody(shape));
        if (body == line.skipped || body == line.alsoSkipped) {
            return -1.0F;
        }

        line.body = body;
        return fraction;
    });
    // clang-format on
}

void Queries2D::castRayInto(b2WorldId world, const math::Ray2D& ray, Gather& gather) {
    const b2Vec2 origin = Converter2D::toMeters(ray.origin, gather.scale);
    const b2Vec2 translation = Converter2D::toMeters(ray.direction * ray.length, gather.scale);
    static_cast<void>(b2World_CastRay(world, origin, translation, Converter2D::toQueryFilter(gather.filter->mask), &report, &gather));
}

std::optional<Queries2D::Hit> Queries2D::castRay(b2WorldId world, float scale, const math::Ray2D& ray, Collect collect, const QueryFilter& filter) {
    Gather gather{.scale = scale, .filter = &filter, .collect = collect, .skipStart = true, .length = ray.length};
    castRayInto(world, ray, gather);
    return gather.best;
}

void Queries2D::castRayAll(b2WorldId world, float scale, const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) {
    hits.clear();
    Gather gather{.scale = scale, .filter = &filter, .skipStart = true, .length = ray.length, .found = &hits};
    castRayInto(world, ray, gather);
}

b2ShapeProxy Queries2D::makeProxy(std::span<const math::Vec2> points, float radius, math::Vec2 position, float rotation, float scale) {
    std::array<b2Vec2, B2_MAX_POLYGON_VERTICES> corners{};
    for (std::size_t index = 0; index < points.size(); ++index) {
        corners[index] = Converter2D::toMeters(points[index], scale);
    }

    return b2MakeOffsetProxy(corners.data(), static_cast<int>(points.size()), radius / scale, Converter2D::toMeters(position, scale), b2MakeRot(rotation));
}

void Queries2D::makeProxies(const CollisionShape2D& shape, math::Vec2 position, float rotation, float scale, std::vector<b2ShapeProxy>& convex) {
    const CollisionShape2D::Geometry& geometry = shape.getGeometry();
    if (const auto* circle = std::get_if<CollisionShape2D::Circle>(&geometry)) {
        const std::array<math::Vec2, 1> center{};
        convex.push_back(makeProxy(center, circle->radius, position, rotation, scale));
    } else if (const auto* box = std::get_if<CollisionShape2D::Box>(&geometry)) {
        const math::Vec2 half = box->size * 0.5F;
        const std::array<math::Vec2, 4> corners{math::Vec2{-half.x, -half.y}, math::Vec2{half.x, -half.y}, half, math::Vec2{-half.x, half.y}};
        convex.push_back(makeProxy(corners, 0.0F, position, rotation, scale));
    } else if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        const std::array<math::Vec2, 2> ends{capsule->first, capsule->second};
        convex.push_back(makeProxy(ends, capsule->radius, position, rotation, scale));
    } else if (const auto* segment = std::get_if<CollisionShape2D::Segment>(&geometry)) {
        const std::array<math::Vec2, 2> ends{segment->first, segment->second};
        convex.push_back(makeProxy(ends, 0.0F, position, rotation, scale));
    } else if (std::holds_alternative<CollisionShape2D::Polygon>(geometry)) {
        for (const std::vector<math::Vec2>& piece : shape.getPieces()) {
            convex.push_back(makeProxy(piece, 0.0F, position, rotation, scale));
        }
    } else if (const auto* chain = std::get_if<CollisionShape2D::Chain>(&geometry)) {
        const std::size_t count = chain->points.size();
        const std::size_t segments = chain->loop ? count : count - 1;
        for (std::size_t index = 0; index < segments; ++index) {
            const std::array<math::Vec2, 2> ends{chain->points[index], chain->points[(index + 1) % count]};
            convex.push_back(makeProxy(ends, 0.0F, position, rotation, scale));
        }
    } else if (const auto* compound = std::get_if<CollisionShape2D::Compound>(&geometry)) {
        for (const CollisionShape2D::Child& child : compound->children) {
            makeProxies(*child.shape, position + child.position.rotated(rotation), rotation + child.rotation, scale, convex);
        }
    }
}

std::optional<Queries2D::Hit> Queries2D::castShape(b2WorldId world, float scale, const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter, std::vector<Hit>* hits) {
    if (hits != nullptr) {
        hits->clear();
    }

    proxies.clear();
    makeProxies(shape, start.position, start.rotation, scale, proxies);

    // A shape of several parts casts each part, so the closest hit of the shape is the closest hit of any part.
    Gather gather{.scale = scale, .filter = &filter, .collect = collect, .length = motion.getLength(), .found = hits};
    const b2Vec2 translation = Converter2D::toMeters(motion, scale);
    const b2QueryFilter query = Converter2D::toQueryFilter(filter.mask);
    for (const b2ShapeProxy& proxy : proxies) {
        static_cast<void>(b2World_CastShape(world, b2Pos_zero, &proxy, translation, query, &report, &gather));
        if (collect == Collect::Any && gather.best) {
            break;
        }
    }

    return gather.best;
}

void Queries2D::toBodies(std::vector<BodyId>& bodies) const {
    bodies.clear();
    for (const std::uint64_t part : parts) {
        const BodyId body = b2StoreBodyId(b2Shape_GetBody(b2LoadShapeId(part)));
        if (std::ranges::find(bodies, body) == bodies.end()) {
            bodies.push_back(body);
        }
    }
}

void Queries2D::overlapProxy(b2WorldId world, const b2ShapeProxy& proxy, const QueryFilter& filter) {
    Overlap gathered{.filter = &filter, .parts = &parts};
    static_cast<void>(b2World_OverlapShape(world, b2Pos_zero, &proxy, Converter2D::toQueryFilter(filter.mask), &overlap, &gathered));
}

void Queries2D::overlapShape(b2WorldId world, float scale, const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& bodies) {
    proxies.clear();
    makeProxies(shape, transform.position, transform.rotation, scale, proxies);

    parts.clear();
    for (const b2ShapeProxy& proxy : proxies) {
        overlapProxy(world, proxy, filter);
    }

    toBodies(bodies);
}

void Queries2D::queryCircle(b2WorldId world, float scale, const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& bodies) {
    const std::array<math::Vec2, 1> center{};
    parts.clear();
    overlapProxy(world, makeProxy(center, circle.radius, circle.center, 0.0F, scale), filter);
    toBodies(bodies);
}

void Queries2D::queryRect(b2WorldId world, float scale, const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& bodies) {
    parts.clear();
    Overlap gathered{.filter = &filter, .parts = &parts};
    const b2AABB box{Converter2D::toMeters(rect.getMin(), scale), Converter2D::toMeters(rect.getMax(), scale)};
    static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, box, Converter2D::toQueryFilter(filter.mask), &overlap, &gathered));
    toBodies(bodies);
}

void Queries2D::queryPoint(b2WorldId world, float scale, math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& bodies) {
    parts.clear();
    Overlap gathered{.filter = &filter, .parts = &parts};
    const b2Vec2 location = Converter2D::toMeters(point, scale);
    static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, b2AABB{location, location}, Converter2D::toQueryFilter(filter.mask), &overlap, &gathered));
    std::erase_if(parts, [location](std::uint64_t part) { return !b2Shape_TestPoint(b2LoadShapeId(part), location); });
    toBodies(bodies);
}

void Queries2D::pick(b2WorldId world, float scale, math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& bodies) {
    const std::array<math::Vec2, 1> center{};
    parts.clear();
    overlapProxy(world, makeProxy(center, radius, point, 0.0F, scale), filter);

    const b2Vec2 location = Converter2D::toMeters(point, scale);
    nearest.clear();
    for (const std::uint64_t part : parts) {
        const b2ShapeId id = b2LoadShapeId(part);
        const float distance = b2Shape_TestPoint(id, location) ? 0.0F : b2Distance(b2Shape_GetClosestPoint(id, location), location);
        nearest.emplace_back(distance, part);
    }

    // Parts at the same distance sort by their ids, so their order never depends on the broad phase, and a sort in place allocates nothing.
    std::ranges::sort(nearest);
    for (std::size_t index = 0; index < nearest.size(); ++index) {
        parts[index] = nearest[index].second;
    }

    toBodies(bodies);
}

void Queries2D::findBodies(b2WorldId world, float scale, math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) {
    found.clear();
    Nearest nearby{.self = self, .scale = scale, .found = &found};
    const b2Vec2 low = Converter2D::toMeters(center - math::Vec2{reach, reach}, scale);
    const b2Vec2 high = Converter2D::toMeters(center + math::Vec2{reach, reach}, scale);
    const b2AABB box{.lowerBound = b2Vec2{std::min(low.x, high.x), std::min(low.y, high.y)}, .upperBound = b2Vec2{std::max(low.x, high.x), std::max(low.y, high.y)}};
    static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, box, Converter2D::toQueryFilter(mask), &collectNearby, &nearby));
}

std::optional<Queries2D::BodyId> Queries2D::castLine(b2WorldId world, float scale, math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) {
    Line line{.skipped = skipped, .alsoSkipped = alsoSkipped};
    static_cast<void>(b2World_CastRay(world, Converter2D::toMeters(from, scale), Converter2D::toMeters(to - from, scale), Converter2D::toQueryFilter(mask), &clipLine, &line));
    return line.body;
}

} // namespace haylen::physics2d::box2d
