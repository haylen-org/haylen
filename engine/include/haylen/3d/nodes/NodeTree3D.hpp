#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/OriginFollow3D.hpp"
#include "haylen/3d/nodes/OriginShift3D.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/StepBlend.hpp"

namespace haylen::nodes3d {

// A retained tree of 3D nodes whose local transforms compose into world transforms, so children follow their parents, with visibility and enabled states that subtrees inherit. The hierarchy, names, tags, data, events, components and the update of world state are those of `nodes::NodeTree`.
//
// The positions of the tree are floats around its origin, a point of the world in 64 bits, which starts at zero and which a world of many kilometers keeps near its camera, so nothing shakes far from zero. The origin moves with everything that stands in the tree: the nodes, the physics world, the render world, the sounds and whatever listens to `originShifted`.
class NodeTree3D final : public nodes::NodeTree {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
    static constexpr nodes::Dimension kDimension = nodes::Dimension::ThreeD;

    // The floats of one node in `writeTransforms` and `readWorldTransforms`: the position and the rotation as `x`, `y`, `z` and `w`.
    static constexpr std::size_t kTransformFloats = 7;

    explicit NodeTree3D(Passkey);
    ~NodeTree3D() override;

    NodeTree3D(const NodeTree3D&) = delete;
    NodeTree3D& operator=(const NodeTree3D&) = delete;

    [[nodiscard]] static std::shared_ptr<NodeTree3D> create();

    [[nodiscard]] nodes::Dimension getDimension() const noexcept override {
        return kDimension;
    }

    // Adds a node at the root, after the roots the tree has, or under a parent of this tree. Throws `std::length_error` past `kMaxNodes` nodes and `std::invalid_argument` for a transform that a node refuses, as `Node3D` tells.
    Node3D add(const NodeProperties3D& properties);
    Node3D add(const Node3D& parent, const NodeProperties3D& properties);

    // The node queries of `nodes::NodeTree` with 3D handles.
    Node3D clone(const Node3D& source, const Node3D& parent);
    [[nodiscard]] Node3D find(std::string_view path) const;
    [[nodiscard]] std::vector<Node3D> getRoots() const;
    [[nodiscard]] std::vector<Node3D> findTagged(std::string_view tag) const;
    [[nodiscard]] Node3D findByKey(std::uint64_t nodeKey) const;

    // Sets the local position and rotation of each node from seven floats of the values, in the order of `kTransformFloats`, which moves many nodes in one call. A rotation is normalized. Throws `std::invalid_argument` unless the values hold seven floats for each node, more being left as they are, and for a transform that a node refuses, and `std::logic_error` for a node that is gone or of another tree, before it moves any node.
    void writeTransforms(std::span<const Node3D> nodes, std::span<const float> values);

    // Copies the world position and rotation of each node into seven floats of the values.
    void readWorldTransforms(std::span<const Node3D> nodes, std::span<float> values);

    // Keeps the origin where it is while it lives, such as while the components of the tree run, so no position that a run read changes under it. The reason completes the sentence of the failure of a shift, such as `its components run`, and the tree and the reason outlive it.
    class HeldOrigin final {
      public:
        HeldOrigin(NodeTree3D& tree, std::string_view reason) noexcept : nodes(tree), previous(std::exchange(tree.originHold, reason)) {}
        ~HeldOrigin() {
            nodes.originHold = previous;
        }

        HeldOrigin(const HeldOrigin&) = delete;
        HeldOrigin& operator=(const HeldOrigin&) = delete;

      private:
        NodeTree3D& nodes;
        std::string_view previous;
    };

    // The point of the world that the zero of the tree stands for.
    [[nodiscard]] math::DVec3 getOrigin() const noexcept {
        return origin;
    }

    // Converts between a position in the space of the tree, as `Node3D::getWorldPosition` gives it, and its place in the world, which no move of the origin changes and which a save or a message to another player holds.
    [[nodiscard]] math::DVec3 toGlobal(math::Vec3 position) const noexcept {
        return origin + math::DVec3::fromVec3(position);
    }
    [[nodiscard]] math::Vec3 toLocal(math::DVec3 place) const noexcept {
        return (place - origin).toVec3();
    }

    // Moves the origin by the offset, so every position in the tree is smaller by it while everything keeps its place in the world, then tells `originShifted`. Throws `std::invalid_argument` for an offset that is not finite, and `std::logic_error` before it moves anything while the components of the tree run, inside a step of its physics world and from a listener of the move itself, which code of a scene, a timer and a listener of any other event are free of.
    void shiftOrigin(math::DVec3 offset);

    // Keeps the origin near the node from now on: `followNode` moves it by whole steps once the node is farther away than the distance. While the node is gone the origin stays, and it follows on once a saved state brings the node back. Throws `std::logic_error` for a node that is gone or of another tree and `std::invalid_argument` for a step that is not above zero or a distance under a step.
    void followOrigin(const Node3D& node, const OriginFollow3D& follow);
    void stopFollowingOrigin() noexcept;

    // The node that the origin follows, or an invalid one, and how it follows it.
    [[nodiscard]] Node3D getFollowedNode() const {
        return followed != 0 ? findByKey(followed) : Node3D{};
    }
    [[nodiscard]] const OriginFollow3D& getOriginFollow() const noexcept {
        return follow;
    }

    // Moves the origin near the node that it follows when the node went too far, as `NodesPlugin` does for the trees that run at the start of every fixed step.
    void followNode();

    // Emits before the origin moves, so a listener that cannot move now, such as a physics world inside its step, refuses the move by throwing `std::logic_error`.
    core::Signal<> originShifting;

    // Emits every move of the origin once the nodes have their new positions, before `NodesPlugin` publishes it as the event `OriginShifted`. The parts of the engine that hold positions of the tree listen here at the priorities of `kPhysicsPriority` and the rest.
    core::Signal<const OriginShift3D&> originShifted;

    // The order in which what follows the tree hears a move: the nodes that hold cells of the world, the physics world, the render world, the other parts of the engine and the event of the app.
    static constexpr int kCellsPriority = 4000;
    static constexpr int kPhysicsPriority = 3000;
    static constexpr int kRenderPriority = 2000;
    static constexpr int kPartPriority = 1000;
    static constexpr int kPublishPriority = -1000;

    void beginStep() override;
    void blendSteps(float share) override;
    [[nodiscard]] bool isBlending() const noexcept override {
        return steps.isBlending();
    }

  protected:
    [[nodiscard]] math::DVec3 getSpaceOrigin() const noexcept override {
        return origin;
    }
    void moveFromOrigin(std::uint32_t index, const math::DVec3& asked) override;
    void saveTree(State& state) const override;
    void restoreTree(const State& state) override;
    void mixTree(core::Fnv1a<std::uint64_t>& hash) const noexcept override;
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
    friend class Node3D;

    // The words of the local state of one node in a saved state: the position, the rotation, the scale, the layers, the render order and the flags of `kVisibleFlag` and the rest.
    static constexpr std::size_t kLocalWords = 13;
    static_assert(kLocalWords <= kMaxLocalWords);

    static constexpr std::uint32_t kVisibleFlag = 1U;
    static constexpr std::uint32_t kStaticFlag = 2U;
    static constexpr std::uint32_t kFrustumCullingFlag = 4U;
    static constexpr std::uint32_t kInheritPositionFlag = 8U;
    static constexpr std::uint32_t kInheritRotationFlag = 16U;
    static constexpr std::uint32_t kInheritScaleFlag = 32U;
    static constexpr std::uint32_t kInterpolateFlag = 64U;

    static constexpr std::array<std::string_view, 12> kLocalKeys{"position", "rotation", "scale", "visible", "layers", "static", "frustumCulling", "renderOrder", "inheritPosition", "inheritRotation", "inheritScale", "interpolate"};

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
        bool interpolate = false;
    };

    // Reads the local state of a description into the properties of a node, with the errors of `checkLocal`.
    [[nodiscard]] static NodeProperties3D readProperties(const core::Json& description, std::string_view path);

    // Refuse a rotation without a length and a placement that no node can hold, as `requireFinite` does.
    void requireRotation(const Subject& subject, std::string_view property, const math::Quat& value) const;
    void requirePlacement(const Subject& subject, const math::Transform3D& value) const;

    [[nodiscard]] Node3D nodeAt(std::int32_t index) const;
    void setLocal(std::uint32_t index, const NodeProperties3D& properties);
    Node3D insertNode(std::int32_t parent, const NodeProperties3D& properties);
    void setWorldPosition(std::uint32_t index, math::Vec3 value);
    void setWorldRotation(std::uint32_t index, math::Quat value);
    void setWorldScale(std::uint32_t index, math::Vec3 value);

    void updateNode(std::uint32_t index) noexcept override;

    // Keeps the rotation and the scale of a node in the world with its mirrors folded onto x, so the rotation shows where the node faces.
    static void placeInWorld(Slot& slot, const math::Transform3D& placed) noexcept;

    // Under a parent that a negative scale mirrors, a turn runs the other way in the world, and turning it back takes the same change.
    [[nodiscard]] math::Quat mirrorUnder(std::uint32_t index, math::Quat rotation) const noexcept;

    // The local placement of the node, and where it draws in the space of its parent.
    [[nodiscard]] math::Transform3D getPlacement(std::uint32_t index) const noexcept;
    [[nodiscard]] math::Transform3D getShownPlacement(std::uint32_t index) const noexcept;
    void setInterpolating(std::uint32_t index, bool value);

    // Whether the local position of the node is a position in the space of the tree.
    [[nodiscard]] bool isPlaced(std::uint32_t index) const noexcept {
        return parents[index] == kNone || !slots[index].inheritance.position;
    }
    void movePlaced(std::uint32_t index, const math::DVec3& offset);

    // Tells what follows the tree of a move, during which no other move starts.
    void announceOrigin(const OriginShift3D& shift);

    std::vector<Slot> slots;

    // Where the nodes that interpolate draw between the fixed steps.
    nodes::StepBlend<math::Transform3D> steps;
    math::DVec3 origin;

    // The key of the node that the origin follows, or 0 for none, and how it follows it.
    std::uint64_t followed = 0;
    OriginFollow3D follow;

    // Why the origin cannot move now, or empty while it can.
    std::string_view originHold;
};

} // namespace haylen::nodes3d
