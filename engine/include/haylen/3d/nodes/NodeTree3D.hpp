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

namespace haylen::nodes3d {

// A retained tree of 3D nodes whose local transforms compose into world transforms, so children follow their parents, with visibility and enabled states that subtrees inherit. The hierarchy, names, tags, data, events, components and the update of world state are those of `nodes::NodeTree`.
class NodeTree3D final : public nodes::NodeTree {
    struct Passkey {
        explicit Passkey() = default;
    };

  public:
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

    // Sets the local position and rotation of each node from seven floats of the values, in the order of `kTransformFloats`, which moves many nodes in one call. A rotation is normalized. Throws `std::invalid_argument` unless the values hold seven floats for each node, more being left as they are, and `std::logic_error` for a node that is gone or of another tree, before it moves any node.
    void writeTransforms(std::span<const Node3D> nodes, std::span<const float> values);

    // Copies the world position and rotation of each node into seven floats of the values.
    void readTransforms(std::span<const Node3D> nodes, std::span<float> values);

  protected:
    void resetSlot(std::uint32_t index) override;
    void copySlot(std::uint32_t source, std::uint32_t copy) override;
    void moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) override;
    void updateRange(std::size_t begin, std::size_t end) noexcept override;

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
    };

    [[nodiscard]] Node3D nodeAt(std::int32_t index) const;
    Node3D insertNode(std::int32_t parent, const NodeProperties3D& properties);
    void setWorldPosition(std::uint32_t index, math::Vec3 value);
    void setWorldRotation(std::uint32_t index, math::Quat value);
    void setWorldScale(std::uint32_t index, math::Vec3 value);

    void updateNode(std::uint32_t index) noexcept;

    std::vector<Slot> slots;
};

} // namespace haylen::nodes3d
