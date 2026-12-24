#include "haylen/3d/spatial/Octree3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial3d {

const Octree3D::Settings Octree3D::kDefaultSettings{};

Octree3D::Octree3D(const math::Box3D& region, const Settings& value) : settings(value) {
    Geometry::requireValid(region);
    const math::Vec3 size = region.getSize();
    const bool solid = size.x > 0.0F && size.y > 0.0F && size.z > 0.0F && size.isFinite();
    if (!solid || value.maxEntries == 0 || value.maxDepth < 0 || value.maxDepth > kMaxDepth || !(value.looseness >= 0.0F && value.looseness <= kMaxLooseness)) {
        throw std::invalid_argument("An octree needs a box with volume, room for an entry per node, a depth from 0 to 16 and a looseness from 0 to 4.");
    }

    const math::Vec3 grow = size * (0.5F * value.looseness);
    nodes.push_back({.cell = region, .reach = {region.min - grow, region.max + grow}});
}

std::size_t Octree3D::getNodeCount() const noexcept {
    return nodes.size() - freeBlocks.size() * kChildren;
}

std::int32_t Octree3D::childFor(std::int32_t node, const math::Box3D& bounds) const noexcept {
    const Node& current = at(node);
    if (current.firstChild < 0) {
        return -1;
    }

    const math::Vec3 middle = current.cell.getCenter();
    const math::Vec3 center = bounds.min * 0.5F + bounds.max * 0.5F;
    const std::int32_t octant = (center.x >= middle.x ? 1 : 0) | (center.y >= middle.y ? 2 : 0) | (center.z >= middle.z ? 4 : 0);
    const std::int32_t child = current.firstChild + octant;
    return at(child).reach.contains(bounds) ? child : -1;
}

void Octree3D::insert(std::uint64_t id, const math::Box3D& bounds) {
    std::int32_t node = 0;
    for (std::int32_t child = childFor(node, bounds); child >= 0; child = childFor(node, bounds)) {
        node = child;
    }

    place(node, {.bounds = bounds, .id = id});
    refit(node, kNothing, bounds);

    const Node& target = at(node);
    if (target.firstChild < 0 && target.items.size() > settings.maxEntries && target.depth < settings.maxDepth) {
        split(node);
    }
}

void Octree3D::place(std::int32_t node, const Item& item) {
    std::vector<Item>& items = at(node).items;
    entries.insert_or_assign(item.id, Entry{.node = node, .slot = items.size()});
    items.push_back(item);
}

void Octree3D::takeOut(std::int32_t node, std::size_t slot) {
    std::vector<Item>& items = at(node).items;
    if (slot + 1 < items.size()) {
        items[slot] = items.back();
        entries.at(items[slot].id).slot = slot;
    }

    items.pop_back();
}

math::Box3D Octree3D::measure(std::int32_t node) const noexcept {
    const Node& current = at(node);
    math::Box3D box = kNothing;
    for (const Item& item : current.items) {
        box = box.merged(item.bounds);
    }

    for (std::int32_t child = current.firstChild; current.firstChild >= 0 && child < current.firstChild + kChildren; ++child) {
        box = box.merged(at(child).content);
    }

    return box;
}

// A node measures its items again only for a face that the item left behind, so items that move inside the content of a crowded node, such as the root, cost no walk through all of them. A content that keeps its box leaves the boxes of the ancestors as they are.
void Octree3D::refit(std::int32_t node, const math::Box3D& left, const math::Box3D& entered) {
    math::Box3D before = left;
    math::Box3D after = entered;
    for (std::int32_t current = node; current >= 0; current = at(current).parent) {
        const math::Box3D content = at(current).content;
        const math::Box3D box = losesFace(content, before, after) ? measure(current) : content.merged(after);
        if (box == content) {
            return;
        }

        at(current).content = box;
        before = content;
        after = box;
    }
}

bool Octree3D::losesFace(const math::Box3D& content, const math::Box3D& left, const math::Box3D& entered) noexcept {
    const auto losesLow = [](float edge, float from, float to) { return from == edge && to > edge; };
    const auto losesHigh = [](float edge, float from, float to) { return from == edge && to < edge; };
    const bool low = losesLow(content.min.x, left.min.x, entered.min.x) || losesLow(content.min.y, left.min.y, entered.min.y) || losesLow(content.min.z, left.min.z, entered.min.z);
    const bool high = losesHigh(content.max.x, left.max.x, entered.max.x) || losesHigh(content.max.y, left.max.y, entered.max.y) || losesHigh(content.max.z, left.max.z, entered.max.z);
    return low || high;
}

void Octree3D::split(std::int32_t node) {
    std::int32_t first = 0;
    if (freeBlocks.empty()) {
        first = static_cast<std::int32_t>(nodes.size());
        nodes.resize(nodes.size() + kChildren);
    } else {
        first = freeBlocks.back();
        freeBlocks.pop_back();
    }

    const math::Box3D cell = at(node).cell;
    const math::Vec3 half = cell.getSize() * 0.5F;
    const math::Vec3 grow = half * (0.5F * settings.looseness);
    const int depth = at(node).depth + 1;
    for (std::int32_t octant = 0; octant < kChildren; ++octant) {
        const math::Vec3 low{(octant & 1) != 0 ? cell.min.x + half.x : cell.min.x, (octant & 2) != 0 ? cell.min.y + half.y : cell.min.y, (octant & 4) != 0 ? cell.min.z + half.z : cell.min.z};
        Node& child = at(first + octant);
        child.cell = {low, low + half};
        child.reach = {low - grow, low + half + grow};
        child.parent = node;
        child.firstChild = -1;
        child.depth = depth;
        child.items.clear();
    }

    at(node).firstChild = first;

    // Entries whose octant holds them whole move down into it, and the others stay, so the content of the node keeps its box.
    for (std::size_t slot = 0; slot < at(node).items.size();) {
        const Item item = at(node).items[slot];
        const std::int32_t child = childFor(node, item.bounds);
        if (child < 0) {
            ++slot;
            continue;
        }

        takeOut(node, slot);
        place(child, item);
    }

    for (std::int32_t child = first; child < first + kChildren; ++child) {
        at(child).content = measure(child);
        if (at(child).items.size() > settings.maxEntries && depth < settings.maxDepth) {
            split(child);
        }
    }
}

std::size_t Octree3D::countBelow(std::int32_t node) const noexcept {
    const Node& current = at(node);
    std::size_t count = current.items.size();
    for (std::int32_t child = current.firstChild; current.firstChild >= 0 && child < current.firstChild + kChildren && count <= settings.maxEntries; ++child) {
        count += countBelow(child);
    }

    return count;
}

void Octree3D::gather(std::int32_t node, std::vector<Item>& items) const {
    const Node& current = at(node);
    if (current.firstChild < 0) {
        return;
    }

    for (std::int32_t child = current.firstChild; child < current.firstChild + kChildren; ++child) {
        const std::vector<Item>& below = at(child).items;
        items.insert(items.end(), below.begin(), below.end());
        gather(child, items);
    }
}

void Octree3D::release(std::int32_t node) {
    const std::int32_t first = at(node).firstChild;
    if (first < 0) {
        return;
    }

    for (std::int32_t child = first; child < first + kChildren; ++child) {
        release(child);
        at(child).items.clear();
        at(child).content = kNothing;
    }

    freeBlocks.push_back(first);
    at(node).firstChild = -1;
}

void Octree3D::collapse(std::int32_t node) {
    for (std::int32_t current = node; current >= 0; current = at(current).parent) {
        if (at(current).firstChild < 0) {
            continue;
        }

        if (countBelow(current) > settings.maxEntries) {
            return;
        }

        // The whole subtree folds into this node, whose content keeps its box, and its blocks of children become free again.
        std::vector<Item> moved;
        gather(current, moved);
        release(current);
        for (const Item& item : moved) {
            place(current, item);
        }
    }
}

void Octree3D::set(std::uint64_t id, const math::Box3D& bounds) {
    Geometry::requireValid(bounds);
    const auto existing = entries.find(id);
    if (existing != entries.end()) {
        // An entry stays in its node while the reach of that node still holds it whole and no child takes it.
        const Entry entry = existing->second;
        const bool fits = entry.node == 0 || at(entry.node).reach.contains(bounds);
        if (fits && childFor(entry.node, bounds) < 0) {
            math::Box3D& stored = at(entry.node).items[entry.slot].bounds;
            const math::Box3D before = std::exchange(stored, bounds);
            refit(entry.node, before, bounds);
            return;
        }

        remove(id);
    }

    insert(id, bounds);
}

void Octree3D::setAll(std::span<const std::uint64_t> ids, std::span<const math::Box3D> bounds) {
    spatial::SpatialHelper::requireBatch(ids.size(), bounds.size());
    for (const math::Box3D& box : bounds) {
        Geometry::requireValid(box);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], bounds[index]);
    }
}

bool Octree3D::remove(std::uint64_t id) {
    const auto entry = entries.find(id);
    if (entry == entries.end()) {
        return false;
    }

    const std::int32_t node = entry->second.node;
    const math::Box3D bounds = at(node).items[entry->second.slot].bounds;
    takeOut(node, entry->second.slot);
    entries.erase(id);
    refit(node, bounds, kNothing);
    collapse(at(node).firstChild >= 0 ? node : at(node).parent);
    return true;
}

void Octree3D::clear() {
    nodes.resize(1);
    nodes.front().items.clear();
    nodes.front().content = kNothing;
    nodes.front().firstChild = -1;
    freeBlocks.clear();
    entries.clear();
}

bool Octree3D::contains(std::uint64_t id) const {
    return entries.contains(id);
}

std::optional<math::Box3D> Octree3D::getBounds(std::uint64_t id) const {
    const auto entry = entries.find(id);
    if (entry == entries.end()) {
        return std::nullopt;
    }

    return at(entry->second.node).items[entry->second.slot].bounds;
}

// A child that holds nothing has an empty content, which no query reaches.
template <typename Reaches, typename Accepts> void Octree3D::collect(std::int32_t node, const Reaches& reaches, const Accepts& accepts, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    for (const Item& item : current.items) {
        if (accepts(item.bounds)) {
            ids.push_back(item.id);
        }
    }

    for (std::int32_t child = current.firstChild; current.firstChild >= 0 && child < current.firstChild + kChildren; ++child) {
        const math::Box3D& content = at(child).content;
        if (!content.isEmpty() && reaches(content)) {
            collect(child, reaches, accepts, ids);
        }
    }
}

void Octree3D::query(const math::Box3D& area, std::vector<std::uint64_t>& ids) const {
    Geometry::requireValid(area);
    ids.clear();
    const auto overlaps = [&area](const math::Box3D& box) { return box.intersects(area); };
    collect(0, overlaps, overlaps, ids);
    std::ranges::sort(ids);
}

void Octree3D::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    Geometry::requireBall(sphere);
    ids.clear();
    const auto touches = [&sphere](const math::Box3D& box) { return spatial::SpatialHelper::touches(box, sphere); };
    collect(0, touches, touches, ids);
    std::ranges::sort(ids);
}

void Octree3D::queryPoint(math::Vec3 point, std::vector<std::uint64_t>& ids) const {
    spatial::SpatialHelper::requirePoint(point);
    query({point, point}, ids);
}

void Octree3D::collectAll(std::int32_t node, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    for (const Item& item : current.items) {
        ids.push_back(item.id);
    }

    for (std::int32_t child = current.firstChild; current.firstChild >= 0 && child < current.firstChild + kChildren; ++child) {
        collectAll(child, ids);
    }
}

// A child whose content lies wholly inside the frustum holds only entries inside it, so they join without a test.
void Octree3D::collectVisible(std::int32_t node, const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    for (const Item& item : current.items) {
        if (frustum.classify(item.bounds) != math::Frustum3D::Containment::Outside) {
            ids.push_back(item.id);
        }
    }

    for (std::int32_t child = current.firstChild; current.firstChild >= 0 && child < current.firstChild + kChildren; ++child) {
        const math::Box3D& content = at(child).content;
        if (content.isEmpty()) {
            continue;
        }

        const math::Frustum3D::Containment containment = frustum.classify(content);
        if (containment == math::Frustum3D::Containment::Inside) {
            collectAll(child, ids);
        } else if (containment == math::Frustum3D::Containment::Intersecting) {
            collectVisible(child, frustum, ids);
        }
    }
}

void Octree3D::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    ids.clear();
    collectVisible(0, frustum, ids);
    std::ranges::sort(ids);
}

void Octree3D::collectCrossed(std::int32_t node, const math::Ray3D& ray, std::size_t limit, std::vector<SpatialRayHit3D>& hits) const {
    const Node& current = at(node);
    for (const Item& item : current.items) {
        spatial::SpatialHelper::addHit<Geometry>(hits, item.id, ray, item.bounds);
    }

    if (current.firstChild < 0) {
        return;
    }

    // The children go in the order the ray enters their content, so a hit in a near child often settles the far ones.
    std::array<std::pair<float, std::int32_t>, kChildren> children{};
    std::size_t crossed = 0;
    for (std::int32_t child = current.firstChild; child < current.firstChild + kChildren; ++child) {
        const math::Box3D& content = at(child).content;
        if (content.isEmpty()) {
            continue;
        }

        if (const std::optional<float> entry = spatial::SpatialHelper::enter<Geometry>(ray, content)) {
            children[crossed++] = {*entry, child};
        }
    }

    std::sort(children.begin(), children.begin() + static_cast<std::ptrdiff_t>(crossed));
    for (std::size_t index = 0; index < crossed; ++index) {
        if (!spatial::SpatialHelper::isSettled(hits, limit, children[index].first)) {
            collectCrossed(children[index].second, ray, limit, hits);
        }
    }
}

void Octree3D::raycast(const math::Ray3D& ray, std::size_t limit, std::vector<SpatialRayHit3D>& hits) const {
    hits.clear();
    collectCrossed(0, ray, limit, hits);
    spatial::SpatialHelper::finishHits(hits, limit);
}

void Octree3D::collectNearest(std::int32_t node, math::Vec3 point, std::size_t count, float maxDistance, std::vector<spatial::Neighbor>& neighbors) const {
    const Node& current = at(node);
    for (const Item& item : current.items) {
        const float distance = std::sqrt(spatial::SpatialHelper::distanceSquared(item.bounds, point));
        if (distance <= maxDistance) {
            spatial::SpatialHelper::keepNearest(neighbors, {.id = item.id, .distance = distance}, count);
        }
    }

    if (current.firstChild < 0) {
        return;
    }

    // Closer children go first, so the farther ones are more often skipped.
    std::array<std::pair<float, std::int32_t>, kChildren> children{};
    std::size_t held = 0;
    for (std::int32_t child = current.firstChild; child < current.firstChild + kChildren; ++child) {
        const math::Box3D& content = at(child).content;
        if (!content.isEmpty()) {
            children[held++] = {std::sqrt(spatial::SpatialHelper::distanceSquared(content, point)), child};
        }
    }

    const auto end = children.begin() + static_cast<std::ptrdiff_t>(held);
    std::sort(children.begin(), end);
    for (auto next = children.begin(); next != end; ++next) {
        if (spatial::SpatialHelper::isBeyond(neighbors, count, next->first, maxDistance)) {
            return;
        }

        collectNearest(next->second, point, count, maxDistance, neighbors);
    }
}

void Octree3D::nearest(math::Vec3 point, std::size_t count, float maxDistance, std::vector<spatial::Neighbor>& neighbors) const {
    spatial::SpatialHelper::requirePoint(point);
    spatial::SpatialHelper::requireRadius(maxDistance);
    neighbors.clear();
    if (count > 0) {
        collectNearest(0, point, count, maxDistance, neighbors);
    }

    spatial::SpatialHelper::finishNearest(neighbors);
}

} // namespace haylen::spatial3d
