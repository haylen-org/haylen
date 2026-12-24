#include "2d/physics/Bodies2DService.hpp"

#include <format>
#include <memory>

#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/nodes/NodeKeys2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::physics2d {

Bodies2DService::Bodies2DService(Physics2DPlugin& owner, Worlds2DService& service) noexcept : BodiesService(service), plugin(owner) {}

std::optional<Body2D> Bodies2DService::findBody(std::uint64_t tree, std::uint64_t node) const {
    const std::shared_ptr<nodes2d::NodeTree2D> found = nodes2d::NodeKeys2D::requireTree(getEngine(), tree);
    const nodes::Node holder = nodes::NodeKeys::require(*found, node);
    const nodes::Component component = holder.findComponent(plugin.getBodyType());
    if (!component.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The node \"{}\" holds no \"body2d\" component. Add the component to the node first.", holder.getPath()));
    }

    return plugin.findBody(component);
}

nodes2d::Node2D Bodies2DService::getNodeOf(const Body2D& body) const {
    return plugin.findNode(body);
}

} // namespace haylen::physics2d
