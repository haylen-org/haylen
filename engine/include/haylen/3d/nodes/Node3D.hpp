#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Inheritance3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::nodes3d {

class NodeTree3D;
struct NodeProperties3D;

// Handle to a node of a 3D tree, with the transform of 3D next to what `nodes::Node` gives every node. The world state that a handle reads is always current: a read first brings the subtrees that changed since the last read up to date.
class Node3D final : public nodes::Node {
  public:
    Node3D() = default;

    // Returns the 3D handle of a node of a 3D tree, or an invalid handle for an invalid node. Throws `std::invalid_argument` for a node of another dimension.
    [[nodiscard]] static Node3D from(const nodes::Node& node);

    // Describes the handle to the type registry as the type `Node3D` with its keys, its name, whether it is on and its transform and visibility as properties, through which the component types of plugins move their nodes.
    static void describe(core::TypeBuilder<Node3D>& type);

    [[nodiscard]] NodeTree3D& getTree() const;

    // The key of the tree, `nodes::NodeTree::getKey`.
    [[nodiscard]] std::uint64_t getTreeKey() const;

    // The local transform in meters, relative to the parent by the parts the node inherits. A rotation is normalized as it is set. A rotation without a length and a number that is not finite throw `std::invalid_argument` with a sentence that names the node and the property, here and in the world state below, so a wrong value never reaches a later stage of the frame.
    [[nodiscard]] math::Vec3 getPosition() const;
    void setPosition(math::Vec3 value);
    [[nodiscard]] float getX() const;
    void setX(float value);
    [[nodiscard]] float getY() const;
    void setY(float value);
    [[nodiscard]] float getZ() const;
    void setZ(float value);
    [[nodiscard]] math::Quat getRotation() const;
    void setRotation(math::Quat value);
    [[nodiscard]] math::Vec3 getScale() const;
    void setScale(math::Vec3 value);
    [[nodiscard]] math::Transform3D getTransform() const;
    void setTransform(const math::Transform3D& value);

    [[nodiscard]] bool isVisible() const;
    void setVisible(bool value);
    [[nodiscard]] std::uint32_t getLayers() const;
    void setLayers(std::uint32_t value);
    [[nodiscard]] bool isStatic() const;
    void setStatic(bool value);
    [[nodiscard]] bool hasFrustumCulling() const;
    void setFrustumCulling(bool value);
    [[nodiscard]] int getRenderOrder() const;
    void setRenderOrder(int value);
    [[nodiscard]] Inheritance3D getInheritance() const;
    void setInheritance(Inheritance3D value);

    // Whether the frames draw the node between where the last fixed step found it and where it left it, by the time that passed since, so a node that `fixedUpdate` moves is smooth at any frame rate, at most one step behind. The local transform always holds what the step gave it, the world state holds where the node draws outside the steps, and a part that something changes between the steps shows at once.
    [[nodiscard]] bool isInterpolating() const;
    void setInterpolating(bool value);

    // Draws the node where it stands until the next step begins, for a node that a step puts somewhere else instead of moving it there.
    void resetInterpolation();

    // The hierarchy of `nodes::Node` with 3D handles. A node that moves with `keepWorld` keeps its world position, rotation and scale.
    [[nodiscard]] Node3D getParent() const;
    [[nodiscard]] std::vector<Node3D> getChildren() const;
    [[nodiscard]] Node3D find(std::string_view path) const;

    // Adds a child after the children the node has.
    Node3D add(const NodeProperties3D& properties) const;

    // Copies the node and its descendants under the same parent, after its siblings, as `NodeTree3D::clone` does.
    Node3D clone() const;

    // The world matrix places the node exactly, with the shear that a parent scaled differently on each axis gives a turned child. The world rotation and scale combine the rotations and the scales of the chain the node inherits and leave that shear out. Setting the world position or rotation sets the local part that gives it, which throws `std::invalid_argument` under a parent scaled to nothing.
    [[nodiscard]] math::Mat4 getWorldMatrix() const;
    [[nodiscard]] math::Vec3 getWorldPosition() const;
    void setWorldPosition(math::Vec3 value);
    [[nodiscard]] math::Quat getWorldRotation() const;
    void setWorldRotation(math::Quat value);
    [[nodiscard]] math::Vec3 getWorldScale() const;

    // Whether the node and every ancestor are visible and enabled.
    [[nodiscard]] bool isWorldVisible() const;

    // Converts points between the space of the node and the world through the world matrix. Converting into a node scaled to nothing throws `std::invalid_argument`.
    [[nodiscard]] math::Vec3 toWorld(math::Vec3 point) const;
    [[nodiscard]] math::Vec3 toLocal(math::Vec3 point) const;

    // Turns the node in the world so its forward axis, negative `z`, points at the target, with its up axis as close to `up` as it can. Throws `std::invalid_argument` for a target at the place of the node, within the tolerance of `Vec3::approximately`, or straight along `up` from it.
    void lookAt(math::Vec3 target, math::Vec3 up = math::Vec3::up());

  private:
    friend class NodeTree3D;

    explicit Node3D(const nodes::Node& node) noexcept : nodes::Node(node) {}

    // Returns the 3D tree with the node checked, which stays alive while the result lives.
    [[nodiscard]] std::shared_ptr<NodeTree3D> lockTree() const;

    // Returns the 3D tree as `lockTree` does for a call that changes the node, and throws `std::logic_error` first when another thread than the one of the frames makes it.
    [[nodiscard]] std::shared_ptr<NodeTree3D> changeTree() const;
};

} // namespace haylen::nodes3d
