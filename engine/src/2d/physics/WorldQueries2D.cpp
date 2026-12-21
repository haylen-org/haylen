#include "2d/physics/WorldQueries2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <variant>

#include "2d/physics/Box2DConverter.hpp"
#include "2d/physics/QueryValidator2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

WorldQueries2D::Depth::Depth(WorldQueries2D& owner) : queries(owner), hits(owner.depth < owner.found.size() ? owner.found[owner.depth] : owner.found.emplace_back()) {
    ++queries.depth;
    hits.clear();
}

WorldQueries2D::Depth::~Depth() {
    --queries.depth;
}

bool WorldQueries2D::Gather::sees(b2ShapeId shape) const {
    if (!sensors && b2Shape_IsSensor(shape)) {
        return false;
    }

    const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(shape));
    return std::ranges::find(*ignored, body) == ignored->end();
}

RaycastHit2D WorldQueries2D::Gather::makeHit(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction) const {
    const float distance = fraction * reach;
    const float share = length > 0.0F && std::isfinite(length) ? distance / length : 0.0F;
    const math::RayHit2D hit{.point = Box2DConverter::toPixels(point, scale), .normal = {normal.x, normal.y}, .distance = distance, .fraction = share};
    return {.hit = hit, .body = Body2D(world, b2StoreBodyId(b2Shape_GetBody(shape))), .shape = Box2DConverter::toChild(shape)};
}

// Box2D clips the cast at the fraction that the callback answers, so the closest hit clips it at its own fraction, the first hit ends it at 0, and a cast that keeps every hit goes on to the end.
float WorldQueries2D::report(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
        Gather& gather = *static_cast<Gather*>(context);
        if ((gather.skipStart && fraction == 0.0F) || !gather.sees(shape)) {
            return -1.0F;
        }

        const RaycastHit2D hit = gather.makeHit(shape, point, normal, fraction);
        if (gather.found != nullptr) {
            gather.found->push_back(hit);
            return 1.0F;
        }

        if (!gather.best || hit.hit.distance < gather.best->hit.distance) {
            gather.best = hit;
        }

        return gather.collect == Collect::Any ? 0.0F : fraction;
    });
    // clang-format on
}

bool WorldQueries2D::overlap(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&] {
        const Overlap& found = *static_cast<Overlap*>(context);
        if (!found.sensors && b2Shape_IsSensor(shape)) {
            return true;
        }

        const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(shape));
        if (std::ranges::find(*found.ignored, body) == found.ignored->end()) {
            found.parts->push_back(b2StoreShapeId(shape));
        }

        return true;
    });
    // clang-format on
}

// Hits at the same distance keep the order of their bodies and of the children of each body, so the order never depends on the tree of Box2D.
bool WorldQueries2D::isBefore(const RaycastHit2D& lhs, const RaycastHit2D& rhs) noexcept {
    if (lhs.hit.distance != rhs.hit.distance) {
        return lhs.hit.distance < rhs.hit.distance;
    }

    if (lhs.body.getId() != rhs.body.getId()) {
        return lhs.body.getId() < rhs.body.getId();
    }

    return lhs.shape.value_or(0) < rhs.shape.value_or(0);
}

void WorldQueries2D::resolveIgnored(const QueryFilter2D& filter) {
    ignored.clear();
    for (const Body2D& body : filter.ignore) {
        if (body.getWorld() != &world || !body.isValid()) {
            throw std::invalid_argument("The bodies that a 2D physics query ignores must be live bodies of its world.");
        }

        ignored.push_back(body.getId());
    }
}

WorldQueries2D::Gather WorldQueries2D::makeGather(Collect collect, const QueryFilter2D& filter) const {
    return {.world = &world, .scale = world.getPixelsPerMeter(), .mask = filter.mask, .sensors = filter.sensors, .ignored = &ignored, .collect = collect};
}

void WorldQueries2D::castRayInto(const math::Ray2D& ray, Gather& gather) const {
    const b2Vec2 origin = Box2DConverter::toMeters(ray.origin, gather.scale);
    const b2Vec2 translation = Box2DConverter::toMeters(ray.direction * gather.reach, gather.scale);
    static_cast<void>(b2World_CastRay(b2LoadWorldId(world.getHandle()), origin, translation, Box2DConverter::toQueryFilter(gather.mask), &report, &gather));
}

std::optional<RaycastHit2D> WorldQueries2D::finish(Gather& gather, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    std::vector<RaycastHit2D>& candidates = *gather.found;
    std::ranges::sort(candidates, &isBefore);
    if (hits != nullptr) {
        hits->clear();
    }

    // The `accept` function runs once Box2D finished, in order from the start of the cast, so it may run any code.
    for (const RaycastHit2D& hit : candidates) {
        if (filter.accept && !filter.accept(hit)) {
            continue;
        }

        if (hits == nullptr) {
            return hit;
        }

        hits->push_back(hit);
    }

    return std::nullopt;
}

std::optional<RaycastHit2D> WorldQueries2D::castRay(const math::Ray2D& ray, Collect collect, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkRay(ray, scale);
    resolveIgnored(filter);

    Gather gather = makeGather(collect, filter);
    gather.skipStart = true;
    gather.length = ray.length;
    gather.reach = std::min(ray.length, kMaxReachMeters * scale);
    if (gather.reach <= 0.0F) {
        if (hits != nullptr) {
            hits->clear();
        }

        return std::nullopt;
    }

    if (collect != Collect::All && !filter.accept) {
        castRayInto(ray, gather);
        return gather.best;
    }

    Depth scope(*this);
    gather.found = &scope.getHits();
    castRayInto(ray, gather);
    return finish(gather, filter, hits);
}

b2ShapeProxy WorldQueries2D::makeProxy(std::span<const math::Vec2> points, float radius, math::Vec2 position, float rotation) const {
    const float scale = world.getPixelsPerMeter();
    std::array<b2Vec2, B2_MAX_POLYGON_VERTICES> corners{};
    for (std::size_t index = 0; index < points.size(); ++index) {
        corners[index] = Box2DConverter::toMeters(points[index], scale);
    }

    return b2MakeOffsetProxy(corners.data(), static_cast<int>(points.size()), radius / scale, Box2DConverter::toMeters(position, scale), b2MakeRot(rotation));
}

// A compound places each child in its own space, and a chain sweeps each of its segments.
void WorldQueries2D::makeProxies(const CollisionShape2D& shape, math::Vec2 position, float rotation, std::vector<b2ShapeProxy>& convex) const {
    const CollisionShape2D::Geometry& geometry = shape.getGeometry();
    if (const auto* circle = std::get_if<CollisionShape2D::Circle>(&geometry)) {
        const std::array<math::Vec2, 1> center{};
        convex.push_back(makeProxy(center, circle->radius, position, rotation));
    } else if (const auto* box = std::get_if<CollisionShape2D::Box>(&geometry)) {
        const math::Vec2 half = box->size * 0.5F;
        const std::array<math::Vec2, 4> corners{math::Vec2{-half.x, -half.y}, math::Vec2{half.x, -half.y}, half, math::Vec2{-half.x, half.y}};
        convex.push_back(makeProxy(corners, 0.0F, position, rotation));
    } else if (const auto* capsule = std::get_if<CollisionShape2D::Capsule>(&geometry)) {
        const std::array<math::Vec2, 2> ends{capsule->first, capsule->second};
        convex.push_back(makeProxy(ends, capsule->radius, position, rotation));
    } else if (const auto* segment = std::get_if<CollisionShape2D::Segment>(&geometry)) {
        const std::array<math::Vec2, 2> ends{segment->first, segment->second};
        convex.push_back(makeProxy(ends, 0.0F, position, rotation));
    } else if (std::holds_alternative<CollisionShape2D::Polygon>(geometry)) {
        for (const std::vector<math::Vec2>& piece : shape.getPieces()) {
            convex.push_back(makeProxy(piece, 0.0F, position, rotation));
        }
    } else if (const auto* chain = std::get_if<CollisionShape2D::Chain>(&geometry)) {
        const std::size_t count = chain->points.size();
        const std::size_t segments = chain->loop ? count : count - 1;
        for (std::size_t index = 0; index < segments; ++index) {
            const std::array<math::Vec2, 2> ends{chain->points[index], chain->points[(index + 1) % count]};
            convex.push_back(makeProxy(ends, 0.0F, position, rotation));
        }
    } else if (const auto* compound = std::get_if<CollisionShape2D::Compound>(&geometry)) {
        for (const CollisionShape2D::Child& child : compound->children) {
            makeProxies(*child.shape, position + child.position.rotated(rotation), rotation + child.rotation, convex);
        }
    }
}

std::optional<RaycastHit2D> WorldQueries2D::castShape(const CollisionShape2D& shape, const World2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkTransform(start, scale);
    QueryValidator2D::checkMotion(motion, scale);
    resolveIgnored(filter);
    if (hits != nullptr) {
        hits->clear();
    }

    Gather gather = makeGather(collect, filter);
    gather.reach = motion.getLength();
    gather.length = gather.reach;
    if (gather.reach <= 0.0F) {
        return std::nullopt;
    }

    proxies.clear();
    makeProxies(shape, start.position, start.rotation, proxies);
    const b2WorldId id = b2LoadWorldId(world.getHandle());
    const b2Vec2 translation = Box2DConverter::toMeters(motion, scale);
    const bool gathers = collect == Collect::All || filter.accept;
    std::optional<Depth> scope;
    if (gathers) {
        scope.emplace(*this);
        gather.found = &scope->getHits();
    }

    for (const b2ShapeProxy& proxy : proxies) {
        static_cast<void>(b2World_CastShape(id, b2Pos_zero, &proxy, translation, Box2DConverter::toQueryFilter(gather.mask), &report, &gather));
        if (!gathers && collect == Collect::Any && gather.best) {
            break;
        }
    }

    if (!gathers) {
        return gather.best;
    }

    // A shape of several parts may hit one part of a body more than once, so each part keeps its closest hit.
    std::vector<RaycastHit2D>& candidates = *gather.found;
    std::ranges::sort(candidates, &isBefore);
    const auto repeated = std::ranges::unique(candidates, [](const RaycastHit2D& lhs, const RaycastHit2D& rhs) { return lhs.body == rhs.body && lhs.shape == rhs.shape; });
    candidates.erase(repeated.begin(), repeated.end());
    return finish(gather, filter, hits);
}

void WorldQueries2D::toBodies(std::vector<Body2D>& bodies) const {
    bodies.clear();
    for (const std::uint64_t part : parts) {
        const Body2D body(&world, b2StoreBodyId(b2Shape_GetBody(b2LoadShapeId(part))));
        if (std::ranges::find(bodies, body) == bodies.end()) {
            bodies.push_back(body);
        }
    }
}

void WorldQueries2D::overlapProxy(const b2ShapeProxy& proxy, const QueryFilter2D& filter) {
    Overlap gathered{.sensors = filter.sensors, .ignored = &ignored, .parts = &parts};
    static_cast<void>(b2World_OverlapShape(b2LoadWorldId(world.getHandle()), b2Pos_zero, &proxy, Box2DConverter::toQueryFilter(filter.mask), &overlap, &gathered));
}

void WorldQueries2D::overlapShape(const CollisionShape2D& shape, const World2D::Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    QueryValidator2D::checkTransform(transform, world.getPixelsPerMeter());
    resolveIgnored(filter);
    proxies.clear();
    makeProxies(shape, transform.position, transform.rotation, proxies);

    parts.clear();
    for (const b2ShapeProxy& proxy : proxies) {
        overlapProxy(proxy, filter);
    }

    toBodies(bodies);
}

void WorldQueries2D::queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    QueryValidator2D::checkCircle(circle, world.getPixelsPerMeter());
    resolveIgnored(filter);
    const std::array<math::Vec2, 1> center{};
    parts.clear();
    overlapProxy(makeProxy(center, circle.radius, circle.center, 0.0F), filter);
    toBodies(bodies);
}

void WorldQueries2D::queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkRect(rect, scale);
    resolveIgnored(filter);

    parts.clear();
    Overlap gathered{.sensors = filter.sensors, .ignored = &ignored, .parts = &parts};
    const b2AABB box{Box2DConverter::toMeters(rect.getMin(), scale), Box2DConverter::toMeters(rect.getMax(), scale)};
    static_cast<void>(b2World_OverlapAABB(b2LoadWorldId(world.getHandle()), b2Pos_zero, box, Box2DConverter::toQueryFilter(filter.mask), &overlap, &gathered));
    toBodies(bodies);
}

void WorldQueries2D::queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkPoint("point", point, scale);
    resolveIgnored(filter);

    parts.clear();
    Overlap gathered{.sensors = filter.sensors, .ignored = &ignored, .parts = &parts};
    const b2Vec2 location = Box2DConverter::toMeters(point, scale);
    static_cast<void>(b2World_OverlapAABB(b2LoadWorldId(world.getHandle()), b2Pos_zero, b2AABB{location, location}, Box2DConverter::toQueryFilter(filter.mask), &overlap, &gathered));
    std::erase_if(parts, [location](std::uint64_t part) { return !b2Shape_TestPoint(b2LoadShapeId(part), location); });
    toBodies(bodies);
}

void WorldQueries2D::pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter) {
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkPoint("point", point, scale);
    QueryValidator2D::checkRadius(radius, scale);
    resolveIgnored(filter);

    const std::array<math::Vec2, 1> center{};
    parts.clear();
    overlapProxy(makeProxy(center, radius, point, 0.0F), filter);

    const b2Vec2 location = Box2DConverter::toMeters(point, scale);
    nearest.clear();
    for (const std::uint64_t part : parts) {
        const b2ShapeId id = b2LoadShapeId(part);
        const float distance = b2Shape_TestPoint(id, location) ? 0.0F : b2Distance(b2Shape_GetClosestPoint(id, location), location);
        nearest.emplace_back(distance, part);
    }

    std::ranges::stable_sort(nearest, {}, &std::pair<float, std::uint64_t>::first);
    for (std::size_t index = 0; index < nearest.size(); ++index) {
        parts[index] = nearest[index].second;
    }

    toBodies(bodies);
}

void WorldQueries2D::castBatchRays(RayBatch2D& batch, std::size_t begin, std::size_t end, const QueryFilter2D& filter) const {
    const float scale = world.getPixelsPerMeter();
    for (std::size_t index = begin; index < end; ++index) {
        const math::Ray2D& ray = batch.rays[index];
        Gather gather = makeGather(Collect::Closest, filter);
        gather.skipStart = true;
        gather.reach = std::min(ray.length, kMaxReachMeters * scale);
        gather.length = ray.length;
        if (gather.reach > 0.0F) {
            castRayInto(ray, gather);
        }

        batch.hits[index] = gather.best;
    }
}

void WorldQueries2D::raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter) {
    if (filter.accept) {
        throw std::invalid_argument("A ray batch of a 2D world takes no \"accept\" function, since its rays run on the threads of the job system.");
    }

    const float scale = world.getPixelsPerMeter();
    for (const math::Ray2D& ray : batch.rays) {
        QueryValidator2D::checkRay(ray, scale);
    }

    resolveIgnored(filter);
    core::JobSystem* jobs = world.getJobs();
    if (jobs == nullptr || batch.size() <= kBatchChunk) {
        castBatchRays(batch, 0, batch.size(), filter);
        return;
    }

    // clang-format off
    jobs->parallelFor(0, batch.size(), kBatchChunk, [this, &batch, &filter](std::size_t begin, std::size_t end) {
        castBatchRays(batch, begin, end, filter);
    });
    // clang-format on
}

} // namespace haylen::physics2d
