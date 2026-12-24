#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/spatial/Neighbor.hpp"
#include "haylen/spatial/Space.hpp"

namespace haylen::spatial3d {

// Stores boxes in a loose octree over a fixed box, splitting a node into eight when it holds too many entries and merging nodes again when they empty. Each node reaches past its own cell by `looseness` times half the size of the cell on every side, so an entry goes down to the deepest node whose reach holds it whole, chosen by the octant of its center, and entries outside the box stay at the root. Every node keeps the bounds of its entries next to their ids and the box of everything that it and the nodes below it hold, which shrinks as entries leave and move, so queries test that box instead of the reach and skip the children that hold nothing near them without a lookup of any entry. It suits entries of varied sizes spread over a known region, such as the objects of a level. Queries follow the rules of `HashGrid3D`.
class Octree3D final {
  public:
    static constexpr int kMaxDepth = 16;

    struct Settings {
        std::size_t maxEntries = 8;
        int maxDepth = 8;
        float looseness = 1.0F;
    };

    // Throws `std::invalid_argument` for a box without volume, a `maxEntries` of 0, a `maxDepth` outside 0 to `kMaxDepth` or a `looseness` outside 0 to 4.
    explicit Octree3D(const math::Box3D& region, const Settings& value = kDefaultSettings);

    void set(std::uint64_t id, const math::Box3D& bounds);

    // Sets every entry of the batch in order, the same as calling `set` for each id with the bounds at the same position. It checks every entry before it sets any, so a batch with a wrong entry or counts that differ throws `std::invalid_argument` and changes nothing.
    void setAll(std::span<const std::uint64_t> ids, std::span<const math::Box3D> bounds);
    bool remove(std::uint64_t id);
    void clear();

    [[nodiscard]] bool contains(std::uint64_t id) const;
    [[nodiscard]] std::optional<math::Box3D> getBounds(std::uint64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    // Returns the region of the tree, which its root node covers.
    [[nodiscard]] const math::Box3D& getBounds() const noexcept {
        return nodes.front().cell;
    }
    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Returns the number of nodes in use, including the root.
    [[nodiscard]] std::size_t getNodeCount() const noexcept;

    // Calls `visit(cell, depth)` with the cell of every node of the tree and its level below the root, a node before its children, and goes below the nodes for which it returns true, such as to draw the tree.
    template <typename Visit> void forEachNode(const Visit& visit) const {
        visitNode(0, visit);
    }

    void query(const math::Box3D& area, std::vector<std::uint64_t>& ids) const;
    void querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const;
    void queryPoint(math::Vec3 point, std::vector<std::uint64_t>& ids) const;
    void queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
    void raycast(const math::Ray3D& ray, std::size_t limit, std::vector<SpatialRayHit3D>& hits) const;
    void nearest(math::Vec3 point, std::size_t count, float maxDistance, std::vector<spatial::Neighbor>& neighbors) const;

  private:
    using Geometry = spatial::Space<math::Box3D>;

    // An entry of a node, whose bounds the queries read where they walk.
    struct Item {
        math::Box3D bounds;
        std::uint64_t id = 0;
    };

    // The box that holds nothing, which every box merged into it replaces.
    static constexpr math::Box3D kNothing{.min = {std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()}, .max = {-std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()}};

    struct Node {
        math::Box3D cell;
        math::Box3D reach;
        math::Box3D content = kNothing;
        std::int32_t parent = -1;
        std::int32_t firstChild = -1;
        int depth = 0;
        std::vector<Item> items{};
    };

    // Where an entry lies: its node and its place among the items of the node.
    struct Entry {
        std::int32_t node = 0;
        std::size_t slot = 0;
    };

    static constexpr std::int32_t kChildren = 8;
    static constexpr float kMaxLooseness = 4.0F;
    static const Settings kDefaultSettings;

    [[nodiscard]] Node& at(std::int32_t node) noexcept {
        return nodes[static_cast<std::size_t>(node)];
    }
    [[nodiscard]] const Node& at(std::int32_t node) const noexcept {
        return nodes[static_cast<std::size_t>(node)];
    }

    // Returns the child in whose octant the center of the bounds lies when the reach of that child holds them whole, or -1 when it does not or the node is a leaf.
    [[nodiscard]] std::int32_t childFor(std::int32_t node, const math::Box3D& bounds) const noexcept;
    void insert(std::uint64_t id, const math::Box3D& bounds);
    void split(std::int32_t node);

    // Adds an item to a node and points its entry at it.
    void place(std::int32_t node, const Item& item);

    // Takes the item at a place of a node out, moving the last item of the node into its place.
    void takeOut(std::int32_t node, std::size_t slot);

    // Returns the box of the items of a node and of the contents of its children.
    [[nodiscard]] math::Box3D measure(std::int32_t node) const noexcept;

    // Fits the contents of a node and of its ancestors to an item whose bounds went from `left` to `entered`, where `kNothing` stands for an item that came or went.
    void refit(std::int32_t node, const math::Box3D& left, const math::Box3D& entered);

    // Tells whether an item that went from `left` to `entered` held a face of the content that it holds no longer, so only the other items tell where that face lies now.
    [[nodiscard]] static bool losesFace(const math::Box3D& content, const math::Box3D& left, const math::Box3D& entered) noexcept;

    // Folds the children of a node back into it, and then its ancestors, while their subtrees hold few enough entries.
    void collapse(std::int32_t node);
    [[nodiscard]] std::size_t countBelow(std::int32_t node) const noexcept;
    void gather(std::int32_t node, std::vector<Item>& items) const;

    // Frees the blocks of children below a node, which becomes a leaf.
    void release(std::int32_t node);

    template <typename Visit> void visitNode(std::int32_t index, const Visit& visit) const {
        const Node& node = at(index);
        if (!visit(node.cell, node.depth) || node.firstChild < 0) {
            return;
        }

        for (std::int32_t child = 0; child < kChildren; ++child) {
            visitNode(node.firstChild + child, visit);
        }
    }

    // Visits the nodes whose content `reaches(box)` accepts and keeps the ids whose bounds `accepts(bounds)` takes.
    template <typename Reaches, typename Accepts> void collect(std::int32_t node, const Reaches& reaches, const Accepts& accepts, std::vector<std::uint64_t>& ids) const;
    void collectAll(std::int32_t node, std::vector<std::uint64_t>& ids) const;
    void collectVisible(std::int32_t node, const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
    void collectCrossed(std::int32_t node, const math::Ray3D& ray, std::size_t limit, std::vector<SpatialRayHit3D>& hits) const;
    void collectNearest(std::int32_t node, math::Vec3 point, std::size_t count, float maxDistance, std::vector<spatial::Neighbor>& neighbors) const;

    Settings settings;
    std::vector<Node> nodes;
    std::vector<std::int32_t> freeBlocks;
    std::unordered_map<std::uint64_t, Entry> entries;
};

} // namespace haylen::spatial3d
