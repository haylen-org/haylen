#include "haylen/3d/spatial/AabbTree.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "3d/spatial/EntryBounds.hpp"

namespace haylen::spatial3d {

AabbTree::AabbTree(float boundsMargin) : margin(boundsMargin) {
    if (!(boundsMargin >= 0.0F) || !std::isfinite(boundsMargin)) {
        throw std::invalid_argument("An AABB tree needs a finite margin of zero or more.");
    }
}

std::int32_t AabbTree::allocate() {
    if (freeList < 0) {
        nodes.emplace_back();
        return static_cast<std::int32_t>(nodes.size() - 1);
    }

    const std::int32_t node = freeList;
    freeList = at(node).parent;
    at(node) = Node{};
    return node;
}

void AabbTree::release(std::int32_t node) noexcept {
    at(node).parent = freeList;
    at(node).height = -1;
    freeList = node;
}

void AabbTree::replaceChild(std::int32_t parent, std::int32_t from, std::int32_t to) noexcept {
    Node& owner = at(parent);
    if (owner.left == from) {
        owner.left = to;
    } else {
        owner.right = to;
    }
}

void AabbTree::insertLeaf(std::int32_t leaf) {
    if (root < 0) {
        root = leaf;
        at(leaf).parent = -1;
        return;
    }

    // Finds the sibling that adds the least box area to the tree. Pairing the leaf with a node costs the box of their new parent, and descending into a child costs what the child box grows plus what the node box grows on the way.
    const math::Box3D box = at(leaf).box;
    std::int32_t sibling = root;
    while (!at(sibling).isLeaf()) {
        const Node& node = at(sibling);
        const float combined = halfSurface(node.box.merged(box));
        const float cost = 2.0F * combined;
        const float inheritance = 2.0F * (combined - halfSurface(node.box));
        // clang-format off
        const auto descentCost = [&](std::int32_t child) {
            const Node& candidate = at(child);
            const float grown = halfSurface(candidate.box.merged(box));
            return (candidate.isLeaf() ? grown : grown - halfSurface(candidate.box)) + inheritance;
        };
        // clang-format on
        const float leftCost = descentCost(node.left);
        const float rightCost = descentCost(node.right);
        if (cost < leftCost && cost < rightCost) {
            break;
        }

        sibling = leftCost < rightCost ? node.left : node.right;
    }

    const std::int32_t oldParent = at(sibling).parent;
    const std::int32_t parent = allocate();
    Node& joined = at(parent);
    joined.parent = oldParent;
    joined.box = at(sibling).box.merged(box);
    joined.height = at(sibling).height + 1;
    joined.left = sibling;
    joined.right = leaf;
    at(sibling).parent = parent;
    at(leaf).parent = parent;
    if (oldParent < 0) {
        root = parent;
    } else {
        replaceChild(oldParent, sibling, parent);
    }

    refit(parent);
}

void AabbTree::removeLeaf(std::int32_t leaf) {
    if (leaf == root) {
        root = -1;
        return;
    }

    const std::int32_t parent = at(leaf).parent;
    const std::int32_t grandParent = at(parent).parent;
    const std::int32_t sibling = at(parent).left == leaf ? at(parent).right : at(parent).left;
    release(parent);
    at(sibling).parent = grandParent;

    if (grandParent < 0) {
        root = sibling;
        return;
    }

    replaceChild(grandParent, parent, sibling);
    refit(grandParent);
}

void AabbTree::refit(std::int32_t node) {
    for (std::int32_t index = node; index >= 0; index = at(index).parent) {
        Node& current = at(index);
        current.box = at(current.left).box.merged(at(current.right).box);
        current.height = 1 + std::max(at(current.left).height, at(current.right).height);
        rotate(index);
    }
}

// A node A with children B and C tries the four swaps of a child with a grandchild on the other side: B with F or G, the children of C, and C with D or E, the children of B. Each swap changes only the box of the child that takes the grandchild, so its cost is the area of that new box against the area of the box it replaces, and the swap that shrinks a box the most is made.
void AabbTree::rotate(std::int32_t a) {
    const std::int32_t b = at(a).left;
    const std::int32_t c = at(a).right;
    if (at(b).isLeaf() && at(c).isLeaf()) {
        return;
    }

    Rotation best;
    if (!at(c).isLeaf()) {
        const float area = halfSurface(at(c).box);
        consider(best, b, at(c).left, at(c).right, c, area);
        consider(best, b, at(c).right, at(c).left, c, area);
    }

    if (!at(b).isLeaf()) {
        const float area = halfSurface(at(b).box);
        consider(best, c, at(b).left, at(b).right, b, area);
        consider(best, c, at(b).right, at(b).left, b, area);
    }

    if (best.gain <= 0.0F) {
        return;
    }

    // The child of A trades places with the grandchild, whose old parent keeps the other grandchild and takes the child of A.
    const std::int32_t parent = best.parent;
    replaceChild(a, best.child, best.grandChild);
    replaceChild(parent, best.grandChild, best.child);
    at(best.grandChild).parent = a;
    at(best.child).parent = parent;

    Node& changed = at(parent);
    changed.box = at(changed.left).box.merged(at(changed.right).box);
    changed.height = 1 + std::max(at(changed.left).height, at(changed.right).height);
    Node& top = at(a);
    top.height = 1 + std::max(at(top.left).height, at(top.right).height);
}

void AabbTree::consider(Rotation& best, std::int32_t child, std::int32_t grandChild, std::int32_t kept, std::int32_t parent, float area) const noexcept {
    const float gain = area - halfSurface(at(child).box.merged(at(kept).box));
    if (gain > best.gain) {
        best = {.child = child, .grandChild = grandChild, .parent = parent, .gain = gain};
    }
}

void AabbTree::set(std::uint64_t id, const math::Box3D& bounds) {
    EntryBounds::requireValid(bounds);
    const auto existing = leaves.find(id);
    if (existing != leaves.end()) {
        const std::int32_t leaf = existing->second;
        at(leaf).bounds = bounds;
        if (at(leaf).box.contains(bounds)) {
            return;
        }

        removeLeaf(leaf);
        at(leaf).box = bounds.expanded(margin);
        insertLeaf(leaf);
        return;
    }

    const std::int32_t leaf = allocate();
    Node& node = at(leaf);
    node.box = bounds.expanded(margin);
    node.bounds = bounds;
    node.id = id;
    insertLeaf(leaf);
    leaves.emplace(id, leaf);
}

void AabbTree::setAll(std::span<const std::uint64_t> ids, std::span<const math::Box3D> bounds) {
    EntryBounds::requireBatch(ids.size(), bounds.size());
    for (const math::Box3D& box : bounds) {
        EntryBounds::requireValid(box);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], bounds[index]);
    }
}

bool AabbTree::remove(std::uint64_t id) {
    const auto leaf = leaves.find(id);
    if (leaf == leaves.end()) {
        return false;
    }

    removeLeaf(leaf->second);
    release(leaf->second);
    leaves.erase(leaf);
    return true;
}

void AabbTree::clear() noexcept {
    nodes.clear();
    root = -1;
    freeList = -1;
    leaves.clear();
}

bool AabbTree::contains(std::uint64_t id) const {
    return leaves.contains(id);
}

std::optional<math::Box3D> AabbTree::getBounds(std::uint64_t id) const {
    const auto leaf = leaves.find(id);
    if (leaf == leaves.end()) {
        return std::nullopt;
    }

    return at(leaf->second).bounds;
}

int AabbTree::getHeight() const noexcept {
    return root < 0 ? 0 : at(root).height;
}

template <typename Reaches, typename Accepts> void AabbTree::collect(std::int32_t node, const Reaches& reaches, const Accepts& accepts, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    if (!reaches(current.box)) {
        return;
    }

    if (current.isLeaf()) {
        if (accepts(current.bounds)) {
            ids.push_back(current.id);
        }

        return;
    }

    collect(current.left, reaches, accepts, ids);
    collect(current.right, reaches, accepts, ids);
}

void AabbTree::query(const math::Box3D& area, std::vector<std::uint64_t>& ids) const {
    EntryBounds::requireValid(area);
    ids.clear();
    const auto overlaps = [&area](const math::Box3D& box) { return box.intersects(area); };
    if (root >= 0) {
        collect(root, overlaps, overlaps, ids);
    }

    std::ranges::sort(ids);
}

void AabbTree::querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const {
    EntryBounds::requireSphere(sphere);
    ids.clear();
    const auto touches = [&sphere](const math::Box3D& box) { return EntryBounds::touches(box, sphere); };
    if (root >= 0) {
        collect(root, touches, touches, ids);
    }

    std::ranges::sort(ids);
}

void AabbTree::queryPoint(math::Vec3 point, std::vector<std::uint64_t>& ids) const {
    EntryBounds::requirePoint(point);
    query({point, point}, ids);
}

void AabbTree::collectAll(std::int32_t node, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    if (current.isLeaf()) {
        ids.push_back(current.id);
        return;
    }

    collectAll(current.left, ids);
    collectAll(current.right, ids);
}

// A branch whose box lies wholly inside the frustum holds only entries inside it, so they join without a test.
void AabbTree::collectVisible(std::int32_t node, const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    const math::Frustum3D::Containment containment = frustum.classify(current.box);
    if (containment == math::Frustum3D::Containment::Outside) {
        return;
    }

    if (containment == math::Frustum3D::Containment::Inside) {
        collectAll(node, ids);
        return;
    }

    if (current.isLeaf()) {
        if (frustum.classify(current.bounds) != math::Frustum3D::Containment::Outside) {
            ids.push_back(current.id);
        }

        return;
    }

    collectVisible(current.left, frustum, ids);
    collectVisible(current.right, frustum, ids);
}

void AabbTree::queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const {
    ids.clear();
    if (root >= 0) {
        collectVisible(root, frustum, ids);
    }

    std::ranges::sort(ids);
}

void AabbTree::collectCrossed(std::int32_t node, float entry, const math::Ray3D& ray, std::size_t limit, std::vector<RayHit>& hits) const {
    if (EntryBounds::isSettled(hits, limit, entry)) {
        return;
    }

    const Node& current = at(node);
    if (current.isLeaf()) {
        EntryBounds::addHit(hits, current.id, ray, current.bounds);
        return;
    }

    const std::optional<float> leftEntry = EntryBounds::enter(ray, at(current.left).box);
    const std::optional<float> rightEntry = EntryBounds::enter(ray, at(current.right).box);
    const bool rightFirst = rightEntry && (!leftEntry || *rightEntry < *leftEntry);
    const std::optional<float> soonerEntry = rightFirst ? rightEntry : leftEntry;
    const std::optional<float> laterEntry = rightFirst ? leftEntry : rightEntry;
    if (soonerEntry) {
        collectCrossed(rightFirst ? current.right : current.left, *soonerEntry, ray, limit, hits);
    }

    if (laterEntry) {
        collectCrossed(rightFirst ? current.left : current.right, *laterEntry, ray, limit, hits);
    }
}

void AabbTree::raycast(const math::Ray3D& ray, std::size_t limit, std::vector<RayHit>& hits) const {
    hits.clear();
    const std::optional<float> entry = root >= 0 ? EntryBounds::enter(ray, at(root).box) : std::nullopt;
    if (entry) {
        collectCrossed(root, *entry, ray, limit, hits);
    }

    EntryBounds::finishHits(hits, limit);
}

void AabbTree::collectNearest(std::int32_t node, math::Vec3 point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    const Node& current = at(node);
    const float reach = std::sqrt(EntryBounds::distanceSquared(current.box, point));
    if (EntryBounds::isBeyond(neighbors, count, reach, maxDistance)) {
        return;
    }

    if (current.isLeaf()) {
        const float distance = std::sqrt(EntryBounds::distanceSquared(current.bounds, point));
        if (distance <= maxDistance) {
            EntryBounds::keepNearest(neighbors, {.id = current.id, .distance = distance}, count);
        }

        return;
    }

    const bool leftFirst = EntryBounds::distanceSquared(at(current.left).box, point) <= EntryBounds::distanceSquared(at(current.right).box, point);
    collectNearest(leftFirst ? current.left : current.right, point, count, maxDistance, neighbors);
    collectNearest(leftFirst ? current.right : current.left, point, count, maxDistance, neighbors);
}

void AabbTree::nearest(math::Vec3 point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    EntryBounds::requirePoint(point);
    EntryBounds::requireRadius(maxDistance);
    neighbors.clear();
    if (count > 0 && root >= 0) {
        collectNearest(root, point, count, maxDistance, neighbors);
    }

    EntryBounds::finishNearest(neighbors);
}

} // namespace haylen::spatial3d
