#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::nodes2d {

class NodeTree2D;
struct NodeProperties2D;

// Handle to a node of a 2D tree, with the transform, color, layer and visibility of 2D next to what `nodes::Node` gives every node. The world state that a handle reads is always current: a read first brings the subtrees that changed since the last read up to date.
class Node2D final : public nodes::Node {
  public:
    Node2D() = default;

    // Returns the 2D handle of a node of a 2D tree, or an invalid handle for an invalid node. Throws `std::invalid_argument` for a node of another dimension.
    [[nodiscard]] static Node2D from(const nodes::Node& node);

    // Describes the handle to the type registry as the type `Node2D` with its key, the key of its tree, its name, whether it is on and its transform, color, visibility and order as properties, through which the component types of plugins move their nodes.
    static void describe(core::TypeBuilder<Node2D>& type);

    [[nodiscard]] NodeTree2D& getTree() const;

    // The key of the tree, `nodes::NodeTree::getKey`.
    [[nodiscard]] std::uint64_t getTreeKey() const;

    // The local transform, relative to the parent, with the rotation in radians. A number or a color that is not finite throws `std::invalid_argument` with a sentence that names the node and the property, in every setter of the node, so a wrong value never reaches a later stage of the frame.
    [[nodiscard]] math::Vec2 getPosition() const;
    void setPosition(math::Vec2 value);
    [[nodiscard]] float getX() const;
    void setX(float value);
    [[nodiscard]] float getY() const;
    void setY(float value);
    [[nodiscard]] float getRotation() const;
    void setRotation(float value);
    [[nodiscard]] math::Vec2 getScale() const;
    void setScale(math::Vec2 value);
    [[nodiscard]] float getScaleX() const;
    void setScaleX(float value);
    [[nodiscard]] float getScaleY() const;
    void setScaleY(float value);

    [[nodiscard]] math::Color getColor() const;
    void setColor(math::Color value);
    [[nodiscard]] bool isVisible() const;
    void setVisible(bool value);
    [[nodiscard]] int getLayer() const;
    void setLayer(int value);
    [[nodiscard]] float getDepth() const;
    void setDepth(float value);
    [[nodiscard]] float getSortOffset() const;
    void setSortOffset(float value);

    // Whether the frames draw the node between where the last fixed step found it and where it left it, by the time that passed since, so a node that `fixedUpdate` moves is smooth at any frame rate, at most one step behind. The local transform always holds what the step gave it, the world state holds where the node draws outside the steps, and a part that something changes between the steps shows at once.
    [[nodiscard]] bool isInterpolating() const;
    void setInterpolating(bool value);

    // Draws the node where it stands until the next step begins, for a node that a step puts somewhere else instead of moving it there.
    void resetInterpolation();

    // The hierarchy of `nodes::Node` with 2D handles. A node that moves with `keepWorld` keeps its world position, rotation and scale.
    [[nodiscard]] Node2D getParent() const;
    [[nodiscard]] std::vector<Node2D> getChildren() const;
    [[nodiscard]] Node2D find(std::string_view path) const;

    // Adds a child after the children the node has.
    Node2D add(const NodeProperties2D& properties) const;

    // Copies the node and its descendants under the same parent, after its siblings, as `NodeTree2D::clone` does.
    Node2D clone() const;

    // The world transform places the node exactly, with the shear that a parent scaled differently on each axis gives a turned child. The world position, rotation and scale read that transform without its shear. Setting the world position or rotation sets the local part that gives it and leaves the others as they are, which throws `std::invalid_argument` under a parent scaled to nothing.
    [[nodiscard]] math::Transform2D getWorldTransform() const;
    [[nodiscard]] math::Vec2 getWorldPosition() const;
    void setWorldPosition(math::Vec2 value);
    [[nodiscard]] float getWorldRotation() const;
    void setWorldRotation(float value);
    [[nodiscard]] math::Vec2 getWorldScale() const;
    [[nodiscard]] math::Color getWorldColor() const;
    [[nodiscard]] int getWorldLayer() const;

    // Whether the node and every ancestor are visible and enabled.
    [[nodiscard]] bool isWorldVisible() const;

    // Converts points between the space of the node and the world through the world transform. Converting into a node scaled to nothing throws `std::invalid_argument`.
    [[nodiscard]] math::Vec2 toWorld(math::Vec2 point) const;
    [[nodiscard]] math::Vec2 toLocal(math::Vec2 point) const;

  private:
    friend class NodeTree2D;

    explicit Node2D(const nodes::Node& node) noexcept : nodes::Node(node) {}

    // Returns the 2D tree with the node checked, which stays alive while the result lives.
    [[nodiscard]] std::shared_ptr<NodeTree2D> lockTree() const;

    // Returns the 2D tree as `lockTree` does for a call that changes the node, and throws `std::logic_error` first when another thread than the one of the frames makes it.
    [[nodiscard]] std::shared_ptr<NodeTree2D> changeTree() const;
};

} // namespace haylen::nodes2d
