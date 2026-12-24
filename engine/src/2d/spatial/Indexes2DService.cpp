#include "2d/spatial/Indexes2DService.hpp"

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
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::spatial2d {

// The indexes whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle Indexes2DService::create(HaylenOwner owner, const Indexes2DClient::Options& options) {
    std::erase_if(indexes, [](const auto& entry) { return entry.second->owner.isEnded(); });
    auto made = std::make_shared<Index>(Index{.structure = make(options), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    const HaylenHandle handle = next++;
    indexes.emplace(handle, std::move(made));
    return handle;
}

void Indexes2DService::release(HaylenHandle index) {
    static_cast<void>(find(index));
    indexes.erase(index);
}

void Indexes2DService::set(HaylenHandle index, std::uint64_t id, math::Rect2D bounds) {
    const std::shared_ptr<Index> found = find(index);
    if (std::holds_alternative<KdTree2D>(found->structure)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A k-d tree holds circles, so its entries come with \"setCircle\".");
    }

    try {
        // clang-format off
        std::visit([id, bounds](auto& structure) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(structure)>, KdTree2D>) {
                structure.set(id, bounds);
            }
        }, found->structure);
        // clang-format on
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Indexes2DService::setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds) {
    const std::shared_ptr<Index> found = find(index);
    if (std::holds_alternative<KdTree2D>(found->structure)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A k-d tree holds circles, so its entries come with \"setCircle\".");
    }

    found->rects.clear();
    for (const HaylenRect& rect : bounds) {
        found->rects.push_back(core::ContractValues::fromC(rect));
    }

    try {
        // clang-format off
        std::visit([ids, &rects = found->rects](auto& structure) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(structure)>, KdTree2D>) {
                structure.setAll(ids, rects);
            }
        }, found->structure);
        // clang-format on
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Indexes2DService::setCircle(HaylenHandle index, std::uint64_t id, math::Vec2 center, float radius) {
    auto* tree = std::get_if<KdTree2D>(&find(index)->structure);
    if (tree == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Only a k-d tree holds circles, so the entries of every other index come with \"set\".");
    }

    try {
        tree->set(id, center, radius);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

bool Indexes2DService::removeEntry(HaylenHandle index, std::uint64_t id) {
    return std::visit([id](auto& structure) { return structure.remove(id); }, find(index)->structure);
}

void Indexes2DService::clear(HaylenHandle index) {
    std::visit([](auto& structure) { structure.clear(); }, find(index)->structure);
}

void Indexes2DService::build(HaylenHandle index) {
    auto* tree = std::get_if<KdTree2D>(&find(index)->structure);
    if (tree != nullptr) {
        tree->build();
    }
}

std::uint64_t Indexes2DService::getCount(HaylenHandle index) {
    return std::visit([](const auto& structure) { return static_cast<std::uint64_t>(structure.size()); }, find(index)->structure);
}

void Indexes2DService::query(HaylenHandle index, math::Rect2D area, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    writeIds(*found, entries, [area, &found](const auto& structure) { structure.query(area, found->ids); });
}

void Indexes2DService::queryCircle(HaylenHandle index, math::Vec2 center, float radius, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    const math::Circle2D circle{center, radius};
    writeIds(*found, entries, [&circle, &found](const auto& structure) { structure.queryCircle(circle, found->ids); });
}

void Indexes2DService::queryPoint(HaylenHandle index, math::Vec2 point, HaylenSink entries) {
    const std::shared_ptr<Index> found = find(index);
    writeIds(*found, entries, [point, &found](const auto& structure) { structure.queryPoint(point, found->ids); });
}

void Indexes2DService::raycast(HaylenHandle index, math::Vec2 from, math::Vec2 to, std::uint32_t limit, HaylenSink hits) {
    const std::shared_ptr<Index> found = find(index);
    const math::Ray2D ray = math::Ray2D::between(from, to);
    try {
        std::visit([&ray, limit, &found](const auto& structure) { structure.raycast(ray, limit, found->hits); }, found->structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found->hits, [hits](const SpatialRayHit2D& hit) {
        const HaylenSpatial2DIndexes2DHit item = Indexes2DClient::Hit::toC({.id = hit.id, .point = hit.hit.point, .normal = hit.hit.normal, .distance = hit.hit.distance, .next = nullptr});
        hits.write(hits.user, &item);
    });
    // clang-format on
}

void Indexes2DService::nearest(HaylenHandle index, math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) {
    const std::shared_ptr<Index> found = find(index);
    try {
        std::visit([point, count, maxDistance, &found](const auto& structure) { structure.nearest(point, count, maxDistance, found->neighbors); }, found->structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found->neighbors, [neighbors](const spatial::Neighbor& neighbor) {
        const HaylenSpatial2DIndexes2DNeighbor item = Indexes2DClient::Neighbor::toC({.id = neighbor.id, .distance = neighbor.distance, .next = nullptr});
        neighbors.write(neighbors.user, &item);
    });
    // clang-format on
}

std::variant<AabbTree2D, HashGrid2D, KdTree2D, QuadTree2D> Indexes2DService::make(const Indexes2DClient::Options& options) {
    try {
        switch (options.structure) {
        case Indexes2DClient::Structure::AabbTree:
            return AabbTree2D(options.margin);
        case Indexes2DClient::Structure::HashGrid:
            return HashGrid2D(options.cellSize);
        case Indexes2DClient::Structure::KdTree:
            return KdTree2D();
        case Indexes2DClient::Structure::QuadTree:
            return QuadTree2D(options.bounds, {.maxEntries = options.maxEntries, .maxDepth = static_cast<int>(options.maxDepth)});
        }
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The structure {} of a spatial index is none that the engine has.", static_cast<std::uint32_t>(options.structure)));
}

std::shared_ptr<Indexes2DService::Index> Indexes2DService::find(HaylenHandle index) {
    const auto found = indexes.find(index);
    if (found == indexes.end() || found->second->owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The spatial index {} was released or its owner ended.", index));
    }

    return found->second;
}

template <typename Query> void Indexes2DService::writeIds(Index& found, HaylenSink entries, const Query& query) {
    try {
        std::visit(query, found.structure);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // clang-format off
    core::SinkList::write(found.ids, [entries](std::uint64_t id) {
        const HaylenSpatial2DIndexes2DEntry item = Indexes2DClient::Entry::toC({.id = id, .next = nullptr});
        entries.write(entries.user, &item);
    });
    // clang-format on
}

} // namespace haylen::spatial2d
