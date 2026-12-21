#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::nodes3d {

// A retained tree of 3D nodes whose local transforms compose into world transforms, so children follow their parents, with visibility and enabled states that subtrees inherit. Only the subtrees under a node that changed compute their world state again, at the first read of world state or at `update`, which spreads large changes over the job system. The hierarchy, names, tags, data, events and components are those of `nodes::NodeTree`.
class NodeTree3D final : public nodes::NodeTree {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    // Updates of at least this many nodes run on the worker pool when `update` has a job system.
    static constexpr std::size_t kParallelNodes = 4096;

    // The floats of one node in `writeTransforms` and `readTransforms`: the position and the rotation as `x`, `y`, `z` and `w`.
    static constexpr std::size_t kTransformFloats = 7;

    explicit NodeTree3D(Passkey) {}
    ~NodeTree3D() override;

    NodeTree3D(const NodeTree3D&) = delete;
    NodeTree3D& operator=(const NodeTree3D&) = delete;

    [[nodiscard]] static std::shared_ptr<NodeTree3D> create();

    [[nodiscard]] nodes::Dimension getDimension() const noexcept override {
        return nodes::Dimension::ThreeD;
    }

    // Adds a node at the root, after the roots the tree has, or under a parent of this tree. Throws `std::length_error` past `kMaxNodes` nodes and `std::invalid_argument` for a rotation without a length.
    Node3D add(const NodeProperties3D& properties);
    Node3D add(const Node3D& parent, const NodeProperties3D& properties);

    // The node queries of `nodes::NodeTree` with 3D handles.
    Node3D clone(const Node3D& source, const Node3D& parent);
    [[nodiscard]] Node3D find(std::string_view path) const;
    [[nodiscard]] std::vector<Node3D> getRoots() const;
    [[nodiscard]] std::vector<Node3D> findTagged(std::string_view tag) const;
    [[nodiscard]] Node3D findByKey(std::uint64_t key) const;

    // Brings the world state of every node whose local state changed, and of its descendants, up to date. With a job system, an update of at least `kParallelNodes` nodes splits the subtrees that changed over the worker pool.
    void update(core::JobSystem* jobs = nullptr);

    // How many nodes the last update that had changes to apply computed again.
    [[nodiscard]] std::size_t getUpdatedCount() const noexcept {
        return updated;
    }

    // Starts or stops keeping the slots of the nodes whose world state an update computed again, which `takeMoved` hands out, for the one part that follows the nodes that move, such as the meshes of the nodes. A tree keeps none unless one part asks, so an update allocates nothing for them.
    void setTrackingMoves(bool value);

    // Moves the slots of the nodes whose world state changed since the last call into the list after what it holds, as `nodes::Node::getIndex` names them. A slot may repeat and may name a node that went since.
    void takeMoved(std::vector<std::uint32_t>& value);

    // Sets the local position and rotation of each node from seven floats of the values, in the order of `kTransformFloats`, which moves many nodes in one call. A rotation is normalized. Throws `std::invalid_argument` unless the values hold seven floats for each node, more being left as they are, and `std::logic_error` for a node that is gone or of another tree, before it moves any node.
    void writeTransforms(std::span<const Node3D> nodes, std::span<const float> values);

    // Copies the world position and rotation of each node into seven floats of the values.
    void readTransforms(std::span<const Node3D> nodes, std::span<float> values);

  protected:
    void resetSlot(std::uint32_t index) override;
    void copySlot(std::uint32_t source, std::uint32_t copy) override;
    void moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) override;
    void markChanged(std::uint32_t index) override;

  private:
    friend class Node3D;

    // The state that an update reads and writes for every node, next to each other.
    struct Slot {
        math::Vec3 position{};
        math::Quat rotation{};
        math::Vec3 scale{1.0F, 1.0F, 1.0F};
        math::Mat4 world{};
        math::Quat worldRotation{};
        math::Vec3 worldScale{1.0F, 1.0F, 1.0F};
        std::uint32_t layers = 1;
        int renderOrder = 0;
        Inheritance3D inheritance{};
        bool visible = true;
        bool worldVisible = true;
        bool worldEnabled = true;
        bool isStatic = false;
        bool frustumCulling = true;

        // The local state changed since the last update, so the subtree of the node computes its world state again.
        bool changed = false;
    };

    // A run of the order that updates as one piece: a whole subtree, whose root takes its parent from outside the run.
    struct Range {
        std::size_t begin = 0;
        std::size_t end = 0;
    };

    // Pieces of at least this many nodes each update as one job.
    static constexpr std::size_t kParallelGrain = 1024;

    // Below one changed node in this many, the update sorts the changed nodes instead of scanning the whole order for them.
    static constexpr std::size_t kScanShare = 32;

    [[nodiscard]] Node3D nodeAt(std::int32_t index) const;
    Node3D insertNode(std::int32_t parent, const NodeProperties3D& properties);
    void setWorldPosition(std::uint32_t index, math::Vec3 value);
    void setWorldRotation(std::uint32_t index, math::Quat value);
    void setWorldScale(std::uint32_t index, math::Vec3 value);

    // Brings the world state of the changed subtrees up to date, on the job system when there is one and the subtrees are large.
    void refresh(core::JobSystem* jobs);

    // Finds the subtrees that hold changes, each from the highest node that changed.
    void collectRanges();

    // Splits the ranges into pieces of at most the grain, updating the root of each range it splits, and gathers the pieces into chunks of about the grain.
    void splitRanges();
    void updateRange(std::size_t begin, std::size_t end) noexcept;
    void updateNode(std::uint32_t index) noexcept;

    std::vector<Slot> slots;

    // The slots that changed since the last update, which may repeat and may name slots that went since, and the places and ranges an update works through.
    std::vector<std::uint32_t> dirty;
    std::vector<std::uint32_t> dirtyPlaces;
    std::vector<Range> ranges;
    std::vector<Range> pieces;
    std::vector<Range> chunks;
    std::size_t updated = 0;
    std::vector<std::uint32_t> moved;
    bool trackingMoves = false;
};

} // namespace haylen::nodes3d
