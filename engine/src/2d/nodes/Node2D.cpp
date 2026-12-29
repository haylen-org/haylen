#include "haylen/2d/nodes/Node2D.hpp"

#include <stdexcept>

#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::nodes2d {

Node2D Node2D::from(const nodes::Node& node) {
    if (!node.isValid()) {
        return {};
    }

    if (node.getTree().getDimension() != nodes::Dimension::TwoD) {
        throw std::invalid_argument("The node \"" + node.getPath() + "\" is no 2D node.");
    }

    return Node2D{node};
}

void Node2D::describe(core::TypeBuilder<Node2D>& type) {
    type.name("Node2D");
    type.validity<&Node2D::isValid>();
    type.property<&Node2D::getKey>("key");
    type.property<&Node2D::getTreeKey>("tree");
    type.property<&Node2D::getName, &Node2D::setName>("name");
    type.property<&Node2D::isEnabled, &Node2D::setEnabled>("enabled");
    type.property<&Node2D::getPosition, &Node2D::setPosition>("position");
    type.property<&Node2D::getRotation, &Node2D::setRotation>("rotation");
    type.property<&Node2D::getScale, &Node2D::setScale>("scale");
    type.property<&Node2D::getColor, &Node2D::setColor>("color");
    type.property<&Node2D::isVisible, &Node2D::setVisible>("visible");
    type.property<&Node2D::getLayer, &Node2D::setLayer>("layer");
    type.property<&Node2D::getDepth, &Node2D::setDepth>("depth");
    type.property<&Node2D::getSortOffset, &Node2D::setSortOffset>("sortOffset");
    type.property<&Node2D::getWorldPosition, &Node2D::setWorldPosition>("worldPosition");
    type.property<&Node2D::getWorldRotation, &Node2D::setWorldRotation>("worldRotation");
    type.property<&Node2D::getWorldScale>("worldScale");
}

std::shared_ptr<NodeTree2D> Node2D::lockTree() const {
    return std::static_pointer_cast<NodeTree2D>(lock());
}

std::shared_ptr<NodeTree2D> Node2D::changeTree() const {
    return std::static_pointer_cast<NodeTree2D>(change());
}

NodeTree2D& Node2D::getTree() const {
    return *lockTree();
}

std::uint64_t Node2D::getTreeKey() const {
    return lockTree()->getKey();
}

math::Vec2 Node2D::getPosition() const {
    return lockTree()->slots[index].position;
}

void Node2D::setPosition(math::Vec2 value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "position", value);
    owner->slots[index].position = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node2D::getX() const {
    return lockTree()->slots[index].position.x;
}

void Node2D::setX(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "x", value);
    owner->slots[index].position.x = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node2D::getY() const {
    return lockTree()->slots[index].position.y;
}

void Node2D::setY(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "y", value);
    owner->slots[index].position.y = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node2D::getRotation() const {
    return lockTree()->slots[index].rotation;
}

void Node2D::setRotation(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "rotation", value);
    owner->slots[index].rotation = value;
    owner->markPlaced({.slot = index, .rotation = true});
}

math::Vec2 Node2D::getScale() const {
    return lockTree()->slots[index].scale;
}

void Node2D::setScale(math::Vec2 value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "scale", value);
    owner->slots[index].scale = value;
    owner->markChanged(index);
}

float Node2D::getScaleX() const {
    return lockTree()->slots[index].scale.x;
}

void Node2D::setScaleX(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "scaleX", value);
    owner->slots[index].scale.x = value;
    owner->markChanged(index);
}

float Node2D::getScaleY() const {
    return lockTree()->slots[index].scale.y;
}

void Node2D::setScaleY(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "scaleY", value);
    owner->slots[index].scale.y = value;
    owner->markChanged(index);
}

math::Color Node2D::getColor() const {
    return lockTree()->slots[index].color;
}

void Node2D::setColor(math::Color value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "color", value);
    owner->slots[index].color = value;
    owner->markChanged(index);
}

bool Node2D::isVisible() const {
    return lockTree()->slots[index].visible;
}

void Node2D::setVisible(bool value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->slots[index].visible = value;
    owner->markChanged(index);
}

int Node2D::getLayer() const {
    return lockTree()->slots[index].layer;
}

void Node2D::setLayer(int value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->slots[index].layer = value;
    owner->markChanged(index);
}

float Node2D::getDepth() const {
    return lockTree()->slots[index].depth;
}

void Node2D::setDepth(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "depth", value);
    owner->slots[index].depth = value;
    owner->markChanged(index);
}

float Node2D::getSortOffset() const {
    return lockTree()->slots[index].sortOffset;
}

void Node2D::setSortOffset(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "sortOffset", value);
    owner->slots[index].sortOffset = value;
    owner->markChanged(index);
}

bool Node2D::isInterpolating() const {
    return lockTree()->slots[index].interpolate;
}

void Node2D::setInterpolating(bool value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->setInterpolating(index, value);
    owner->markChanged(index);
}

void Node2D::resetInterpolation() {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->steps.settle(index);
    owner->markChanged(index);
}

Node2D Node2D::getParent() const {
    return Node2D{Node::getParent()};
}

std::vector<Node2D> Node2D::getChildren() const {
    std::vector<Node2D> children;
    for (const nodes::Node& child : Node::getChildren()) {
        children.push_back(Node2D{child});
    }

    return children;
}

Node2D Node2D::find(std::string_view path) const {
    return Node2D{Node::find(path)};
}

Node2D Node2D::add(const NodeProperties2D& properties) const {
    return lockTree()->add(*this, properties);
}

Node2D Node2D::clone() const {
    return lockTree()->clone(*this, getParent());
}

math::Transform2D Node2D::getWorldTransform() const {
    const std::shared_ptr<NodeTree2D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].world.transform;
}

math::Vec2 Node2D::getWorldPosition() const {
    return getWorldTransform().getTranslation();
}

void Node2D::setWorldPosition(math::Vec2 value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->refreshNode(index);
    owner->setWorldPosition(index, value);
}

float Node2D::getWorldRotation() const {
    return NodePlacement2D::of(getWorldTransform()).rotation;
}

void Node2D::setWorldRotation(float value) {
    const std::shared_ptr<NodeTree2D> owner = changeTree();
    owner->refreshNode(index);
    owner->setWorldRotation(index, value);
}

math::Vec2 Node2D::getWorldScale() const {
    return NodePlacement2D::of(getWorldTransform()).scale;
}

math::Color Node2D::getWorldColor() const {
    const std::shared_ptr<NodeTree2D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].world.color;
}

int Node2D::getWorldLayer() const {
    const std::shared_ptr<NodeTree2D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].world.layer;
}

bool Node2D::isWorldVisible() const {
    const std::shared_ptr<NodeTree2D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].world.visible;
}

math::Vec2 Node2D::toWorld(math::Vec2 point) const {
    return getWorldTransform().apply(point);
}

math::Vec2 Node2D::toLocal(math::Vec2 point) const {
    const math::Transform2D world = getWorldTransform();
    if (!world.isInvertible()) {
        throw std::invalid_argument("A node scaled to nothing has no local space to convert a point into.");
    }

    return world.getInverse().apply(point);
}

} // namespace haylen::nodes2d
