#include "haylen/2d/spatial/OverlapWorld2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::spatial2d {

OverlapWorld2D::OverlapWorld2D(Options value) : options(std::move(value)) {
    if (options.kinds.size() > kMaxKinds) {
        throw std::invalid_argument("An overlap world has at most " + std::to_string(kMaxKinds) + " kinds of boxes.");
    }

    if (!std::isfinite(options.cellSize) || options.cellSize < 0.0F) {
        throw std::invalid_argument("The cell size of an overlap world must be 0 or positive.");
    }

    if (options.cellSize > 0.0F) {
        grid.emplace(options.cellSize);
    }
}

std::uint32_t OverlapWorld2D::defineSet(std::span<const Box> boxes) {
    Set set;
    for (const Box& box : boxes) {
        if (!(box.rect.width > 0.0F && box.rect.height > 0.0F)) {
            throw std::invalid_argument("A box needs a positive width and height.");
        }

        if (!(std::isfinite(box.rect.x) && std::isfinite(box.rect.y) && std::isfinite(box.rect.width) && std::isfinite(box.rect.height) && std::isfinite(box.depth))) {
            throw std::invalid_argument("A box needs a finite position, size and depth.");
        }

        if (box.kind >= std::max<std::size_t>(options.kinds.size(), 1)) {
            throw std::invalid_argument("A box names a kind that the overlap world does not have.");
        }

        set.bounds = set.boxes.empty() ? box.rect : set.bounds.merged(box.rect);
        set.boxes.push_back(box);
    }

    sets.push_back(std::move(set));
    return static_cast<std::uint32_t>(sets.size());
}

std::uint32_t OverlapWorld2D::add() {
    std::uint32_t id = 0;
    if (freeIds.empty()) {
        entities.emplace_back();
        ranks.push_back(0);
        id = static_cast<std::uint32_t>(entities.size());
    } else {
        id = freeIds.back();
        freeIds.pop_back();
    }

    entities[id - 1] = Entity{.alive = true};
    ranks[id - 1] = static_cast<std::uint32_t>(order.size());
    order.push_back(id);
    return id;
}

OverlapWorld2D::Entity& OverlapWorld2D::find(std::uint32_t entity) {
    if (entity == 0 || entity > entities.size() || !entities[entity - 1].alive) {
        throw std::out_of_range("The overlap world has no entity " + std::to_string(entity) + ".");
    }

    return entities[entity - 1];
}

// A mirrored entity places the box `x, y, width, height` at `-x - width, y`, which flips it around the origin of the entity.
math::Rect2D OverlapWorld2D::placeBox(const Entity& entity, const math::Rect2D& rect) const noexcept {
    const float x = entity.mirrored ? -rect.x - rect.width : rect.x;
    return {entity.position.x + x, entity.position.y + rect.y, rect.width, rect.height};
}

void OverlapWorld2D::place(std::uint32_t entity, math::Vec2 position, float depth, bool mirrored, std::uint32_t set) {
    if (set > sets.size()) {
        throw std::out_of_range("The overlap world has no box set " + std::to_string(set) + ".");
    }

    if (!(std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(depth))) {
        throw std::invalid_argument("An overlap world places an entity at a finite position and depth.");
    }

    // The grid refuses bounds that it cannot hold, so the entity changes only after the grid took them.
    Entity& current = find(entity);
    const Entity placed{.alive = true, .position = position, .depth = depth, .mirrored = mirrored, .set = set};
    if (grid && set != 0) {
        grid->set(entity, placeBox(placed, sets[set - 1].bounds));
    } else if (grid) {
        grid->remove(entity);
    }

    current = placed;
}

void OverlapWorld2D::remove(std::uint32_t entity) {
    find(entity) = {};

    if (grid) {
        grid->remove(entity);
    }

    order.erase(order.begin() + static_cast<std::ptrdiff_t>(ranks[entity - 1]));
    for (std::size_t rank = ranks[entity - 1]; rank < order.size(); ++rank) {
        ranks[order[rank] - 1] = static_cast<std::uint32_t>(rank);
    }

    std::erase_if(rests, [entity](const auto& rest) { return rest.first >> 32U == entity || (rest.first & 0xFFFFFFFFU) == entity; });
    freeIds.push_back(entity);
}

void OverlapWorld2D::clear() noexcept {
    entities.clear();
    order.clear();
    freeIds.clear();
    ranks.clear();
    rests.clear();

    if (grid) {
        grid->clear();
    }
}

std::uint64_t OverlapWorld2D::pairKey(std::uint32_t source, std::uint32_t target) noexcept {
    return (static_cast<std::uint64_t>(source) << 32U) | target;
}

void OverlapWorld2D::rest(std::uint32_t source, std::uint32_t target, std::uint32_t ticks) {
    static_cast<void>(find(source));
    static_cast<void>(find(target));

    if (ticks == 0) {
        rests.erase(pairKey(source, target));
        return;
    }

    rests[pairKey(source, target)] = ticks;
}

bool OverlapWorld2D::isResting(std::uint32_t source, std::uint32_t target) const noexcept {
    return rests.contains(pairKey(source, target));
}

void OverlapWorld2D::step() noexcept {
    std::erase_if(rests, [](auto& rest) { return --rest.second == 0; });
}

bool OverlapWorld2D::overlaps(const math::Rect2D& first, const math::Rect2D& second) const noexcept {
    if (options.touching) {
        return first.getLeft() <= second.getRight() && first.getRight() >= second.getLeft() && first.getTop() <= second.getBottom() && first.getBottom() >= second.getTop();
    }

    return first.intersects(second);
}

void OverlapWorld2D::collectPair(std::uint32_t source, std::uint32_t target, std::vector<Contact>& contacts) const {
    const Entity& from = entities[source - 1];
    const Entity& to = entities[target - 1];
    if (to.set == 0 || isResting(source, target)) {
        return;
    }

    const std::vector<Box>& fromBoxes = sets[from.set - 1].boxes;
    const std::vector<Box>& toBoxes = sets[to.set - 1].boxes;
    const float distance = std::fabs(from.depth - to.depth);
    for (std::size_t first = 0; first < fromBoxes.size(); ++first) {
        const Box& hitting = fromBoxes[first];
        if (hitting.mask == 0) {
            continue;
        }

        const math::Rect2D hitRect = placeBox(from, hitting.rect);
        for (std::size_t second = 0; second < toBoxes.size(); ++second) {
            const Box& hit = toBoxes[second];
            if ((hitting.mask & hit.layers) == 0 || distance > hitting.depth + hit.depth) {
                continue;
            }

            const math::Rect2D hitBy = placeBox(to, hit.rect);
            if (!overlaps(hitRect, hitBy)) {
                continue;
            }

            const math::Vec2 minimum = math::Vec2::max(hitRect.getMin(), hitBy.getMin());
            const math::Vec2 maximum = math::Vec2::min(hitRect.getMax(), hitBy.getMax());
            contacts.push_back({.source = source, .sourceBox = static_cast<std::uint32_t>(first + 1), .target = target, .targetBox = static_cast<std::uint32_t>(second + 1), .overlap = math::Rect2D::fromMinMax(minimum, maximum)});
        }
    }
}

void OverlapWorld2D::readContacts(std::vector<Contact>& contacts) const {
    contacts.clear();
    for (const std::uint32_t source : order) {
        const Entity& from = entities[source - 1];
        if (from.set == 0) {
            continue;
        }

        if (!grid) {
            for (const std::uint32_t target : order) {
                if (target != source) {
                    collectPair(source, target, contacts);
                }
            }

            continue;
        }

        // Candidates of the hash grid come in the order the entities were added, the same order the test of every pair uses.
        candidates.clear();
        const math::Rect2D bounds = placeBox(from, sets[from.set - 1].bounds);
        grid->query(options.touching ? bounds.expanded(1.0e-3F) : bounds, candidates);
        std::ranges::sort(candidates, [this](std::uint64_t first, std::uint64_t second) { return ranks[static_cast<std::size_t>(first - 1)] < ranks[static_cast<std::size_t>(second - 1)]; });
        candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
        for (const std::uint64_t target : candidates) {
            if (target != source) {
                collectPair(source, static_cast<std::uint32_t>(target), contacts);
            }
        }
    }
}

// The outline lies inside the rectangle, and a box too thin to hold two lines fills as one line along its middle.
void OverlapWorld2D::drawOutline(const debug::DebugDrawClient& target, const math::Rect2D& rect, math::Color color) {
    const math::Vec2 center = rect.getCenter();
    if (kDebugThickness * 2.0F >= std::min(rect.width, rect.height)) {
        const bool wide = rect.width >= rect.height;
        const math::Vec3 start = wide ? math::Vec3{rect.getLeft(), center.y, 0.0F} : math::Vec3{center.x, rect.getTop(), 0.0F};
        const math::Vec3 end = wide ? math::Vec3{rect.getRight(), center.y, 0.0F} : math::Vec3{center.x, rect.getBottom(), 0.0F};
        target.drawLine(start, end, wide ? rect.height : rect.width, color);
        return;
    }

    const float inset = kDebugThickness * 0.5F;
    const float left = rect.getLeft() + inset;
    const float top = rect.getTop() + inset;
    const float right = rect.getRight() - inset;
    const float bottom = rect.getBottom() - inset;
    const std::array<HaylenVec3, 4> corners{HaylenVec3{left, top, 0.0F}, HaylenVec3{right, top, 0.0F}, HaylenVec3{right, bottom, 0.0F}, HaylenVec3{left, bottom, 0.0F}};
    target.drawOutline(corners, kDebugThickness, color);
}

void OverlapWorld2D::debugDraw(const debug::DebugDrawClient& target) const {
    for (const std::uint32_t id : order) {
        const Entity& entity = entities[id - 1];
        if (entity.set == 0) {
            continue;
        }

        for (const Box& box : sets[entity.set - 1].boxes) {
            const float turns = static_cast<float>(box.kind) * 0.61803398875F;
            drawOutline(target, placeBox(entity, box.rect), math::Color::fromHsv((turns - std::floor(turns)) * math::Math::kTau, 0.75F, 1.0F));
        }
    }
}

} // namespace haylen::spatial2d
