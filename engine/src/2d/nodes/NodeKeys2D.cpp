#include "haylen/2d/nodes/NodeKeys2D.hpp"

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes2d {

std::shared_ptr<NodeTree2D> NodeKeys2D::requireTree(const core::Engine& engine, std::uint64_t key) {
    return std::static_pointer_cast<NodeTree2D>(nodes::NodeKeys::requireTree(engine.findService<nodes::NodesPlugin>(), key, nodes::Dimension::TwoD));
}

} // namespace haylen::nodes2d
