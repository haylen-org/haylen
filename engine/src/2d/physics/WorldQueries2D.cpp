#include "2d/physics/WorldQueries2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "2d/physics/QueryJobs2D.hpp"
#include "2d/physics/QueryValidator2D.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::physics2d {

WorldQueries2D::Depth::Depth(WorldQueries2D& owner) : queries(owner), level(owner.depth < owner.levels.size() ? owner.levels[owner.depth] : owner.levels.emplace_back()) {
    ++queries.depth;
    level.found.clear();
    level.hits.clear();
}

WorldQueries2D::Depth::~Depth() {
    --queries.depth;
}

// Hits at the same distance keep the order of their bodies and of the children of each body, so the order never depends on how the simulation keeps its parts.
bool WorldQueries2D::isBefore(const RaycastHit2D& lhs, const RaycastHit2D& rhs) noexcept {
    if (lhs.hit.distance != rhs.hit.distance) {
        return lhs.hit.distance < rhs.hit.distance;
    }

    if (lhs.body.getId() != rhs.body.getId()) {
        return lhs.body.getId() < rhs.body.getId();
    }

    return lhs.shape.value_or(0) < rhs.shape.value_or(0);
}

Simulation2D::Collect WorldQueries2D::toCollect(Collect collect) noexcept {
    return collect == Collect::Any ? Simulation2D::Collect::Any : Simulation2D::Collect::Closest;
}

Simulation2D::QueryFilter WorldQueries2D::resolveFilter(const PhysicsQueryFilter2D& filter) {
    ignored.clear();
    for (const Body2D& body : filter.ignore) {
        if (body.getWorld() != &world || !body.isValid()) {
            throw std::invalid_argument("The bodies that a 2D physics query ignores must be live bodies of its world.");
        }

        ignored.push_back(body.getId());
    }

    return {.mask = filter.mask, .sensors = filter.sensors, .ignored = ignored};
}

std::optional<math::Ray2D> WorldQueries2D::reachOf(const math::Ray2D& ray) const noexcept {
    const float reach = std::min(ray.length, kMaxReachMeters * world.getPixelsPerMeter());
    if (!(reach > 0.0F)) {
        return std::nullopt;
    }

    return math::Ray2D{.origin = ray.origin, .direction = ray.direction, .length = reach};
}

RaycastHit2D WorldQueries2D::toHit(const Simulation2D::Hit& hit, float length) const noexcept {
    const float share = length > 0.0F && std::isfinite(length) ? hit.distance / length : 0.0F;
    const math::RayHit2D reached{.point = hit.point, .normal = hit.normal, .distance = hit.distance, .fraction = share};
    return {.hit = reached, .body = Body2D(&world, hit.body), .shape = hit.shape};
}

// The `accept` function runs once the simulation finished, in order from the start of the cast, so it may run any code.
std::optional<RaycastHit2D> WorldQueries2D::finish(std::vector<RaycastHit2D>& candidates, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    std::ranges::sort(candidates, &isBefore);
    if (hits != nullptr) {
        hits->clear();
    }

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

std::optional<RaycastHit2D> WorldQueries2D::castRay(const math::Ray2D& ray, Collect collect, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    const Simulation2D& simulation = world.getSimulation();
    QueryValidator2D::checkRay(ray, world.getPixelsPerMeter());
    const Simulation2D::QueryFilter resolved = resolveFilter(filter);
    const std::optional<math::Ray2D> reached = reachOf(ray);
    if (!reached) {
        if (hits != nullptr) {
            hits->clear();
        }

        return std::nullopt;
    }

    if (collect != Collect::All && !filter.accept) {
        const std::optional<Simulation2D::Hit> hit = simulation.castRay(*reached, toCollect(collect), resolved);
        return hit ? std::optional<RaycastHit2D>(toHit(*hit, ray.length)) : std::nullopt;
    }

    Depth scope(*this);
    Level& level = scope.getLevel();
    simulation.castRayAll(*reached, resolved, level.found);
    for (const Simulation2D::Hit& hit : level.found) {
        level.hits.push_back(toHit(hit, ray.length));
    }

    return finish(level.hits, filter, hits);
}

std::optional<RaycastHit2D> WorldQueries2D::castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const PhysicsQueryFilter2D& filter, std::vector<RaycastHit2D>* hits) {
    const Simulation2D& simulation = world.getSimulation();
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkTransform(start, scale);
    QueryValidator2D::checkMotion(motion, scale);
    const Simulation2D::QueryFilter resolved = resolveFilter(filter);
    if (hits != nullptr) {
        hits->clear();
    }

    const float length = motion.getLength();
    if (length <= 0.0F) {
        return std::nullopt;
    }

    if (collect != Collect::All && !filter.accept) {
        const std::optional<Simulation2D::Hit> hit = simulation.castShape(shape, start, motion, toCollect(collect), resolved);
        return hit ? std::optional<RaycastHit2D>(toHit(*hit, length)) : std::nullopt;
    }

    Depth scope(*this);
    Level& level = scope.getLevel();
    simulation.castShapeAll(shape, start, motion, resolved, level.found);
    for (const Simulation2D::Hit& hit : level.found) {
        level.hits.push_back(toHit(hit, length));
    }

    // A shape of several parts may hit one part of a body more than once, so each part keeps its closest hit.
    std::ranges::sort(level.hits, &isBefore);
    const auto repeated = std::ranges::unique(level.hits, [](const RaycastHit2D& lhs, const RaycastHit2D& rhs) { return lhs.body == rhs.body && lhs.shape == rhs.shape; });
    level.hits.erase(repeated.begin(), repeated.end());
    return finish(level.hits, filter, hits);
}

void WorldQueries2D::toBodies(std::vector<Body2D>& bodies) const {
    bodies.clear();
    for (const Simulation2D::BodyId id : found) {
        bodies.emplace_back(&world, id);
    }
}

void WorldQueries2D::overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    const Simulation2D& simulation = world.getSimulation();
    QueryValidator2D::checkTransform(transform, world.getPixelsPerMeter());
    simulation.overlapShape(shape, transform, resolveFilter(filter), found);
    toBodies(bodies);
}

void WorldQueries2D::queryPoint(math::Vec2 point, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    const Simulation2D& simulation = world.getSimulation();
    QueryValidator2D::checkPoint("point", point, world.getPixelsPerMeter());
    simulation.queryPoint(point, resolveFilter(filter), found);
    toBodies(bodies);
}

void WorldQueries2D::queryCircle(const math::Circle2D& circle, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    const Simulation2D& simulation = world.getSimulation();
    QueryValidator2D::checkCircle(circle, world.getPixelsPerMeter());
    simulation.queryCircle(circle, resolveFilter(filter), found);
    toBodies(bodies);
}

void WorldQueries2D::queryRect(const math::Rect2D& rect, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    const Simulation2D& simulation = world.getSimulation();
    QueryValidator2D::checkRect(rect, world.getPixelsPerMeter());
    simulation.queryRect(rect, resolveFilter(filter), found);
    toBodies(bodies);
}

void WorldQueries2D::pick(math::Vec2 point, float radius, std::vector<Body2D>& bodies, const PhysicsQueryFilter2D& filter) {
    const Simulation2D& simulation = world.getSimulation();
    const float scale = world.getPixelsPerMeter();
    QueryValidator2D::checkPoint("point", point, scale);
    QueryValidator2D::checkRadius(radius, scale);
    simulation.pick(point, radius, resolveFilter(filter), found);
    toBodies(bodies);
}

void WorldQueries2D::prepareBatch(const RayBatch2D& batch, const PhysicsQueryFilter2D& filter) const {
    if (filter.accept) {
        throw std::invalid_argument("A ray batch of a 2D world takes no \"accept\" function, since its rays run on the threads of the job system.");
    }

    batch.requireIdle();
    const float scale = world.getPixelsPerMeter();
    for (const math::Ray2D& ray : batch.rays) {
        QueryValidator2D::checkRay(ray, scale);
    }
}

// The rays run on the workers while nothing changes the world, which keeps its simulation for as long as they run.
void WorldQueries2D::castBatchRays(RayBatch2D& batch, std::size_t begin, std::size_t end, const Simulation2D::QueryFilter& filter) const {
    const Simulation2D& simulation = *world.simulation;
    for (std::size_t index = begin; index < end; ++index) {
        const math::Ray2D& ray = batch.rays[index];
        std::optional<RaycastHit2D>& result = batch.hits[index];
        result.reset();
        const std::optional<math::Ray2D> reached = reachOf(ray);
        if (!reached) {
            continue;
        }

        const std::optional<Simulation2D::Hit> hit = simulation.castRay(*reached, Simulation2D::Collect::Closest, filter);
        if (hit) {
            result = toHit(*hit, ray.length);
        }
    }
}

void WorldQueries2D::raycastBatch(RayBatch2D& batch, const PhysicsQueryFilter2D& filter) {
    prepareBatch(batch, filter);
    const Simulation2D::QueryFilter resolved = resolveFilter(filter);
    core::JobSystem* jobs = world.getJobs();
    if (jobs == nullptr || batch.size() <= kBatchChunk) {
        castBatchRays(batch, 0, batch.size(), resolved);
        return;
    }

    // clang-format off
    jobs->parallelFor(0, batch.size(), kBatchChunk, [this, &batch, &resolved](std::size_t begin, std::size_t end) {
        castBatchRays(batch, begin, end, resolved);
    });
    // clang-format on
}

// The batch keeps its own copy of the bodies it ignores, since the filter of the call ends before the batch.
void WorldQueries2D::raycastBatchAsync(const std::shared_ptr<RayBatch2D>& batch, const PhysicsQueryFilter2D& filter, std::function<void()> completion, core::Lifetime owner) {
    core::JobSystem* jobs = world.getJobs();
    if (jobs == nullptr) {
        throw std::logic_error("A 2D physics world casts a ray batch in the background only with the job system of the engine.");
    }

    prepareBatch(*batch, filter);
    const Simulation2D::QueryFilter resolved = resolveFilter(filter);
    std::erase_if(world.pendingReads, [](const std::shared_ptr<QueryJobs2D>& reads) { return reads->isDone(); });
    auto ignoredIds = std::make_shared<const std::vector<Simulation2D::BodyId>>(resolved.ignored.begin(), resolved.ignored.end());
    batch->casting = true;

    // clang-format off
    std::function<void()> deliver = [batch, completion = std::move(completion), owner = std::move(owner)] {
        batch->casting = false;
        if (!owner.isEnded()) {
            completion();
        }
    };
    // clang-format on
    QueryJobs2D::End end = [system = jobs, deliver] { system->postToFrame(deliver); };
    if (batch->size() == 0) {
        end();
        return;
    }

    const Simulation2D::QueryFilter owned{.mask = resolved.mask, .sensors = resolved.sensors, .ignored = *ignoredIds};
    // clang-format off
    QueryJobs2D::Chunk chunk = [this, batch, ignoredIds, owned](std::size_t begin, std::size_t chunkEnd) {
        castBatchRays(*batch, begin, chunkEnd, owned);
    };
    // clang-format on
    auto reads = std::make_shared<QueryJobs2D>(batch->size(), kBatchChunk, std::move(chunk), std::move(end));
    world.pendingReads.push_back(reads);
    const std::size_t workers = std::min(jobs->getWorkerCount(), (batch->size() + kBatchChunk - 1) / kBatchChunk);
    for (std::size_t worker = 0; worker < workers; ++worker) {
        jobs->schedule([reads] { reads->run(); });
    }
}

} // namespace haylen::physics2d
