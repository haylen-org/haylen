#include "3d/navigation/Agents3DService.hpp"

#include <optional>

#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::navigation3d {

bool Agents3DService::walkTo(std::uint64_t tree, std::uint64_t node, math::Vec3 point) {
    const Agent3D agent = find(tree, node);
    return core::ContractError::asInvalidResult([&agent, point] { return agent.walkTo(point); });
}

void Agents3DService::steer(std::uint64_t tree, std::uint64_t node, math::Vec3 velocity) {
    const Agent3D agent = find(tree, node);
    core::ContractError::asInvalidResult([&agent, velocity] { agent.steer(velocity); });
}

void Agents3DService::stop(std::uint64_t tree, std::uint64_t node) {
    find(tree, node).stop();
}

bool Agents3DService::completeLink(std::uint64_t tree, std::uint64_t node) {
    return find(tree, node).completeLink();
}

Agents3DClient::Facts Agents3DService::getFacts(std::uint64_t tree, std::uint64_t node) {
    const Agent3D agent = find(tree, node);
    const std::optional<math::Vec3> target = agent.getTarget();
    const std::optional<Crowd3D::AgentId> id = agent.getId();
    return {
        .state = ContractTypes3D::toEnum<Crowd3DClient::AgentState>(agent.getState()),
        .hasTarget = target.has_value(),
        .target = target.value_or(math::Vec3()),
        .velocity = agent.getVelocity(),
        .partial = agent.isPartial(),
        .joined = id.has_value(),
        .agent = id.value_or(0),
    };
}

void Agents3DService::setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts3D& filter) {
    const Agent3D agent = find(tree, node);
    core::ContractError::asInvalidResult([&agent, &filter] { agent.setFilter(ContractTypes3D::fromContract(filter)); });
}

AreaCosts3D Agents3DService::getFilter(std::uint64_t tree, std::uint64_t node) {
    answeredFilter = find(tree, node).getFilter();
    return ContractTypes3D::toContract(answeredFilter);
}

Agent3D Agents3DService::find(std::uint64_t tree, std::uint64_t node) const {
    return Agent3D(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getAgentType()));
}

} // namespace haylen::navigation3d
