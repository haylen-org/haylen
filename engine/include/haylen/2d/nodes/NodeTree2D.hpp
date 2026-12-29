#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/2d/nodes/NodeProperties2D.hpp"
#include "haylen/2d/nodes/WorldState2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/StepBlend.hpp"

namespace haylen::nodes2d {

// A retained tree of 2D nodes whose local transforms compose into world transforms, so children follow their parents, with colors, visibility, the enabled state and layers that subtrees inherit. The hierarchy, names, tags, data, events, components and the update of world state are those of `nodes::NodeTree`, and what a node shows comes from its components, which `graphics2d::NodeDrawer2D` draws.
class NodeTree2D final : public nodes::NodeTree {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    static constexpr nodes::Dimension kDimension = nodes::Dimension::TwoD;

    // The floats of one node in `writeTransforms` and `readWorldTransforms`: `x`, `y` and the rotation.
    static constexpr std::size_t kTransformFloats = 3;

    explicit NodeTree2D(Passkey);
    ~NodeTree2D() override;

    NodeTree2D(const NodeTree2D&) = delete;
    NodeTree2D& operator=(const NodeTree2D&) = delete;

    [[nodiscard]] static std::shared_ptr<NodeTree2D> create();

    [[nodiscard]] nodes::Dimension getDimension() const noexcept override {
        return kDimension;
    }

    // Adds a node at the root, after the roots the tree has, or under a parent of this tree. Throws `std::length_error` past `kMaxNodes` nodes and `std::invalid_argument` for a number that is not finite.
    Node2D add(const NodeProperties2D& properties);
    Node2D add(const Node2D& parent, const NodeProperties2D& properties);

    // The node queries of `nodes::NodeTree` with 2D handles.
    Node2D clone(const Node2D& source, const Node2D& parent);
    [[nodiscard]] Node2D find(std::string_view path) const;
    [[nodiscard]] std::vector<Node2D> getRoots() const;
    [[nodiscard]] std::vector<Node2D> findTagged(std::string_view tag) const;
    [[nodiscard]] Node2D findByKey(std::uint64_t nodeKey) const;
    [[nodiscard]] Node2D getNodeAt(std::uint32_t index) const;

    // The world state of the node at the slot, as `Node::getIndex` names it, as of the last update, for a part that walks every node through `getOrder`.
    [[nodiscard]] const WorldState2D& getWorldState(std::uint32_t index) const noexcept {
        return slots[index].world;
    }

    // Sets the local position and rotation of each node from three floats of the values, in the order of `kTransformFloats`, which moves many nodes in one call. Throws `std::invalid_argument` unless the values hold three floats for each node, more being left as they are, and for a transform that is not finite, and `std::logic_error` for a node that is gone or of another tree, before it moves any node.
    void writeTransforms(std::span<const Node2D> nodes, std::span<const float> values);

    // Copies the world position and rotation of each node into three floats of the values.
    void readWorldTransforms(std::span<const Node2D> nodes, std::span<float> values);

    void beginStep() override;
    void blendSteps(float share) override;
    [[nodiscard]] bool isBlending() const noexcept override {
        return steps.isBlending();
    }

  protected:
    void resetSlot(std::uint32_t index) override;
    void copySlot(std::uint32_t source, std::uint32_t copy) override;
    void moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) override;
    void updateRange(std::size_t begin, std::size_t end) noexcept override;
    [[nodiscard]] std::span<const std::string_view> getLocalKeys() const noexcept override {
        return kLocalKeys;
    }
    void checkLocal(const core::Json& description, std::string_view path) const override;
    void readLocal(std::uint32_t index, const core::Json& description) override;
    void writeLocal(std::uint32_t index, core::Json& description, const core::Json& base) const override;
    [[nodiscard]] std::size_t getLocalStateSize() const noexcept override {
        return kLocalWords;
    }
    void saveLocal(std::uint32_t index, std::span<std::uint32_t> words) const noexcept override;
    bool restoreLocal(std::uint32_t index, std::span<const std::uint32_t> words) override;

  private:
    friend class Node2D;

    // The words of the local state of one node in a saved state: the position, the rotation, the scale, the color, the layer, the depth, the sort offset and the flags `kVisibleFlag` and `kInterpolateFlag`.
    static constexpr std::size_t kLocalWords = 13;
    static_assert(kLocalWords <= kMaxLocalWords);

    static constexpr std::uint32_t kVisibleFlag = 1U;
    static constexpr std::uint32_t kInterpolateFlag = 2U;

    static constexpr std::array<std::string_view, 11> kLocalKeys{"x", "y", "rotation", "scaleX", "scaleY", "color", "visible", "layer", "depth", "sortOffset", "interpolate"};

    // The state that an update reads and writes for every node, next to each other.
    struct Slot {
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 scale{1.0F, 1.0F};
        math::Color color = math::Color::white();
        int layer = 0;
        float depth = 0.0F;
        float sortOffset = 0.0F;
        bool visible = true;
        bool interpolate = false;
        WorldState2D world{};
    };

    // Reads the local state of a description into the properties of a node, with the errors of `checkLocal`.
    [[nodiscard]] static NodeProperties2D readProperties(const core::Json& description, std::string_view path);

    [[nodiscard]] Node2D nodeAt(std::int32_t index) const;
    Node2D insertNode(std::int32_t parent, const NodeProperties2D& properties);
    void setLocal(std::uint32_t index, const NodeProperties2D& properties);

    // Sets the local state that gives the world state, for a node whose parent is up to date. They throw `std::invalid_argument` under a parent scaled to nothing.
    void setWorldPosition(std::uint32_t index, math::Vec2 value);
    void setWorldRotation(std::uint32_t index, float value);

    // The local placement that keeps the node where it stands in the world under the parent, or at the root for `kNone`, whose world state is up to date.
    [[nodiscard]] NodePlacement2D getPlacementUnder(std::uint32_t index, std::int32_t parent) const;

    // The inverse of the world transform of a parent, or the identity for `kNone`.
    [[nodiscard]] math::Transform2D getInverseOf(std::int32_t parent) const;

    // Refuses the properties of a new node that no node can hold, as `requireFinite` does.
    void requireProperties(const Subject& subject, const NodeProperties2D& properties) const;
    void updateNode(std::uint32_t index) noexcept override;

    // The local placement of the node, and where it draws in the space of its parent.
    [[nodiscard]] NodePlacement2D getPlacement(std::uint32_t index) const noexcept;
    [[nodiscard]] NodePlacement2D getShownPlacement(std::uint32_t index) const noexcept;
    void setInterpolating(std::uint32_t index, bool value);

    std::vector<Slot> slots;

    // Where the nodes that interpolate draw between the fixed steps.
    nodes::StepBlend<NodePlacement2D> steps;
};

} // namespace haylen::nodes2d
