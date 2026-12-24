#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/nodes/NodeEvent.hpp"

namespace haylen::nodes {

class Component;
class ComponentType;
class NodeTree;

// Handle to a node of a tree of either dimension, with what every node has: a name, a place in the hierarchy, tags, data, whether it is on, its components and its events. It reports `isValid()` while its node and its tree exist, and every other method throws `std::logic_error` once the node was destroyed or its tree is gone. Two handles are equal when they refer to the same node. `nodes2d::Node2D` and `nodes3d::Node3D` add the transform of their dimension.
class Node {
  public:
    Node() = default;

    [[nodiscard]] bool isValid() const noexcept;

    // A number that names the node among every node its tree ever held, which never repeats.
    [[nodiscard]] std::uint64_t getKey() const noexcept {
        return (static_cast<std::uint64_t>(generation) << 32U) | index;
    }

    // The place of the node in the arrays of its tree, which a node that goes leaves to a node added later.
    [[nodiscard]] std::uint32_t getIndex() const noexcept {
        return index;
    }

    [[nodiscard]] NodeTree& getTree() const;

    [[nodiscard]] const std::string& getName() const;
    void setName(std::string value);

    // A node that is off rests its components and those of its descendants, and hides them.
    [[nodiscard]] bool isEnabled() const;
    void setEnabled(bool value);

    // Whether the node and every ancestor are on.
    [[nodiscard]] bool isWorldEnabled() const;

    // The data of the app, a JSON value that the tree keeps with the node and that a clone copies.
    [[nodiscard]] const core::Json& getData() const;
    void setData(core::Json value);

    // Tags group nodes across the tree, such as every enemy, and `NodeTree::findTagged` finds the nodes of a tag. Adding a tag the node has or removing one it lacks changes nothing.
    void addTag(std::string_view tag);
    void removeTag(std::string_view tag);
    [[nodiscard]] bool hasTag(std::string_view tag) const;
    [[nodiscard]] std::vector<std::string> getTags() const;

    // The parent is invalid for a node at the root of its tree. A node moves under a new parent of its tree after the children it has, keeping its local transform, or its place in the world with `keepWorld`. A node cannot move under itself or under one of its descendants, which throws `std::invalid_argument` and leaves the tree as it was. Under the parent that it has, it becomes the last child without an event.
    [[nodiscard]] Node getParent() const;
    void setParent(const Node& value, bool keepWorld = false);
    [[nodiscard]] std::vector<Node> getChildren() const;
    [[nodiscard]] std::size_t getChildCount() const;

    // Finds a descendant by a path of names separated by slashes, such as `turret/barrel`, or returns an invalid node.
    [[nodiscard]] Node find(std::string_view path) const;

    // Returns the path of names from the root of the tree, such as `tank/turret`.
    [[nodiscard]] std::string getPath() const;

    // Copies the node and its descendants under the same parent, after its siblings, as `NodeTree::clone` does.
    Node clone() const;

    // Adds a component of the type from its options and returns it, with the errors of `ComponentStore::add`. The component that a node holds of a type is found with `findComponent`, which returns an invalid component for a node without one.
    Component addComponent(const std::shared_ptr<const ComponentType>& type, const core::Json& options = core::Json::object()) const;
    [[nodiscard]] Component findComponent(const std::shared_ptr<const ComponentType>& type) const;
    [[nodiscard]] std::vector<Component> getComponents() const;

    // The path of the asset that the node is the root of an instance of, such as a `.prefab` file or a model, or an empty text for any other node.
    [[nodiscard]] std::string getPrefab() const;

    // Calls the slot on every event of the kind for this node, until the connection ends or the node goes.
    core::Connection on(NodeEvent event, core::Signal<const Node&>::Slot slot, core::Signal<const Node&>::Options options = {}) const;

    // Destroys the node and its descendants, deepest first.
    void destroy();

    friend bool operator==(const Node& lhs, const Node& rhs) noexcept {
        return lhs.index == rhs.index && lhs.generation == rhs.generation && !lhs.tree.owner_before(rhs.tree) && !rhs.tree.owner_before(lhs.tree);
    }

  protected:
    friend class NodeTree;

    Node(std::weak_ptr<NodeTree> owner, std::uint32_t slot, std::uint32_t slotGeneration) noexcept : tree(std::move(owner)), index(slot), generation(slotGeneration) {}

    // Returns the tree with the node checked, which stays alive while the result lives.
    [[nodiscard]] std::shared_ptr<NodeTree> lock() const;

    // Returns the tree as `lock` does for a call that changes the node, and throws `std::logic_error` first when another thread than the one of the frames makes it.
    [[nodiscard]] std::shared_ptr<NodeTree> change() const;

    std::weak_ptr<NodeTree> tree;
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
};

} // namespace haylen::nodes
