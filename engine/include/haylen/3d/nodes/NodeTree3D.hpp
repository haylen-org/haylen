#pragma once

#include <array>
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
    static constexpr nodes::Dimension kDimension = nodes::Dimension::ThreeD;

    // The floats of one node in `writeTransforms` and `readTransforms`: the position and the rotation as `x`, `y`, `z` and `w`.
    static constexpr std::size_t kTransformFloats = 7;

    explicit NodeTree3D(Passkey) {}
    ~NodeTree3D() override;

    NodeTree3D(const NodeTree3D&) = delete;
    NodeTree3D& operator=(const NodeTree3D&) = delete;

    [[nodiscard]] static std::shared_ptr<NodeTree3D> create();

    [[nodiscard]] nodes::Dimension getDimension() const noexcept override {
        return kDimension;
    }

    // Adds a node at the root, after the roots the tree has, or under a parent of this tree. Throws `std::length_error` past `kMaxNodes` nodes and `std::invalid_argument` for a rotation without a length.
    Node3D add(const NodeProperties3D& properties);
    Node3D add(const Node3D& parent, const NodeProperties3D& properties);

    // The node queries of `nodes::NodeTree` with 3D handles.
    Node3D clone(const Node3D& source, const Node3D& parent);
    [[nodiscard]] Node3D find(std::string_view path) const;
    [[nodiscard]] std::vector<Node3D> getRoots() const;
    [[nodiscard]] std::vector<Node3D> findTagged(std::string_view tag) const;
    [[nodiscard]] Node3D findByKey(std::uint64_t nodeKey) const;

    // Sets the local position and rotation of each node from seven floats of the values, in the order of `kTransformFloats`, which moves many nodes in one call. A rotation is normalized. Throws `std::invalid_argument` unless the values hold seven floats for each node, more being left as they are, and `std::logic_error` for a node that is gone or of another tree, before it moves any node.
    void writeTransforms(std::span<const Node3D> nodes, std::span<const float> values);

    // Copies the world position and rotation of each node into seven floats of the values.
    void readTransforms(std::span<const Node3D> nodes, std::span<float> values);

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
    bool restoreLocal(std::uint32_t index, std::span<const std::uint32_t> words) noexcept override;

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

    static constexpr std::array<std::string_view, 11> kLocalKeys{"position", "rotation", "scale", "visible", "layers", "static", "frustumCulling", "renderOrder", "inheritPosition", "inheritRotation", "inheritScale"};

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

    // Reads the local state of a description into the properties of a node, with the errors of `checkLocal`.
    [[nodiscard]] static NodeProperties3D readProperties(const core::Json& description, std::string_view path);

    [[nodiscard]] Node3D nodeAt(std::int32_t index) const;
    void setLocal(std::uint32_t index, const NodeProperties3D& properties);
    Node3D insertNode(std::int32_t parent, const NodeProperties3D& properties);
    void setWorldPosition(std::uint32_t index, math::Vec3 value);
    void setWorldRotation(std::uint32_t index, math::Quat value);
    void setWorldScale(std::uint32_t index, math::Vec3 value);

    void updateNode(std::uint32_t index) noexcept;

    std::vector<Slot> slots;
};

} // namespace haylen::nodes3d
