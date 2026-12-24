#include "3d/spatial/Indexes3DService.hpp"

#include <format>
#include <stdexcept>
#include <type_traits>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/SinkList.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::spatial3d {

// The indexes whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle Indexes3DService::create(HaylenOwner owner, const Indexes3DClient::Options& options) {
    std::erase_if(indexes, [](const auto& entry) { return entry.second->owner.isEnded(); });
    auto made = std::make_shared<Index>(Index{.structure = make(options), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    const HaylenHandle handle = next++;
    indexes.emplace(handle, std::move(made));
    return handle;
}

void Indexes3DService::release(HaylenHandle index) {
    static_cast<void>(find(index));
    indexes.erase(index);
}

void Indexes3DService::set(HaylenHandle index, std::uint64_t id, math::Box3D bounds) {
    const std::shared_ptr<Index> found = find(index);
    if (std::holds_alternative<KdTree3D>(found->structure)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A k-d tree holds spheres, so its entries come with \"setSphere\".");
    }

    try {
        // clang-format off
        std::visit([id, bounds](auto& structure) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(structure)>, KdTree3D>) {
                structure.set(id, bounds);
            }
        }, found->structure);
        // clang-format on
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Indexes3DService::setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds) {
    const std::shared_ptr<Index> found = find(index);
    if (std::holds_alternative<KdTree3D>(found->structure)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A k-d tree holds spheres, so its entries come with \"setSphere\".");
    }

    found->boxes.clear();
    for (const HaylenBox3D& box : bounds) {
        found->boxes.push_back(core::ContractValues::fromC(box));
    }

    try {
        // clang-format off
        std::visit([ids, &boxes = found->boxes](auto& structure) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(structure)>, KdTree3D>) {
                structure.setAll(ids, boxes);
            }
        }, found->structure);
        // clang-format on
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Indexes3DService::setSphere(HaylenHandle index, std::uint64_t id, math::Vec3 center, float radius) {
    auto* tree = std::get_if<KdTree3D>(&find(index)->structure);
    if (tree == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Only a k-d tree holds spheres, so the entries of every other index come with \"set\".");
    }

    try {
        tree->set(id, center, radius);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

bool Indexes3DService::removeEntry(HaylenHandle index, std::uint64_t id) {
    return std::visit([id](auto& structure) { return structure.remove(id); }, find(index)->structure);
}

void Indexes3DService::clear(HaylenHandle index) {
    std::visit([](auto& structure) { structure.clear(); }, find(index)->structure);
}

void Indexes3DService::build(HaylenHandle index) {
    auto* tree = std::get_if<KdTree3D>(&find(index)->structure);
    if (tree != nullptr) {
        tree->build();
    }
}

std::uint64_t Indexes3DService::getCount(HaylenHandle index) {
    return std::visit([](const auto& structure) { return static_cast<std::uint64_t>(structure.size()); }, find(index)->structure);
}

void Indexes3DService::query(HaylenHandle index, math::Box3D area, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    writeIds(*found, entries, [&area, &found](const auto& structure) { structure.query(area, found->ids); });
}

void Indexes3DService::querySphere(HaylenHandle index, math::Vec3 center, float radius, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    const math::Sphere3D sphere{center, radius};
    writeIds(*found, entries, [&sphere, &found](const auto& structure) { structure.querySphere(sphere, found->ids); });
}

void Indexes3DService::queryPoint(HaylenHandle index, math::Vec3 point, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    writeIds(*found, entries, [point, &found](const auto& structure) { structure.queryPoint(point, found->ids); });
}

void Indexes3DService::queryFrustum(HaylenHandle index, const math::Mat4& viewProjection, Indexes3DClient::DepthRange depthRange, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    const math::Mat4::DepthRange range = depthRange == Indexes3DClient::DepthRange::NegativeOneToOne ? math::Mat4::DepthRange::NegativeOneToOne : math::Mat4::DepthRange::ZeroToOne;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, range);
    writeIds(*found, entries, [&frustum, &found](const auto& structure) { structure.queryFrustum(frustum, found->ids); });
}

void Indexes3DService::raycast(HaylenHandle index, math::Vec3 from, math::Vec3 to, std::uint32_t limit, HaylenSink hits) {
    const std::shared_ptr<Index> found = find(index);
    const math::Ray3D ray = math::Ray3D::between(from, to);
    try {
        std::visit([&ray, limit, &found](const auto& structure) { structure.raycast(ray, limit, found->hits); }, found->structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found->hits, [hits](const SpatialRayHit3D& hit) {
        const HaylenSpatial3DIndexes3DHit item = Indexes3DClient::Hit::toC({.id = hit.id, .point = hit.hit.point, .normal = hit.hit.normal, .distance = hit.hit.distance, .next = nullptr});
        hits.write(hits.user, &item);
    });
    // clang-format on
}

void Indexes3DService::nearest(HaylenHandle index, math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) {
    const std::shared_ptr<Index> found = find(index);
    try {
        std::visit([point, count, maxDistance, &found](const auto& structure) { structure.nearest(point, count, maxDistance, found->neighbors); }, found->structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found->neighbors, [neighbors](const spatial::Neighbor& neighbor) {
        const HaylenSpatial3DIndexes3DNeighbor item = Indexes3DClient::Neighbor::toC({.id = neighbor.id, .distance = neighbor.distance, .next = nullptr});
        neighbors.write(neighbors.user, &item);
    });
    // clang-format on
}

std::variant<AabbTree3D, HashGrid3D, KdTree3D, Octree3D> Indexes3DService::make(const Indexes3DClient::Options& options) {
    try {
        switch (options.structure) {
        case Indexes3DClient::Structure::AabbTree:
            return AabbTree3D(options.margin);
        case Indexes3DClient::Structure::HashGrid:
            return HashGrid3D(options.cellSize);
        case Indexes3DClient::Structure::KdTree:
            return KdTree3D();
        case Indexes3DClient::Structure::Octree:
            return Octree3D(options.region, {.maxEntries = options.maxEntries, .maxDepth = static_cast<int>(options.maxDepth), .looseness = options.looseness});
        }
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The structure {} of a spatial index is none that the engine has.", static_cast<std::uint32_t>(options.structure)));
}

std::shared_ptr<Indexes3DService::Index> Indexes3DService::find(HaylenHandle index) {
    const auto found = indexes.find(index);
    if (found == indexes.end() || found->second->owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The spatial index {} was released or its owner ended.", index));
    }

    return found->second;
}

template <typename Query> void Indexes3DService::writeIds(Index& found, HaylenSink entries, const Query& query) {
    try {
        std::visit(query, found.structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found.ids, [entries](std::uint64_t id) {
        const HaylenSpatial3DIndexes3DEntry item = Indexes3DClient::Entry::toC({.id = id, .next = nullptr});
        entries.write(entries.user, &item);
    });
    // clang-format on
}

} // namespace haylen::spatial3d
