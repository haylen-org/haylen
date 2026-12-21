#pragma once

#include <box2d/box2d.h>

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d::box2d {

// Answers the queries of a Box2D world in world units. The casts of rays, `findBodies` and `castLine` keep what they find on the stack of their thread, so the threads of a batch and of the senses run them side by side, and the other queries reuse storage of their own, so a query allocates nothing once it grew.
class Queries2D final {
  public:
    using BodyId = physics2d::Simulation2D::BodyId;
    using Collect = physics2d::Simulation2D::Collect;
    using Hit = physics2d::Simulation2D::Hit;
    using Nearby = physics2d::Simulation2D::Nearby;
    using QueryFilter = physics2d::Simulation2D::QueryFilter;

    [[nodiscard]] static std::optional<Hit> castRay(b2WorldId world, float scale, const math::Ray2D& ray, Collect collect, const QueryFilter& filter);
    static void castRayAll(b2WorldId world, float scale, const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits);
    [[nodiscard]] std::optional<Hit> castShape(b2WorldId world, float scale, const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter, std::vector<Hit>* hits);
    void overlapShape(b2WorldId world, float scale, const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& bodies);
    void queryPoint(b2WorldId world, float scale, math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& bodies);
    void queryCircle(b2WorldId world, float scale, const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& bodies);
    void queryRect(b2WorldId world, float scale, const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& bodies);
    void pick(b2WorldId world, float scale, math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& bodies);
    static void findBodies(b2WorldId world, float scale, math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found);
    [[nodiscard]] static std::optional<BodyId> castLine(b2WorldId world, float scale, math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped);

  private:
    // The hits of one cast as Box2D reports them, the closest one or the first one it found, or every one in `found`.
    struct Gather {
        float scale = 1.0F;
        const QueryFilter* filter = nullptr;
        Collect collect = Collect::Closest;
        bool skipStart = false;

        // The length in world units that the fractions of Box2D measure.
        float length = 0.0F;
        std::optional<Hit> best{};
        std::vector<Hit>* found = nullptr;

        [[nodiscard]] bool sees(b2ShapeId shape) const;
    };

    // The parts that an overlap of Box2D finds, which skips sensors and the bodies to ignore as a cast does.
    struct Overlap {
        const QueryFilter* filter = nullptr;
        std::vector<std::uint64_t>* parts = nullptr;
    };

    struct Nearest {
        BodyId self = 0;
        float scale = 1.0F;
        std::vector<Nearby>* found = nullptr;
    };

    struct Line {
        BodyId skipped = 0;
        BodyId alsoSkipped = 0;
        std::optional<BodyId> body{};
    };

    static float report(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context);
    static bool overlap(b2ShapeId shape, void* context);
    static bool collectNearby(b2ShapeId shape, void* context);
    static float clipLine(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context);
    static void castRayInto(b2WorldId world, const math::Ray2D& ray, Gather& gather);
    [[nodiscard]] static Hit makeHit(b2ShapeId shape, b2Pos point, b2Vec2 normal, float distance, float scale);

    // Fills `convex` with the convex parts of a shape placed at the transform, in meters. A compound places each child in its own space, and a chain sweeps each of its segments.
    static void makeProxies(const CollisionShape2D& shape, math::Vec2 position, float rotation, float scale, std::vector<b2ShapeProxy>& convex);
    [[nodiscard]] static b2ShapeProxy makeProxy(std::span<const math::Vec2> points, float radius, math::Vec2 position, float rotation, float scale);

    // Turns the parts that an overlap found into their bodies, each once, in the order of their first part.
    void toBodies(std::vector<BodyId>& bodies) const;
    void overlapProxy(b2WorldId world, const b2ShapeProxy& proxy, const QueryFilter& filter);

    std::vector<std::uint64_t> parts;
    std::vector<b2ShapeProxy> proxies;
    std::vector<std::pair<float, std::uint64_t>> nearest;
};

} // namespace haylen::physics2d::box2d
