#include "3d/physics/Bodies3DService.hpp"

#include <format>
#include <memory>

#include "3d/physics/Worlds3DService.hpp"
#include "haylen/3d/nodes/NodeKeys3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::physics3d {

Bodies3DService::Bodies3DService(Physics3DPlugin& owner, Worlds3DService& service) noexcept : BodiesService(service), plugin(owner) {}

std::optional<physics3d::Body3D> Bodies3DService::findBody(std::uint64_t tree, std::uint64_t node) const {
    const std::shared_ptr<nodes3d::NodeTree3D> found = nodes3d::NodeKeys3D::requireTree(getEngine(), tree);
    const nodes::Node holder = nodes::NodeKeys::require(*found, node);
    const nodes::Component component = holder.findComponent(plugin.getBodyType());
    if (!component.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The node \"{}\" holds no \"body3d\" component. Add the component to the node first.", holder.getPath()));
    }

    return plugin.findBody(component);
}

nodes3d::Node3D Bodies3DService::getNodeOf(const physics3d::Body3D& body) const {
    return plugin.findNode(body);
}

} // namespace haylen::physics3d
