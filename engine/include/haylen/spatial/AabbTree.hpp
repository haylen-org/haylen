#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "haylen/spatial/Neighbor.hpp"
#include "haylen/spatial/Space.hpp"
#include "haylen/spatial/SpatialHelper.hpp"

namespace haylen::spatial {

// Keeps bounds in a binary tree of enlarged boxes, like the broad phase of a physics engine. Each entry goes next to the node that adds the least box area, and the nodes above it swap a child with a grandchild wherever that shrinks their boxes, or lowers the tree at no cost, so a tree filled one entry at a time stays close in quality to one built all at once. Moves that stay inside the enlarged box of an entry cost nothing, and queries skip whole branches. It suits many moving entries of any size over unbounded space. The dimensions take it as `spatial2d::AabbTree2D` and `spatial3d::AabbTree3D`, whose ray hits are `Hit`.
template <typename Bounds, typename Hit> class AabbTree {
  public:
    using Point = typename Space<Bounds>::Point;
    using Ray = typename Space<Bounds>::Ray;
    using Ball = typename Space<Bounds>::Ball;

    // The margin enlarges the box the tree keeps for each entry on every side.
    explicit AabbTree(float boundsMargin);

    // Adds an entry, or moves an existing one to new bounds.
    void set(std::uint64_t id, const Bounds& bounds);

    // Sets every entry of the batch in order, the same as calling `set` for each id with the bounds at the same position. It checks every entry before it sets any, so a batch with a wrong entry or counts that differ throws `std::invalid_argument` and changes nothing.
    void setAll(std::span<const std::uint64_t> ids, std::span<const Bounds> bounds);
    bool remove(std::uint64_t id);
    void clear() noexcept;

    [[nodiscard]] bool contains(std::uint64_t id) const;
    [[nodiscard]] std::optional<Bounds> getBounds(std::uint64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return leaves.size();
    }
    [[nodiscard]] float getMargin() const noexcept {
        return margin;
    }

    // Returns the number of levels below the root, which the swaps of the nodes keep near the logarithm of the entry count.
    [[nodiscard]] int getHeight() const noexcept {
        return root < 0 ? 0 : at(root).height;
    }

    // Calls `visit(box, depth)` with the box that the tree keeps for every node of the tree and its level below the root, a node before its children, and goes below the nodes for which it returns true, such as to draw the tree.
    template <typename Visit> void forEachNode(const Visit& visit) const {
        if (root >= 0) {
            visitNode(root, 0, visit);
        }
    }

    // Queries fill `ids` with each matching id once, in ascending order, so results never depend on insertion history.
    void query(const Bounds& area, std::vector<std::uint64_t>& ids) const;
    void queryPoint(Point point, std::vector<std::uint64_t>& ids) const;

    // Fills `hits` with the entries the ray crosses, sorted by distance and then by id, keeping at most `limit` hits unless the limit is zero.
    void raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;

    // Fills `neighbors` with up to `count` entries whose bounds lie within `maxDistance` of the point, closest first and then by id.
    void nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

  protected:
    using Geometry = Space<Bounds>;

    // Fills `ids` with the entries whose bounds the ball touches.
    void queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const;

    // Fills `ids` with the entries whose bounds the region, such as a frustum, does not classify as outside. A branch whose box lies wholly inside the region joins without a test.
    template <typename Region> void queryRegion(const Region& region, std::vector<std::uint64_t>& ids) const {
        ids.clear();
        if (root >= 0) {
            collectInside(root, region, ids);
        }

        std::ranges::sort(ids);
    }

  private:
    struct Node {
        Bounds box{};
        Bounds bounds{};
        std::int32_t parent = -1;
        std::int32_t left = -1;
        std::int32_t right = -1;
        int height = 0;
        std::uint64_t id = 0;

        [[nodiscard]] bool isLeaf() const noexcept {
            return left < 0;
        }
    };

    // A swap of a child of a node with a grandchild on its other side, how much box area it saves and the height of the node after it.
    struct Rotation {
        std::int32_t child = -1;
        std::int32_t grandChild = -1;
        std::int32_t parent = -1;
        float gain = 0.0F;
        int height = 0;
    };

    [[nodiscard]] Node& at(std::int32_t node) noexcept {
        return nodes[static_cast<std::size_t>(node)];
    }
    [[nodiscard]] const Node& at(std::int32_t node) const noexcept {
        return nodes[static_cast<std::size_t>(node)];
    }

    [[nodiscard]] std::int32_t allocate();
    void release(std::int32_t node) noexcept;
    void insertLeaf(std::int32_t leaf);
    void removeLeaf(std::int32_t leaf);

    // Fixes the boxes and heights from a node up to the root, rotating every node on the way where a rotation shrinks the boxes.
    void refit(std::int32_t node);
    void rotate(std::int32_t a);
    void consider(Rotation& best, std::int32_t child, std::int32_t grandChild, std::int32_t kept, std::int32_t parent, float area) const noexcept;
    void replaceChild(std::int32_t parent, std::int32_t from, std::int32_t to) noexcept;

    template <typename Visit> void visitNode(std::int32_t index, int depth, const Visit& visit) const {
        const Node& node = at(index);
        if (visit(node.box, depth) && !node.isLeaf()) {
            visitNode(node.left, depth + 1, visit);
            visitNode(node.right, depth + 1, visit);
        }
    }

    // Visits the leaves under the nodes that `reaches(box)` accepts and keeps the ids whose bounds `accepts(bounds)` takes.
    template <typename Reaches, typename Accepts> void collect(std::int32_t node, const Reaches& reaches, const Accepts& accepts, std::vector<std::uint64_t>& ids) const;
    void collectAll(std::int32_t node, std::vector<std::uint64_t>& ids) const;
    template <typename Region> void collectInside(std::int32_t node, const Region& region, std::vector<std::uint64_t>& ids) const;

    // Visits the node that the ray enters at `entry`, and its children in the order the ray enters them.
    void collectCrossed(std::int32_t node, float entry, const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const;
    void collectNearest(std::int32_t node, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

    float margin;
    std::vector<Node> nodes;
    std::int32_t root = -1;
    std::int32_t freeList = -1;
    std::unordered_map<std::uint64_t, std::int32_t> leaves;
};

template <typename Bounds, typename Hit> AabbTree<Bounds, Hit>::AabbTree(float boundsMargin) : margin(boundsMargin) {
    if (!(boundsMargin >= 0.0F) || !std::isfinite(boundsMargin)) {
        throw std::invalid_argument("An AABB tree needs a finite margin of zero or more.");
    }
}

template <typename Bounds, typename Hit> std::int32_t AabbTree<Bounds, Hit>::allocate() {
    if (freeList < 0) {
        nodes.emplace_back();
        return static_cast<std::int32_t>(nodes.size() - 1);
    }

    const std::int32_t node = freeList;
    freeList = at(node).parent;
    at(node) = Node{};
    return node;
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::release(std::int32_t node) noexcept {
    at(node).parent = freeList;
    at(node).height = -1;
    freeList = node;
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::replaceChild(std::int32_t parent, std::int32_t from, std::int32_t to) noexcept {
    Node& owner = at(parent);
    if (owner.left == from) {
        owner.left = to;
    } else {
        owner.right = to;
    }
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::insertLeaf(std::int32_t leaf) {
    if (root < 0) {
        root = leaf;
        at(leaf).parent = -1;
        return;
    }

    // Finds the sibling that adds the least box area to the tree. Pairing the leaf with a node costs the box of their new parent, and descending into a child costs what the child box grows plus what the node box grows on the way.
    const Bounds box = at(leaf).box;
    std::int32_t sibling = root;
    while (!at(sibling).isLeaf()) {
        const Node& node = at(sibling);
        const float combined = Geometry::getCost(Geometry::merge(node.box, box));
        const float cost = 2.0F * combined;
        const float inheritance = 2.0F * (combined - Geometry::getCost(node.box));
        // clang-format off
        const auto descentCost = [&](std::int32_t child) {
            const Node& candidate = at(child);
            const float grown = Geometry::getCost(Geometry::merge(candidate.box, box));
            return (candidate.isLeaf() ? grown : grown - Geometry::getCost(candidate.box)) + inheritance;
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
    joined.box = Geometry::merge(at(sibling).box, box);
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

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::removeLeaf(std::int32_t leaf) {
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

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::refit(std::int32_t node) {
    for (std::int32_t index = node; index >= 0; index = at(index).parent) {
        Node& current = at(index);
        current.box = Geometry::merge(at(current.left).box, at(current.right).box);
        current.height = 1 + std::max(at(current.left).height, at(current.right).height);
        rotate(index);
    }
}

// A node A with children B and C tries the four swaps of a child with a grandchild on the other side: B with F or G, the children of C, and C with D or E, the children of B. Each swap changes only the box of the child that takes the grandchild, so its cost is the area of that new box against the area of the box it replaces, and the swap that shrinks a box the most is made. Between swaps that shrink as much, the one that leaves the node lowest is made, and a swap that shrinks nothing is made only when it lowers the node, so entries at one spot, whose boxes are all the same, build no chain.
template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::rotate(std::int32_t a) {
    const std::int32_t b = at(a).left;
    const std::int32_t c = at(a).right;
    if (at(b).isLeaf() && at(c).isLeaf()) {
        return;
    }

    Rotation best{.height = at(a).height};
    if (!at(c).isLeaf()) {
        const float area = Geometry::getCost(at(c).box);
        consider(best, b, at(c).left, at(c).right, c, area);
        consider(best, b, at(c).right, at(c).left, c, area);
    }

    if (!at(b).isLeaf()) {
        const float area = Geometry::getCost(at(b).box);
        consider(best, c, at(b).left, at(b).right, b, area);
        consider(best, c, at(b).right, at(b).left, b, area);
    }

    if (best.child < 0) {
        return;
    }

    // The child of A trades places with the grandchild, whose old parent keeps the other grandchild and takes the child of A.
    const std::int32_t parent = best.parent;
    replaceChild(a, best.child, best.grandChild);
    replaceChild(parent, best.grandChild, best.child);
    at(best.grandChild).parent = a;
    at(best.child).parent = parent;

    Node& changed = at(parent);
    changed.box = Geometry::merge(at(changed.left).box, at(changed.right).box);
    changed.height = 1 + std::max(at(changed.left).height, at(changed.right).height);
    Node& top = at(a);
    top.height = 1 + std::max(at(top.left).height, at(top.right).height);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::consider(Rotation& best, std::int32_t child, std::int32_t grandChild, std::int32_t kept, std::int32_t parent, float area) const noexcept {
    const float gain = area - Geometry::getCost(Geometry::merge(at(child).box, at(kept).box));
    const int height = 1 + std::max(at(grandChild).height, 1 + std::max(at(child).height, at(kept).height));
    if (gain > best.gain || (gain == best.gain && height < best.height)) {
        best = {.child = child, .grandChild = grandChild, .parent = parent, .gain = gain, .height = height};
    }
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::set(std::uint64_t id, const Bounds& bounds) {
    Geometry::requireValid(bounds);
    const auto existing = leaves.find(id);
    if (existing != leaves.end()) {
        const std::int32_t leaf = existing->second;
        at(leaf).bounds = bounds;
        if (at(leaf).box.contains(bounds)) {
            return;
        }

        removeLeaf(leaf);
        at(leaf).box = Geometry::merge(bounds, bounds.expanded(margin));
        insertLeaf(leaf);
        return;
    }

    const std::int32_t leaf = allocate();
    Node& node = at(leaf);
    node.box = Geometry::merge(bounds, bounds.expanded(margin));
    node.bounds = bounds;
    node.id = id;
    insertLeaf(leaf);
    leaves.emplace(id, leaf);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::setAll(std::span<const std::uint64_t> ids, std::span<const Bounds> bounds) {
    SpatialHelper::requireBatch(ids.size(), bounds.size());
    for (const Bounds& entry : bounds) {
        Geometry::requireValid(entry);
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        set(ids[index], bounds[index]);
    }
}

template <typename Bounds, typename Hit> bool AabbTree<Bounds, Hit>::remove(std::uint64_t id) {
    const auto leaf = leaves.find(id);
    if (leaf == leaves.end()) {
        return false;
    }

    removeLeaf(leaf->second);
    release(leaf->second);
    leaves.erase(leaf);
    return true;
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::clear() noexcept {
    nodes.clear();
    root = -1;
    freeList = -1;
    leaves.clear();
}

template <typename Bounds, typename Hit> bool AabbTree<Bounds, Hit>::contains(std::uint64_t id) const {
    return leaves.contains(id);
}

template <typename Bounds, typename Hit> std::optional<Bounds> AabbTree<Bounds, Hit>::getBounds(std::uint64_t id) const {
    const auto leaf = leaves.find(id);
    if (leaf == leaves.end()) {
        return std::nullopt;
    }

    return at(leaf->second).bounds;
}

template <typename Bounds, typename Hit> template <typename Reaches, typename Accepts> void AabbTree<Bounds, Hit>::collect(std::int32_t node, const Reaches& reaches, const Accepts& accepts, std::vector<std::uint64_t>& ids) const {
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

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::query(const Bounds& area, std::vector<std::uint64_t>& ids) const {
    Geometry::requireValid(area);
    ids.clear();
    const auto overlaps = [&area](const Bounds& box) { return Geometry::overlaps(box, area); };
    if (root >= 0) {
        collect(root, overlaps, overlaps, ids);
    }

    std::ranges::sort(ids);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::queryBall(const Ball& ball, std::vector<std::uint64_t>& ids) const {
    Geometry::requireBall(ball);
    ids.clear();
    const auto touches = [&ball](const Bounds& box) { return SpatialHelper::touches(box, ball); };
    if (root >= 0) {
        collect(root, touches, touches, ids);
    }

    std::ranges::sort(ids);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::queryPoint(Point point, std::vector<std::uint64_t>& ids) const {
    SpatialHelper::requirePoint(point);
    query(Geometry::fromCorners(point, point), ids);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::collectAll(std::int32_t node, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    if (current.isLeaf()) {
        ids.push_back(current.id);
        return;
    }

    collectAll(current.left, ids);
    collectAll(current.right, ids);
}

template <typename Bounds, typename Hit> template <typename Region> void AabbTree<Bounds, Hit>::collectInside(std::int32_t node, const Region& region, std::vector<std::uint64_t>& ids) const {
    const Node& current = at(node);
    const auto containment = region.classify(current.box);
    if (containment == Region::Containment::Outside) {
        return;
    }

    if (containment == Region::Containment::Inside) {
        collectAll(node, ids);
        return;
    }

    if (current.isLeaf()) {
        if (region.classify(current.bounds) != Region::Containment::Outside) {
            ids.push_back(current.id);
        }

        return;
    }

    collectInside(current.left, region, ids);
    collectInside(current.right, region, ids);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::collectCrossed(std::int32_t node, float entry, const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    if (SpatialHelper::isSettled(hits, limit, entry)) {
        return;
    }

    const Node& current = at(node);
    if (current.isLeaf()) {
        SpatialHelper::addHit<Geometry>(hits, current.id, ray, current.bounds);
        return;
    }

    const std::optional<float> leftEntry = SpatialHelper::enter<Geometry>(ray, at(current.left).box);
    const std::optional<float> rightEntry = SpatialHelper::enter<Geometry>(ray, at(current.right).box);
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

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::raycast(const Ray& ray, std::size_t limit, std::vector<Hit>& hits) const {
    hits.clear();
    const std::optional<float> entry = root >= 0 ? SpatialHelper::enter<Geometry>(ray, at(root).box) : std::nullopt;
    if (entry) {
        collectCrossed(root, *entry, ray, limit, hits);
    }

    SpatialHelper::finishHits(hits, limit);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::collectNearest(std::int32_t node, Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    const Node& current = at(node);
    const float reach = std::sqrt(SpatialHelper::distanceSquared(current.box, point));
    if (SpatialHelper::isBeyond(neighbors, count, reach, maxDistance)) {
        return;
    }

    if (current.isLeaf()) {
        const float distance = std::sqrt(SpatialHelper::distanceSquared(current.bounds, point));
        if (distance <= maxDistance) {
            SpatialHelper::keepNearest(neighbors, {.id = current.id, .distance = distance}, count);
        }

        return;
    }

    const bool leftFirst = SpatialHelper::distanceSquared(at(current.left).box, point) <= SpatialHelper::distanceSquared(at(current.right).box, point);
    collectNearest(leftFirst ? current.left : current.right, point, count, maxDistance, neighbors);
    collectNearest(leftFirst ? current.right : current.left, point, count, maxDistance, neighbors);
}

template <typename Bounds, typename Hit> void AabbTree<Bounds, Hit>::nearest(Point point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const {
    SpatialHelper::requirePoint(point);
    SpatialHelper::requireRadius(maxDistance);
    neighbors.clear();
    if (count > 0 && root >= 0) {
        collectNearest(root, point, count, maxDistance, neighbors);
    }

    SpatialHelper::finishNearest(neighbors);
}

} // namespace haylen::spatial
