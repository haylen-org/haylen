#include "3d/navigation/LentCrowd3D.hpp"

#include <optional>

#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SinkList.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation3d {

Crowd3DClient LentCrowd3D::lend(std::shared_ptr<Crowd3D> crowd, core::JobSystem* jobs) {
    auto* lent = new LentCrowd3D(std::move(crowd), jobs);
    return lent->getClient();
}

std::shared_ptr<Crowd3D> LentCrowd3D::find(Crowd3DClient object) noexcept {
    const auto* holder = dynamic_cast<const LentCrowd3D*>(Crowd3DProvider::findProvider(object.getObject()));
    return holder != nullptr ? holder->crowd : nullptr;
}

std::uint32_t LentCrowd3D::addFilter(const AreaCosts3D& filter) {
    return core::ContractError::asInvalidResult([this, &filter] { return static_cast<std::uint32_t>(crowd->addFilter(ContractTypes3D::fromContract(filter))); });
}

void LentCrowd3D::setFilter(std::uint32_t index, const AreaCosts3D& filter) {
    core::ContractError::asInvalidResult([this, index, &filter] { crowd->setFilter(index, ContractTypes3D::fromContract(filter)); });
}

std::uint32_t LentCrowd3D::addAgent(const Crowd3DClient::Agent& agent) {
    return core::ContractError::asInvalidResult([this, &agent] { return crowd->addAgent(ContractTypes3D::fromContract(agent)); });
}

void LentCrowd3D::setAgent(std::uint32_t agent, const Crowd3DClient::Agent& values) {
    core::ContractError::asInvalidResult([this, agent, &values] { crowd->setAgent(agent, ContractTypes3D::fromContract(values)); });
}

bool LentCrowd3D::removeAgent(std::uint32_t agent) {
    return core::ContractError::asInvalidResult([this, agent] { return crowd->removeAgent(agent); });
}

bool LentCrowd3D::hasAgent(std::uint32_t agent) noexcept {
    return crowd->hasAgent(agent);
}

void LentCrowd3D::readAgents(HaylenSink agents) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, agents] {
        motions.clear();
        for (const Crowd3D::AgentId agent : crowd->getAgents()) {
            motions.push_back({.agent = agent, .position = crowd->getPosition(agent), .velocity = crowd->getVelocity(agent)});
        }

        core::SinkList::write(motions, [agents](const Crowd3DClient::AgentMotion& motion) { ContractTypes3D::write(agents, motion); });
    });
    // clang-format on
}

bool LentCrowd3D::setTarget(std::uint32_t agent, math::Vec3 target) {
    return core::ContractError::asInvalidResult([this, agent, target] { return crowd->setTarget(agent, target); });
}

void LentCrowd3D::setVelocity(std::uint32_t agent, math::Vec3 velocity) {
    core::ContractError::asInvalidResult([this, agent, velocity] { crowd->setVelocity(agent, velocity); });
}

void LentCrowd3D::clearTarget(std::uint32_t agent) {
    core::ContractError::asInvalidResult([this, agent] { crowd->clearTarget(agent); });
}

bool LentCrowd3D::setPosition(std::uint32_t agent, math::Vec3 position) {
    return core::ContractError::asInvalidResult([this, agent, position] { return crowd->setPosition(agent, position); });
}

bool LentCrowd3D::completeLink(std::uint32_t agent) {
    return core::ContractError::asInvalidResult([this, agent] { return crowd->completeLink(agent); });
}

void LentCrowd3D::step(float deltaSeconds) {
    core::ContractError::asInvalidResult([this, deltaSeconds] { crowd->step(deltaSeconds, jobs); });
}

Crowd3DClient::AgentFacts LentCrowd3D::getAgent(std::uint32_t agent) {
    // clang-format off
    return core::ContractError::asInvalidResult([this, agent] {
        const std::optional<math::Vec3> target = crowd->getTarget(agent);
        return Crowd3DClient::AgentFacts{
            .position = crowd->getPosition(agent),
            .velocity = crowd->getVelocity(agent),
            .state = ContractTypes3D::toEnum<Crowd3DClient::AgentState>(crowd->getState(agent)),
            .partial = crowd->isPartial(agent),
            .hasTarget = target.has_value(),
            .target = target.value_or(math::Vec3()),
        };
    });
    // clang-format on
}

void LentCrowd3D::readLinkEntries(HaylenSink entries) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, entries] {
        linkEntries = crowd->getLinkEntries();
        core::SinkList::write(linkEntries, [entries](const Crowd3D::LinkEntry& entry) { ContractTypes3D::write(entries, ContractTypes3D::toContract(entry)); });
    });
    // clang-format on
}

void LentCrowd3D::drawDebug(debug::DebugDrawClient target) noexcept {
    platform::BoundaryGuard::run(__func__, [this, target] { crowd->debugDraw(target); });
}

void LentCrowd3D::release() noexcept {
    delete this;
}

} // namespace haylen::navigation3d
