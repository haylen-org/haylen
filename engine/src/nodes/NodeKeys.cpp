#include "nodes/NodeKeys.hpp"

#include <format>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::nodes {

Node NodeKeys::require(const NodeTree& tree, std::uint64_t key) {
    Node node = tree.findByKey(key);
    if (node.isValid()) {
        return node;
    }

    if (tree.isGone(key)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The node {} of the tree {} was destroyed. Forget its key, or listen to its event \"destroyed\" to hear when it goes.", key, tree.getKey()));
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The tree {} never held a node with the key {}. Use a key that the tree gave.", tree.getKey(), key));
}

std::uint64_t NodeKeys::getTree(World& world, std::uint32_t dimension) {
    for (const Dimension known : World::kDimensions) {
        if (dimension == static_cast<std::uint32_t>(known)) {
            return world.getTree(known)->getKey();
        }
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A world has no nodes of the dimension {}. Use 2 or 3.", dimension));
}

} // namespace haylen::nodes
