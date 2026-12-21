#pragma once

#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

// Lends the nodes of the trees of one dimension to the component types of plugins as objects of the registered type of the nodes of that dimension, such as `Node2D`, whose properties those types read and write through `haylen.core.Types`.
class NodeObjects {
  public:
    virtual ~NodeObjects() = default;

    NodeObjects(const NodeObjects&) = delete;
    NodeObjects& operator=(const NodeObjects&) = delete;

    // Returns each node as an object of the registered type of the nodes of the dimension, which stays valid until the next call. Throws `std::invalid_argument` for a node of another dimension.
    [[nodiscard]] virtual std::span<const HaylenInstance> lend(std::span<const Node> nodes) = 0;

  protected:
    NodeObjects() = default;
};

} // namespace haylen::nodes
