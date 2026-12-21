#include "2d/physics/SenseQueries2D.hpp"

#include <algorithm>
#include <array>

#include "2d/physics/Box2DConverter.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

bool SenseQueries2D::collect(b2ShapeId shape, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, false, [&]() -> bool {
        Gather& gather = *static_cast<Gather*>(context);
        const b2BodyId bodyId = b2Shape_GetBody(shape);
        const std::uint64_t body = b2StoreBodyId(bodyId);
        if (body == gather.self || std::ranges::find(*gather.found, body, &Sight2D::Candidate::id) != gather.found->end()) {
            return true;
        }

        const b2AABB bounds = b2Body_ComputeBounds(bodyId);
        const math::Vec2 middle = Box2DConverter::toPixels({(bounds.lowerBound.x + bounds.upperBound.x) * 0.5F, (bounds.lowerBound.y + bounds.upperBound.y) * 0.5F}, gather.scale);
        gather.found->push_back({.id = body, .point = middle, .team = Box2DConverter::toCollisionFilter(b2Shape_GetFilter(shape)).category, .visible = false});
        return true;
    });
    // clang-format on
}

void SenseQueries2D::findBodies(b2WorldId world, float scale, math::Vec2 center, float reach, std::uint32_t mask, std::uint64_t self, std::vector<Sight2D::Candidate>& found) {
    found.clear();
    Gather gather{.scale = scale, .self = self, .found = &found};
    const b2Vec2 low = Box2DConverter::toMeters(center - math::Vec2{reach, reach}, scale);
    const b2Vec2 high = Box2DConverter::toMeters(center + math::Vec2{reach, reach}, scale);
    const b2QueryFilter filter = Box2DConverter::toQueryFilter(mask);
    static_cast<void>(b2World_OverlapAABB(world, b2Pos_zero, b2AABB{.lowerBound = b2Vec2{std::min(low.x, high.x), std::min(low.y, high.y)}, .upperBound = b2Vec2{std::max(low.x, high.x), std::max(low.y, high.y)}}, filter, &SenseQueries2D::collect, &gather));
}

// The closest shape of a body that the line does not skip clips the line there, so the cast ends at the first blocker.
float SenseQueries2D::clip(b2ShapeId shape, [[maybe_unused]] b2Pos point, [[maybe_unused]] b2Vec2 normal, float fraction, void* context) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0.0F, [&]() -> float {
        Closest& closest = *static_cast<Closest*>(context);
        const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(shape));
        if (body == closest.skipped || body == closest.alsoSkipped) {
            return -1.0F;
        }

        closest.body = body;
        return fraction;
    });
    // clang-format on
}

std::optional<std::uint64_t> SenseQueries2D::castRay(b2WorldId world, float scale, math::Vec2 from, math::Vec2 to, std::uint32_t mask, std::uint64_t skipped, std::uint64_t alsoSkipped) {
    Closest closest{.skipped = skipped, .alsoSkipped = alsoSkipped, .body = std::nullopt};
    const b2QueryFilter filter = Box2DConverter::toQueryFilter(mask);
    static_cast<void>(b2World_CastRay(world, Box2DConverter::toMeters(from, scale), Box2DConverter::toMeters(to - from, scale), filter, &SenseQueries2D::clip, &closest));
    return closest.body;
}

std::uint32_t SenseQueries2D::getCategory(std::uint64_t body) {
    std::array<b2ShapeId, 1> shapes{};
    if (b2Body_GetShapes(b2LoadBodyId(body), shapes.data(), 1) == 0) {
        return 0;
    }

    return Box2DConverter::toCollisionFilter(b2Shape_GetFilter(shapes[0])).category;
}

} // namespace haylen::physics2d
