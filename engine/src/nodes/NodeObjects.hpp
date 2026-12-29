#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

class NodeTree;

// Hands the nodes of the trees of one dimension to plugins as objects of the registered type of the nodes of that dimension, such as `Node2D`, whose properties they read and write through `haylen.core.Types`, and moves many of them at once by their keys.
class NodeObjects {
  public:
    virtual ~NodeObjects() = default;

    NodeObjects(const NodeObjects&) = delete;
    NodeObjects& operator=(const NodeObjects&) = delete;

    // Adds a node with the default state of the dimension and the name after the children of the parent, or at the root of the tree for an invalid one.
    virtual Node add(NodeTree& tree, const Node& parent, std::string_view name) = 0;

    // Returns each node as an object of the registered type of the nodes of the dimension, which stays valid until the next call. Throws `std::invalid_argument` for a node of another dimension.
    [[nodiscard]] virtual std::span<const HaylenInstance> lend(std::span<const Node> nodes) = 0;

    // Returns one node as such an object, which stays valid until the next call and which `lend` leaves alone.
    [[nodiscard]] virtual HaylenInstance show(const Node& node) = 0;

    // Move and read the nodes of the keys of a tree of the dimension as `writeTransforms` and `readWorldTransforms` of that tree do. They throw `core::ContractError` for a key without a node, before they move any node.
    virtual void writeTransforms(NodeTree& tree, std::span<const std::uint64_t> keys, std::span<const float> values) = 0;
    virtual void readWorldTransforms(NodeTree& tree, std::span<const std::uint64_t> keys, std::span<float> values) = 0;

    // Draws the node where it stands from now on, instead of on its way there between two fixed steps.
    virtual void resetInterpolation(const Node& node) = 0;

  protected:
    NodeObjects() = default;
};

} // namespace haylen::nodes
