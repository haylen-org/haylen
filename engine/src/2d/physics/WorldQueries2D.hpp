#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Checks the queries of one 2D world, hands them to its simulation and turns what the simulation finds into hits and handles, with storage that every query reuses, so a query allocates nothing once it grew. The rays of a batch run on several threads at once and touch none of that storage.
class WorldQueries2D final {
  public:
    // Which hits a cast keeps: the closest one, the first one it finds, or every one in order from its start.
    enum class Collect : std::uint8_t {
        Closest,
        Any,
        All,
    };

    explicit WorldQueries2D(PhysicsWorld2D& owner) noexcept : world(owner) {}

    WorldQueries2D(const WorldQueries2D&) = delete;
    WorldQueries2D& operator=(const WorldQueries2D&) = delete;

    // Returns the hit that the collection keeps, and fills `hits` with every hit for `Collect::All`.
    [[nodiscard]] std::optional<RaycastHit2D> castRay(const math::Ray2D& ray, Collect collect, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits);
    [[nodiscard]] std::optional<RaycastHit2D> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits);

    void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter);
    void queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter);
    void queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter);
    void queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter);
    void pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter);
    void raycastBatch(RayBatch2D& batch, const PhysicsQueryFilter2D& filter);
    void raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const PhysicsQueryFilter2D& filter, std::function<void()> completion, core::Lifetime owner);

  private:
    // The hits that one cast gathers, as the simulation finds them and as the cast returns them.
    struct Level {
        std::vector<Simulation2D::Hit> found;
        std::vector<RaycastHit2D> hits;
    };

    // Takes the storage of one more cast for the time of a cast, since an `accept` function may start a cast of its own while the hits of the cast around it wait.
    class Depth final {
      public:
        explicit Depth(WorldQueries2D& owner);
        ~Depth();

        Depth(const Depth&) = delete;
        Depth& operator=(const Depth&) = delete;

        [[nodiscard]] Level& getLevel() noexcept {
            return level;
        }

      private:
        WorldQueries2D& queries;
        Level& level;
    };

    // A ray without end reaches this far, in meters, past every point of the space that a world holds.
    static constexpr float kMaxReachMeters = 4.0e5F;

    // The rays of a batch run in chunks of at least this many rays for each worker.
    static constexpr std::size_t kBatchChunk = 64;

    [[nodiscard]] static bool isBefore(const RaycastHit2D& lhs, const RaycastHit2D& rhs) noexcept;
    [[nodiscard]] static Simulation2D::Collect toCollect(Collect collect) noexcept;

    // Checks the bodies to ignore and returns the filter of the simulation with their ids, which the call reuses.
    [[nodiscard]] Simulation2D::QueryFilter resolveFilter(const PhysicsQueryFilter2D& filter);

    // The ray as far as it reaches within the space that a world holds, or nothing for a ray that reaches nowhere.
    [[nodiscard]] std::optional<math::Ray2D> reachOf(const math::Ray2D& ray) const noexcept;

    // Turns a hit of the simulation into a hit of a cast that runs over `length`, whose fraction is 0 for a cast without end.
    [[nodiscard]] RaycastHit2D toHit(const Simulation2D::Hit& hit, float length) const noexcept;

    // Picks the hit of a cast that gathered every hit, after sorting them from its start, and fills `hits` with the ones that `accept` takes for `Collect::All`.
    [[nodiscard]] static std::optional<RaycastHit2D> finish(std::vector<RaycastHit2D>& candidates, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits);

    void toBodies(std::vector<Body2D>& bodies) const;
    void prepareBatch(const RayBatch2D& batch, const PhysicsQueryFilter2D& filter) const;
    void castBatchRays(RayBatch2D& batch, std::size_t begin, std::size_t end, const Simulation2D::QueryFilter& filter) const;

    PhysicsWorld2D& world;
    std::vector<Simulation2D::BodyId> ignored;
    std::vector<Simulation2D::BodyId> found;
    // A deque keeps the storage of the casts around a nested cast in place while it grows.
    std::deque<Level> levels;
    std::size_t depth = 0;
};

} // namespace haylen::physics2d
