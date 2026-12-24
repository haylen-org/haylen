#include "2d/navigation/LentCrowd2D.hpp"

#include <optional>

#include "2d/navigation/ContractTypes2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/SinkList.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::navigation2d {

Crowd2DClient LentCrowd2D::lend(std::shared_ptr<Crowd2D> crowd, core::JobSystem* jobs) {
    auto* lent = new LentCrowd2D(std::move(crowd), jobs);
    return lent->getClient();
}

std::shared_ptr<Crowd2D> LentCrowd2D::find(Crowd2DClient object) noexcept {
    const auto* holder = dynamic_cast<const LentCrowd2D*>(Crowd2DProvider::findProvider(object.getObject()));
    return holder != nullptr ? holder->crowd : nullptr;
}

std::uint32_t LentCrowd2D::addFilter(const AreaCosts2D& filter) {
    return core::ContractError::asInvalidResult([this, &filter] { return static_cast<std::uint32_t>(crowd->addFilter(ContractTypes2D::fromContract(filter))); });
}

void LentCrowd2D::setFilter(std::uint32_t index, const AreaCosts2D& filter) {
    core::ContractError::asInvalidResult([this, index, &filter] { crowd->setFilter(index, ContractTypes2D::fromContract(filter)); });
}

std::uint32_t LentCrowd2D::addAgent(const Crowd2DClient::Agent& agent) {
    return core::ContractError::asInvalidResult([this, &agent] { return crowd->addAgent(ContractTypes2D::fromContract(agent)); });
}

void LentCrowd2D::setAgent(std::uint32_t agent, const Crowd2DClient::Agent& values) {
    core::ContractError::asInvalidResult([this, agent, &values] { crowd->setAgent(agent, ContractTypes2D::fromContract(values)); });
}

bool LentCrowd2D::removeAgent(std::uint32_t agent) {
    return core::ContractError::asInvalidResult([this, agent] { return crowd->removeAgent(agent); });
}

bool LentCrowd2D::hasAgent(std::uint32_t agent) noexcept {
    return crowd->hasAgent(agent);
}

void LentCrowd2D::readAgents(HaylenSink agents) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, agents] {
        motions.clear();
        for (const Crowd2D::AgentId agent : crowd->getAgents()) {
            motions.push_back({.agent = agent, .position = crowd->getPosition(agent), .velocity = crowd->getVelocity(agent)});
        }

        core::SinkList::write(motions, [agents](const Crowd2DClient::AgentMotion& motion) { ContractTypes2D::write(agents, motion); });
    });
    // clang-format on
}

bool LentCrowd2D::setTarget(std::uint32_t agent, math::Vec2 target) {
    return core::ContractError::asInvalidResult([this, agent, target] { return crowd->setTarget(agent, target); });
}

void LentCrowd2D::setVelocity(std::uint32_t agent, math::Vec2 velocity) {
    core::ContractError::asInvalidResult([this, agent, velocity] { crowd->setVelocity(agent, velocity); });
}

void LentCrowd2D::clearTarget(std::uint32_t agent) {
    core::ContractError::asInvalidResult([this, agent] { crowd->clearTarget(agent); });
}

bool LentCrowd2D::setPosition(std::uint32_t agent, math::Vec2 position) {
    return core::ContractError::asInvalidResult([this, agent, position] { return crowd->setPosition(agent, position); });
}

bool LentCrowd2D::completeLink(std::uint32_t agent) {
    return core::ContractError::asInvalidResult([this, agent] { return crowd->completeLink(agent); });
}

void LentCrowd2D::step(float deltaSeconds) {
    core::ContractError::asInvalidResult([this, deltaSeconds] { crowd->step(deltaSeconds, jobs); });
}

Crowd2DClient::AgentFacts LentCrowd2D::getAgent(std::uint32_t agent) {
    // clang-format off
    return core::ContractError::asInvalidResult([this, agent] {
        const std::optional<math::Vec2> target = crowd->getTarget(agent);
        return Crowd2DClient::AgentFacts{
            .position = crowd->getPosition(agent),
            .velocity = crowd->getVelocity(agent),
            .state = ContractTypes2D::toEnum<Crowd2DClient::AgentState>(crowd->getState(agent)),
            .partial = crowd->isPartial(agent),
            .hasTarget = target.has_value(),
            .target = target.value_or(math::Vec2()),
        };
    });
    // clang-format on
}

void LentCrowd2D::readLinkEntries(HaylenSink entries) noexcept {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [this, entries] {
        linkEntries = crowd->getLinkEntries();
        core::SinkList::write(linkEntries, [entries](const Crowd2D::LinkEntry& entry) { ContractTypes2D::write(entries, ContractTypes2D::toContract(entry)); });
    });
    // clang-format on
}

void LentCrowd2D::drawDebug(debug::DebugDrawClient target) noexcept {
    platform::BoundaryGuard::run(__func__, [this, target] { crowd->debugDraw(target); });
}

void LentCrowd2D::release() noexcept {
    delete this;
}

} // namespace haylen::navigation2d
