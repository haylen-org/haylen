#include "haylen/2d/nodes/Node2D.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body.hpp"

namespace haylen::nodes2d {

bool Node2D::isValid() const noexcept {
    const std::shared_ptr<NodeTree2D> owner = tree.lock();
    return owner && index < owner->slots.size() && owner->slots[index].alive && owner->details[index].generation == generation;
}

std::shared_ptr<NodeTree2D> Node2D::lock() const {
    std::shared_ptr<NodeTree2D> owner = tree.lock();
    if (!owner) {
        throw std::logic_error("The tree of the node is gone.");
    }

    (void)owner->check(*this);
    return owner;
}

NodeTree2D& Node2D::getTree() const {
    return *lock();
}

const std::string& Node2D::getName() const {
    return lock()->details[index].name;
}

void Node2D::setName(std::string value) {
    lock()->details[index].name = std::move(value);
}

math::Vec2 Node2D::getPosition() const {
    return lock()->slots[index].position;
}

void Node2D::setPosition(math::Vec2 value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].position = value;
    owner->touch(index);
}

float Node2D::getX() const {
    return getPosition().x;
}

void Node2D::setX(float value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].position.x = value;
    owner->touch(index);
}

float Node2D::getY() const {
    return getPosition().y;
}

void Node2D::setY(float value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].position.y = value;
    owner->touch(index);
}

float Node2D::getRotation() const {
    return lock()->slots[index].rotation;
}

void Node2D::setRotation(float value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].rotation = value;
    owner->touch(index);
}

math::Vec2 Node2D::getScale() const {
    return lock()->slots[index].scale;
}

void Node2D::setScale(math::Vec2 value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].scale = value;
    owner->touch(index);
}

float Node2D::getScaleX() const {
    return getScale().x;
}

void Node2D::setScaleX(float value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].scale.x = value;
    owner->touch(index);
}

float Node2D::getScaleY() const {
    return getScale().y;
}

void Node2D::setScaleY(float value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].scale.y = value;
    owner->touch(index);
}

math::Color Node2D::getColor() const {
    return lock()->slots[index].color;
}

void Node2D::setColor(math::Color value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].color = value;
    owner->touch(index);
}

bool Node2D::isVisible() const {
    return lock()->slots[index].visible;
}

void Node2D::setVisible(bool value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].visible = value;
    owner->touch(index);
}

int Node2D::getLayer() const {
    return lock()->slots[index].layer;
}

void Node2D::setLayer(int value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->slots[index].layer = value;
    owner->touch(index);
}

float Node2D::getDepth() const {
    return lock()->slots[index].depth;
}

void Node2D::setDepth(float value) {
    lock()->slots[index].depth = value;
}

float Node2D::getSortOffset() const {
    return lock()->slots[index].sortOffset;
}

void Node2D::setSortOffset(float value) {
    lock()->slots[index].sortOffset = value;
}

const NodeContent& Node2D::getContent() const {
    return lock()->details[index].content;
}

void Node2D::setContent(NodeContent value) {
    lock()->setContent(index, std::move(value));
}

const graphics2d::Sprite& Node2D::getSprite() const {
    const auto* sprite = std::get_if<graphics2d::Sprite>(&getContent().value);
    if (sprite == nullptr) {
        throw std::logic_error("The node shows no sprite.");
    }

    return *sprite;
}

void Node2D::setSprite(const graphics2d::Sprite& value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    if (!std::holds_alternative<graphics2d::Sprite>(owner->details[index].content.value)) {
        throw std::logic_error("The node shows no sprite.");
    }

    NodeContent content{.value = value, .path = owner->details[index].content.path};
    owner->setContent(index, std::move(content));
}

void Node2D::follow(const physics2d::Body& body) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    NodeTree2D::Slot& slot = owner->slots[index];
    const bool following = body.isValid();
    if (slot.following != following) {
        owner->followers = following ? owner->followers + 1 : owner->followers - 1;
    }

    slot.following = following;
    owner->details[index].followed = following ? body : physics2d::Body{};
    owner->touch(index);
}

physics2d::Body Node2D::getFollowed() const {
    return lock()->details[index].followed;
}

Node2D Node2D::getParent() const {
    const std::shared_ptr<NodeTree2D> owner = lock();
    const std::int32_t parent = owner->slots[index].parent;
    return parent == NodeTree2D::kNone ? Node2D{} : owner->handle(parent);
}

void Node2D::setParent(const Node2D& value) {
    const std::shared_ptr<NodeTree2D> owner = lock();
    owner->setParent(index, value.generation == 0 ? NodeTree2D::kNone : static_cast<std::int32_t>(owner->check(value)));
}

std::vector<Node2D> Node2D::getChildren() const {
    const std::shared_ptr<NodeTree2D> owner = lock();
    std::vector<Node2D> children;
    for (std::int32_t child = owner->details[index].firstChild; child != NodeTree2D::kNone; child = owner->details[static_cast<std::size_t>(child)].next) {
        children.push_back(owner->handle(child));
    }

    return children;
}

std::size_t Node2D::getChildCount() const {
    const std::shared_ptr<NodeTree2D> owner = lock();
    std::size_t children = 0;
    for (std::int32_t child = owner->details[index].firstChild; child != NodeTree2D::kNone; child = owner->details[static_cast<std::size_t>(child)].next) {
        ++children;
    }

    return children;
}

Node2D Node2D::add(const NodeProperties2D& properties) const {
    return lock()->add(*this, properties);
}

Node2D Node2D::find(std::string_view path) const {
    const std::shared_ptr<NodeTree2D> owner = lock();
    const std::int32_t found = owner->findPath(static_cast<std::int32_t>(index), path);
    return found == NodeTree2D::kNone ? Node2D{} : owner->handle(found);
}

std::string Node2D::getPath() const {
    const std::shared_ptr<NodeTree2D> owner = lock();
    std::string path = owner->details[index].name;
    for (std::int32_t parent = owner->slots[index].parent; parent != NodeTree2D::kNone; parent = owner->slots[static_cast<std::size_t>(parent)].parent) {
        path = owner->details[static_cast<std::size_t>(parent)].name + "/" + path;
    }

    return path;
}

math::Transform2D Node2D::getWorldTransform() const {
    return lock()->slots[index].world;
}

math::Color Node2D::getWorldColor() const {
    return lock()->slots[index].worldColor;
}

int Node2D::getWorldLayer() const {
    return lock()->slots[index].worldLayer;
}

bool Node2D::isWorldVisible() const {
    return lock()->slots[index].worldVisible;
}

math::Vec2 Node2D::toWorld(math::Vec2 point) const {
    return getWorldTransform().apply(point);
}

math::Vec2 Node2D::toLocal(math::Vec2 point) const {
    return getWorldTransform().getInverse().apply(point);
}

void Node2D::destroy() {
    lock()->release(static_cast<std::int32_t>(index));
}

} // namespace haylen::nodes2d
