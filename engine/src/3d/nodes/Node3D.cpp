#include "haylen/3d/nodes/Node3D.hpp"

#include <stdexcept>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::nodes3d {

Node3D Node3D::from(const nodes::Node& node) {
    if (!node.isValid()) {
        return {};
    }

    if (node.getTree().getDimension() != nodes::Dimension::ThreeD) {
        throw std::invalid_argument("The node \"" + node.getPath() + "\" is no 3D node.");
    }

    return Node3D{node};
}

void Node3D::describe(core::TypeBuilder<Node3D>& type) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    type.name("Node3D");
    type.validity<&Node3D::isValid>();
    type.property<&Node3D::getKey>("key");
    type.property<&Node3D::getTreeKey>("tree");
    type.property<&Node3D::getName, &Node3D::setName>("name", {.flags = inspected});
    type.property<&Node3D::isEnabled, &Node3D::setEnabled>("enabled", {.flags = inspected});
    type.property<&Node3D::getPosition, &Node3D::setPosition>("position", {.flags = inspected});
    type.property<&Node3D::getRotation, &Node3D::setRotation>("rotation", {.flags = inspected});
    type.property<&Node3D::getScale, &Node3D::setScale>("scale", {.flags = inspected});
    type.property<&Node3D::isVisible, &Node3D::setVisible>("visible", {.flags = inspected});
    type.property<&Node3D::getWorldPosition, &Node3D::setWorldPosition>("worldPosition", {.flags = inspected});
    type.property<&Node3D::getWorldRotation, &Node3D::setWorldRotation>("worldRotation", {.flags = inspected});
    type.property<&Node3D::getWorldScale>("worldScale", {.flags = inspected});
}

std::shared_ptr<NodeTree3D> Node3D::lockTree() const {
    return std::static_pointer_cast<NodeTree3D>(lock());
}

std::shared_ptr<NodeTree3D> Node3D::changeTree() const {
    return std::static_pointer_cast<NodeTree3D>(change());
}

NodeTree3D& Node3D::getTree() const {
    return *lockTree();
}

std::uint64_t Node3D::getTreeKey() const {
    return lockTree()->getKey();
}

math::Vec3 Node3D::getPosition() const {
    return lockTree()->slots[index].position;
}

void Node3D::setPosition(math::Vec3 value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "position", value);
    owner->slots[index].position = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node3D::getX() const {
    return getPosition().x;
}

void Node3D::setX(float value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "x", value);
    owner->slots[index].position.x = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node3D::getY() const {
    return getPosition().y;
}

void Node3D::setY(float value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "y", value);
    owner->slots[index].position.y = value;
    owner->markPlaced({.slot = index, .position = true});
}

float Node3D::getZ() const {
    return getPosition().z;
}

void Node3D::setZ(float value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "z", value);
    owner->slots[index].position.z = value;
    owner->markPlaced({.slot = index, .position = true});
}

math::Quat Node3D::getRotation() const {
    return lockTree()->slots[index].rotation;
}

void Node3D::setRotation(math::Quat value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireRotation({.node = static_cast<std::int32_t>(index)}, "rotation", value);
    owner->slots[index].rotation = value.getNormalized();
    owner->markPlaced({.slot = index, .rotation = true});
}

math::Vec3 Node3D::getScale() const {
    return lockTree()->slots[index].scale;
}

void Node3D::setScale(math::Vec3 value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requireFinite({.node = static_cast<std::int32_t>(index)}, "scale", value);
    owner->slots[index].scale = value;
    owner->markChanged(index);
}

math::Transform3D Node3D::getTransform() const {
    const std::shared_ptr<NodeTree3D> owner = lockTree();
    const NodeTree3D::Slot& slot = owner->slots[index];
    return {.position = slot.position, .rotation = slot.rotation, .scale = slot.scale};
}

void Node3D::setTransform(const math::Transform3D& value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->requirePlacement({.node = static_cast<std::int32_t>(index)}, value);
    NodeTree3D::Slot& slot = owner->slots[index];
    slot.position = value.position;
    slot.rotation = value.rotation.getNormalized();
    slot.scale = value.scale;
    owner->markChanged(index);
}

bool Node3D::isVisible() const {
    return lockTree()->slots[index].visible;
}

void Node3D::setVisible(bool value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->slots[index].visible = value;
    owner->markChanged(index);
}

std::uint32_t Node3D::getLayers() const {
    return lockTree()->slots[index].layers;
}

void Node3D::setLayers(std::uint32_t value) {
    changeTree()->slots[index].layers = value;
}

bool Node3D::isStatic() const {
    return lockTree()->slots[index].isStatic;
}

void Node3D::setStatic(bool value) {
    changeTree()->slots[index].isStatic = value;
}

bool Node3D::hasFrustumCulling() const {
    return lockTree()->slots[index].frustumCulling;
}

void Node3D::setFrustumCulling(bool value) {
    changeTree()->slots[index].frustumCulling = value;
}

int Node3D::getRenderOrder() const {
    return lockTree()->slots[index].renderOrder;
}

void Node3D::setRenderOrder(int value) {
    changeTree()->slots[index].renderOrder = value;
}

Inheritance3D Node3D::getInheritance() const {
    return lockTree()->slots[index].inheritance;
}

void Node3D::setInheritance(Inheritance3D value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->slots[index].inheritance = value;
    owner->markChanged(index);
}

bool Node3D::isInterpolating() const {
    return lockTree()->slots[index].interpolate;
}

void Node3D::setInterpolating(bool value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->setInterpolating(index, value);
    owner->markChanged(index);
}

void Node3D::resetInterpolation() {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->steps.settle(index);
    owner->markChanged(index);
}

Node3D Node3D::getParent() const {
    return Node3D{Node::getParent()};
}

std::vector<Node3D> Node3D::getChildren() const {
    std::vector<Node3D> children;
    for (const nodes::Node& child : Node::getChildren()) {
        children.push_back(Node3D{child});
    }

    return children;
}

Node3D Node3D::add(const NodeProperties3D& properties) const {
    return lockTree()->add(*this, properties);
}

Node3D Node3D::clone() const {
    return lockTree()->clone(*this, getParent());
}

Node3D Node3D::find(std::string_view path) const {
    return Node3D{Node::find(path)};
}

math::Mat4 Node3D::getWorldMatrix() const {
    const std::shared_ptr<NodeTree3D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].world;
}

math::Vec3 Node3D::getWorldPosition() const {
    return getWorldMatrix().getTranslation();
}

void Node3D::setWorldPosition(math::Vec3 value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->refreshNode(index);
    owner->setWorldPosition(index, value);
}

math::Quat Node3D::getWorldRotation() const {
    const std::shared_ptr<NodeTree3D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].worldRotation;
}

void Node3D::setWorldRotation(math::Quat value) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->refreshNode(index);
    owner->setWorldRotation(index, value);
}

math::Vec3 Node3D::getWorldScale() const {
    const std::shared_ptr<NodeTree3D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].worldScale;
}

bool Node3D::isWorldVisible() const {
    const std::shared_ptr<NodeTree3D> owner = lockTree();
    owner->refreshNode(index);
    return owner->slots[index].worldVisible;
}

math::Vec3 Node3D::toWorld(math::Vec3 point) const {
    return getWorldMatrix().apply(point);
}

math::Vec3 Node3D::toLocal(math::Vec3 point) const {
    const math::Mat4 world = getWorldMatrix();
    if (!world.isInvertible()) {
        throw std::invalid_argument("A node scaled to nothing has no local space to convert a point into.");
    }

    return world.getAffineInverse().apply(point);
}

void Node3D::lookAt(math::Vec3 target, math::Vec3 up) {
    const std::shared_ptr<NodeTree3D> owner = changeTree();
    owner->refreshNode(index);

    // A world position carries the rounding of the matrices of the chain, so a target counts as the place of the node within the tolerance of `Vec3::approximately`, the same on every machine.
    const math::Vec3 position = owner->slots[index].world.getTranslation();
    if (math::Vec3::approximately(target, position)) {
        throw std::invalid_argument("A node cannot look at a target at its own place in the world. Give it a target away from the node.");
    }

    owner->setWorldRotation(index, math::Quat::lookRotation(target - position, up));
}

} // namespace haylen::nodes3d
