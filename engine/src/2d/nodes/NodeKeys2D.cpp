#include "2d/nodes/NodeKeys2D.hpp"

#include <format>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes2d {

std::shared_ptr<NodeTree2D> NodeKeys2D::requireTree(const core::Engine& engine, std::uint64_t key) {
    const nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>();
    const std::shared_ptr<nodes::NodeTree> found = plugin == nullptr ? nullptr : plugin->findTree(key);
    if (!found || found->getDimension() != nodes::Dimension::TwoD) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No world of the engine holds a 2D node tree with the key {}.", key));
    }

    return std::static_pointer_cast<NodeTree2D>(found);
}

} // namespace haylen::nodes2d
