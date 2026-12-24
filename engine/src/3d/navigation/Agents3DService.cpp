#include "3d/navigation/Agents3DService.hpp"

#include <memory>
#include <optional>
#include <utility>

#include "3d/navigation/ContractTypes3D.hpp"
#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "nodes/NodeKeys.hpp"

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

void Agents3DService::listen(std::uint64_t tree, std::uint64_t node, Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of an agent needs a callback.");
    }

    const Agents3DClient::Event kind = core::ContractEnums::check(event, "event of an agent");
    const Agent3D agent = find(tree, node);
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
    // clang-format off
    if (kind == Agents3DClient::Event::Arrive) {
        agent.onArrive([held, tree, node](const Agent3D::Arrival& arrival) {
            held->invoke(Agents3DClient::Moment::toC({.tree = tree, .node = node, .event = Agents3DClient::Event::Arrive, .position = arrival.position, .partial = arrival.partial}).header);
        }, {.owner = lifetime});
        return;
    }

    agent.onLink([held, tree, node](const Crowd3D::LinkEntry& entry) {
        held->invoke(Agents3DClient::Moment::toC({
            .tree = tree,
            .node = node,
            .event = Agents3DClient::Event::Link,
            .position = entry.start,
            .link = entry.link,
            .linkKind = ContractTypes3D::toEnum<LinkKind3D>(entry.kind),
            .linkEnd = entry.end,
        }).header);
    }, {.owner = lifetime});
    // clang-format on
}

Agent3D Agents3DService::find(std::uint64_t tree, std::uint64_t node) const {
    return Agent3D(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getAgentType()));
}

} // namespace haylen::navigation3d
