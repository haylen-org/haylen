#include "haylen/nodes/Node.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PrefabContent.hpp"

namespace haylen::nodes {

bool Node::isValid() const noexcept {
    const std::shared_ptr<NodeTree> owner = tree.lock();
    return owner && index < owner->links.size() && owner->holds(index, generation);
}

std::shared_ptr<NodeTree> Node::lock() const {
    std::shared_ptr<NodeTree> owner = tree.lock();
    if (!owner) {
        throw std::logic_error("The tree of the node is gone.");
    }

    static_cast<void>(owner->check(*this));
    return owner;
}

std::shared_ptr<NodeTree> Node::change() const {
    NodeTree::checkThread();
    return lock();
}

NodeTree& Node::getTree() const {
    return *lock();
}

const std::string& Node::getName() const {
    return lock()->details[index].name;
}

void Node::setName(std::string value) {
    change()->details[index].name = std::move(value);
}

bool Node::isEnabled() const {
    return lock()->enabled[index] != 0;
}

void Node::setEnabled(bool value) {
    change()->setEnabled(index, value);
}

bool Node::isWorldEnabled() const {
    return lock()->isEnabledAt(static_cast<std::int32_t>(index));
}

const core::Json& Node::getData() const {
    return lock()->details[index].data;
}

void Node::setData(core::Json value) {
    change()->details[index].data = std::move(value);
}

void Node::addTag(std::string_view tag) {
    change()->addTag(index, tag);
}

void Node::removeTag(std::string_view tag) {
    change()->removeTag(index, tag);
}

bool Node::hasTag(std::string_view tag) const {
    return lock()->hasTag(index, tag);
}

std::vector<std::string> Node::getTags() const {
    return lock()->getTags(index);
}

Node Node::getParent() const {
    const std::shared_ptr<NodeTree> owner = lock();
    const std::int32_t parent = owner->parents[index];
    return parent == NodeTree::kNone ? Node{} : owner->handle(parent);
}

void Node::setParent(const Node& value, bool keepWorld) {
    const std::shared_ptr<NodeTree> owner = change();
    const std::int32_t parent = value == Node{} ? NodeTree::kNone : static_cast<std::int32_t>(owner->check(value));
    owner->setParent(index, parent, keepWorld);
}

std::vector<Node> Node::getChildren() const {
    const std::shared_ptr<NodeTree> owner = lock();
    std::vector<Node> children;
    for (std::int32_t child = owner->links[index].firstChild; child != NodeTree::kNone; child = owner->links[static_cast<std::size_t>(child)].next) {
        children.push_back(owner->handle(child));
    }

    return children;
}

std::size_t Node::getChildCount() const {
    const std::shared_ptr<NodeTree> owner = lock();
    std::size_t children = 0;
    for (std::int32_t child = owner->links[index].firstChild; child != NodeTree::kNone; child = owner->links[static_cast<std::size_t>(child)].next) {
        ++children;
    }

    return children;
}

Node Node::find(std::string_view path) const {
    const std::shared_ptr<NodeTree> owner = lock();
    const std::int32_t found = owner->findPath(static_cast<std::int32_t>(index), path);
    return found == NodeTree::kNone ? Node{} : owner->handle(found);
}

std::string Node::getPath() const {
    const std::shared_ptr<NodeTree> owner = lock();
    std::string path = owner->details[index].name;
    for (std::int32_t parent = owner->parents[index]; parent != NodeTree::kNone; parent = owner->parents[static_cast<std::size_t>(parent)]) {
        path = owner->details[static_cast<std::size_t>(parent)].name + "/" + path;
    }

    return path;
}

Node Node::clone() const {
    return lock()->clone(*this, getParent());
}

Component Node::addComponent(const std::shared_ptr<const ComponentType>& type, const core::Json& options) const {
    lock()->components.add(*this, type, options);
    return {*this, type};
}

Component Node::findComponent(const std::shared_ptr<const ComponentType>& type) const {
    const std::shared_ptr<NodeTree> owner = lock();
    return type && owner->components.has(*this, *type) ? Component{*this, type} : Component{};
}

std::vector<Component> Node::getComponents() const {
    std::vector<Component> held;
    for (std::shared_ptr<const ComponentType>& type : lock()->components.getTypes(*this)) {
        held.emplace_back(*this, std::move(type));
    }

    return held;
}

core::Connection Node::on(NodeEvent event, core::Signal<const Node&>::Slot slot, core::Signal<const Node&>::Options options) const {
    return lock()->on(*this, event, std::move(slot), std::move(options));
}

std::string Node::getPrefab() const {
    const PrefabContent* content = PrefabContent::findInstanced(lock()->getOrigin(index).get());
    return content != nullptr ? content->getPath() : std::string();
}

void Node::destroy() {
    const std::shared_ptr<NodeTree> owner = change();
    owner->release(static_cast<std::int32_t>(index), owner->joinedCount);
}

} // namespace haylen::nodes
