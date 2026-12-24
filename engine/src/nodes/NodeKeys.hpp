#pragma once

#include <cstdint>

#include "haylen/nodes/Node.hpp"

namespace haylen::nodes {

class NodeTree;
class World;

// Finds the nodes and the trees that plugins name by their keys.
class NodeKeys final {
  public:
    // Returns the node of the key. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a node that is gone and with `HAYLEN_RESULT_NOT_FOUND` for a key that the tree never gave.
    [[nodiscard]] static Node require(const NodeTree& tree, std::uint64_t key);

    // Returns the key of the tree of a dimension of a world, which the world makes the first time it is asked for. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a number that is no dimension.
    [[nodiscard]] static std::uint64_t getTree(World& world, std::uint32_t dimension);
};

} // namespace haylen::nodes
