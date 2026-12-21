#pragma once

#include <box2d/box2d.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/QueryFilter2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Answers the queries of one 2D world through Box2D, with storage that every query reuses, so a query allocates nothing once it grew. The rays of a batch run on several threads at once and touch none of that storage.
class WorldQueries2D final {
  public:
    // Which hits a cast keeps: the closest one, the first one it finds, or every one in order from its start.
    enum class Collect : std::uint8_t {
        Closest,
        Any,
        All,
    };

    explicit WorldQueries2D(World2D& owner) noexcept : world(owner) {}

    WorldQueries2D(const WorldQueries2D&) = delete;
    WorldQueries2D& operator=(const WorldQueries2D&) = delete;

    // Returns the hit that the collection keeps, and fills `hits` with every hit for `Collect::All`.
    [[nodiscard]] std::optional<RaycastHit2D> castRay(const math::Ray2D& ray, Collect collect, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits);
    [[nodiscard]] std::optional<RaycastHit2D> castShape(const CollisionShape2D& shape, const World2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits);

    void overlapShape(const CollisionShape2D& shape, const World2D::Transform& transform, std::vector<Body2D>& bodies, const QueryFilter2D& filter);
    void queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const QueryFilter2D& filter);
    void queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const QueryFilter2D& filter);
    void queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const QueryFilter2D& filter);
    void pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const QueryFilter2D& filter);
    void raycastBatch(RayBatch2D& batch, const QueryFilter2D& filter);

  private:
    // The hits of one cast as Box2D reports them, the closest one or the first one it found, or every one in `found` when the cast keeps them all or an `accept` function picks among them.
    struct Gather {
        World2D* world = nullptr;
        float scale = 1.0F;
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        const std::vector<std::uint64_t>* ignored = nullptr;
        Collect collect = Collect::Closest;
        bool skipStart = false;

        // The span of the cast that Box2D measures its fractions over, and the length that the fraction of a hit measures, both in world units.
        float reach = 0.0F;
        float length = 0.0F;
        std::optional<RaycastHit2D> best{};
        std::vector<RaycastHit2D>* found = nullptr;

        [[nodiscard]] bool sees(b2ShapeId shape) const;
        [[nodiscard]] RaycastHit2D makeHit(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction) const;
    };

    // The parts that an overlap of Box2D finds, which skips sensors and the bodies to ignore as a cast does.
    struct Overlap {
        bool sensors = false;
        const std::vector<std::uint64_t>* ignored = nullptr;
        std::vector<std::uint64_t>* parts = nullptr;
    };

    // Takes the storage of one more cast for the time of a cast, since an `accept` function may start a cast of its own while the hits of the cast around it wait.
    class Depth final {
      public:
        explicit Depth(WorldQueries2D& owner);
        ~Depth();

        Depth(const Depth&) = delete;
        Depth& operator=(const Depth&) = delete;

        [[nodiscard]] std::vector<RaycastHit2D>& getHits() noexcept {
            return hits;
        }

      private:
        WorldQueries2D& queries;
        std::vector<RaycastHit2D>& hits;
    };

    // A ray without end reaches this far, in meters, past every point of the space that Box2D holds.
    static constexpr float kMaxReachMeters = 4.0e5F;

    // The rays of a batch run in chunks of at least this many rays for each worker.
    static constexpr std::size_t kBatchChunk = 64;

    static float report(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void* context);
    static bool overlap(b2ShapeId shape, void* context);
    [[nodiscard]] static bool isBefore(const RaycastHit2D& lhs, const RaycastHit2D& rhs) noexcept;

    // Checks the bodies to ignore and keeps their ids for the callbacks of Box2D.
    void resolveIgnored(const QueryFilter2D& filter);
    [[nodiscard]] Gather makeGather(Collect collect, const QueryFilter2D& filter) const;
    void castRayInto(const math::Ray2D& ray, Gather& gather) const;

    // Picks the hit of a cast that gathered every hit into `gather.found`, after sorting them from its start, and fills `hits` with the ones that `accept` takes for `Collect::All`.
    [[nodiscard]] static std::optional<RaycastHit2D> finish(Gather& gather, const QueryFilter2D& filter, std::vector<RaycastHit2D>* hits);

    // Fills `convex` with the convex parts of a shape placed at the transform, in meters.
    void makeProxies(const CollisionShape2D& shape, math::Vec2 position, float rotation, std::vector<b2ShapeProxy>& convex) const;
    [[nodiscard]] b2ShapeProxy makeProxy(std::span<const math::Vec2> points, float radius, math::Vec2 position, float rotation) const;

    // Turns the parts that an overlap found into their bodies, each once, in the order of their first part.
    void toBodies(std::vector<Body2D>& bodies) const;
    void overlapProxy(const b2ShapeProxy& proxy, const QueryFilter2D& filter);
    void castBatchRays(RayBatch2D& batch, std::size_t begin, std::size_t end, const QueryFilter2D& filter) const;

    World2D& world;
    std::vector<std::uint64_t> ignored;
    std::vector<std::uint64_t> parts;
    std::vector<b2ShapeProxy> proxies;
    std::vector<std::pair<float, std::uint64_t>> nearest;
    // A deque keeps the storage of the casts around a nested cast in place while it grows.
    std::deque<std::vector<RaycastHit2D>> found;
    std::size_t depth = 0;
};

} // namespace haylen::physics2d
