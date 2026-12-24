#include "haylen/3d/nodes/NodeKeys3D.hpp"

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::nodes3d {

std::shared_ptr<NodeTree3D> NodeKeys3D::requireTree(const core::Engine& engine, std::uint64_t key) {
    return std::static_pointer_cast<NodeTree3D>(nodes::NodeKeys::requireTree(engine.findService<nodes::NodesPlugin>(), key, nodes::Dimension::ThreeD));
}

} // namespace haylen::nodes3d
