#include "haylen/3d/spatial/Bvh3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial3d {

void Bvh3D::set(std::uint64_t id, const math::Box3D& bounds) {
    Geometry::requireValid(bounds);
    const auto existing = positions.find(id);
    if (existing != positions.end()) {
        entries[existing->second].bounds = bounds;
        state = state == State::Built ? State::Moved : state;
        return;
    }

    if (entries.size() == std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A BVH holds at most 4294967295 entries.");
    }

    positions.emplace(id, static_cast<std::uint32_t>(entries.size()));
    entries.push_back({.id = id, .bounds = bounds});
    state = State::Changed;
}

void Bvh3D::setAll(std::span<const std::uint64_t> ids, std::span<const math::Box3D> bounds) {
    spatial::SpatialHelper::requireBatch(ids.size(), bounds.size());
    for (const math::Box3D& box : bounds) {
        Geometry::requireValid(box);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], bounds[index]);
    }
}

bool Bvh3D::remove(std::uint64_t id) {
    const auto existing = positions.find(id);
    if (existing == positions.end()) {
        return false;
    }

    const std::uint32_t position = existing->second;
    positions.erase(existing);
    if (position + 1 != entries.size()) {
        entries[position] = entries.back();
        positions[entries[position].id] = position;
    }

    entries.pop_back();
    state = State::Changed;
    return true;
}

void Bvh3D::clear() noexcept {
    entries.clear();
    positions.clear();
    tree.clear();
    state = State::Built;
}

void Bvh3D::build() {
    std::vector<math::Box3D> boxes;
    boxes.reserve(entries.size());
    for (const Entry& entry : entries) {
        boxes.push_back(entry.bounds);
    }

    std::vector<std::uint32_t> order;
    tree.build(boxes, order);

    // The entries take the order of the leaves, so every leaf reads a run of them.
    std::vector<Entry> ordered;
    ordered.reserve(entries.size());
    for (const std::uint32_t position : order) {
        ordered.push_back(entries[position]);
    }

    entries = std::move(ordered);
    for (std::uint32_t position = 0; position < entries.size(); ++position) {
        positions[entries[position].id] = position;
    }

    state = State::Built;
}

void Bvh3D::refit() {
    if (state == State::Changed) {
        throw std::logic_error("Entries came or went since the last build of the BVH, so it needs \"build\" instead of \"refit\".");
    }

    // clang-format off
    tree.refit([this](std::uint32_t first, std::uint32_t count) {
        math::Box3D box = entries[first].bounds;
        for (std::uint32_t entry = first + 1; entry < first + count; ++entry) {
            box = box.merged(entries[entry].bounds);
        }

        return box;
    });
    // clang-format on
    state = State::Built;
}

void Bvh3D::requireBuilt() const {
    if (state != State::Built) {
        throw std::logic_error("The BVH changed since its last build. Call \"build\", or \"refit\" when its entries only moved, before a query.");
    }
}

bool Bvh3D::contains(std::uint64_t id) const {
    return positions.contains(id);
}

std::optional<math::Box3D> Bvh3D::getBounds(std::uint64_t id) const {
    const auto existing = positions.find(id);
    if (existing == positions.end()) {
        return std::nullopt;
    }

    return entries[existing->second].bounds;
}

template <typename Accepts> void Bvh3D::keep(std::uint32_t first, std::uint32_t count, const Accepts& accepts, std::vector<std::uint64_t>& ids) const {
    for (std::uint32_t entry = first; entry < first + count; ++entry) {
        if (accepts(entries[entry].bounds)) {
            ids.push_back(entries[entry].id);
        }
    }
}

void Bvh3D::query(const math::Box3D& area, std::vector<std::uint64_t>& ids) const {
    requireBuilt();
    Geometry::requireValid(area);
    ids.clear();
    const auto overlaps = [&area](const math::Box3D& box) { return box.intersects(area); };
    tree.visit(overlaps, [&](std::uint32_t first, std::uint32_t count) { keep(first, count, overlaps, ids); });
    std::ranges::sort(ids);
}

void Bvh3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    requireBuilt();
    Geometry::requireBall(sphere);
    ids.clear();
    const auto touches = [&sphere](const math::Box3D& box) { return spatial::SpatialHelper::touches(box, sphere); };
    tree.visit(touches, [&](std::uint32_t first, std::uint32_t count) { keep(first, count, touches, ids); });
    std::ranges::sort(ids);
}

void Bvh3D::queryPoint(math::Vec3 point, std::vector<std::uint64_t>& ids) const {
    spatial::SpatialHelper::requirePoint(point);
    query({point, point}, ids);
}

// A node whose box lies wholly inside the frustum holds only entries inside it, and they lie next to each other, so they join without a test.
void Bvh3D::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    requireBuilt();
    ids.clear();
    const auto all = [](const math::Box3D&) { return true; };
    const auto visible = [&frustum](const math::Box3D& box) { return frustum.classify(box) != math::Frustum3D::Containment::Outside; };
    tree.visitFrustum(frustum, [&](std::uint32_t first, std::uint32_t count) { keep(first, count, all, ids); }, [&](std::uint32_t first, std::uint32_t count) { keep(first, count, visible, ids); });
    std::ranges::sort(ids);
}

void Bvh3D::raycast(const math::Ray3D& ray, std::size_t limit, std::vector<SpatialRayHit3D>& hits) const {
    requireBuilt();
    hits.clear();
    const auto settled = [&](float distance) { return spatial::SpatialHelper::isSettled(hits, limit, distance); };
    // clang-format off
    tree.visitRay(ray, settled, [&](std::uint32_t first, std::uint32_t count) {
        for (std::uint32_t entry = first; entry < first + count; ++entry) {
            spatial::SpatialHelper::addHit<Geometry>(hits, entries[entry].id, ray, entries[entry].bounds);
        }
    });
    // clang-format on
    spatial::SpatialHelper::finishHits(hits, limit);
}

void Bvh3D::nearest(math::Vec3 point, std::size_t count, float maxDistance, std::vector<spatial::Neighbor>& neighbors) const {
    requireBuilt();
    spatial::SpatialHelper::requirePoint(point);
    spatial::SpatialHelper::requireRadius(maxDistance);
    neighbors.clear();
    if (count == 0) {
        return;
    }

    const auto beyond = [&](float distance) { return spatial::SpatialHelper::isBeyond(neighbors, count, distance, maxDistance); };
    // clang-format off
    tree.visitNearest(point, beyond, [&](std::uint32_t first, std::uint32_t leafCount) {
        for (std::uint32_t entry = first; entry < first + leafCount; ++entry) {
            const float distance = std::sqrt(spatial::SpatialHelper::distanceSquared(entries[entry].bounds, point));
            if (distance <= maxDistance) {
                spatial::SpatialHelper::keepNearest(neighbors, {.id = entries[entry].id, .distance = distance}, count);
            }
        }
    });
    // clang-format on
    spatial::SpatialHelper::finishNearest(neighbors);
}

} // namespace haylen::spatial3d
