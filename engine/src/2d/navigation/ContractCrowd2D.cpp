#include "2d/navigation/ContractCrowd2D.hpp"

#include "2d/navigation/ContractTypes2D.hpp"

namespace haylen::navigation2d {

ContractCrowd2D::~ContractCrowd2D() {
    client.release();
}

std::size_t ContractCrowd2D::addFilter(const NavQueryFilter2D& filter) {
    return client.addFilter(ContractTypes2D::toContract(filter));
}

void ContractCrowd2D::setFilter(std::size_t index, const NavQueryFilter2D& filter) {
    client.setFilter(static_cast<std::uint32_t>(index), ContractTypes2D::toContract(filter));
}

Crowd2D::AgentId ContractCrowd2D::addAgent(const Crowd2D::AgentOptions& options) {
    return client.addAgent(ContractTypes2D::toContract(options));
}

void ContractCrowd2D::setAgent(Crowd2D::AgentId id, const Crowd2D::AgentOptions& options) {
    client.setAgent(id, ContractTypes2D::toContract(options));
}

bool ContractCrowd2D::removeAgent(Crowd2D::AgentId id) {
    return client.removeAgent(id);
}

bool ContractCrowd2D::hasAgent(Crowd2D::AgentId id) const noexcept {
    return client.hasAgent(id);
}

const std::vector<Crowd2D::AgentId>& ContractCrowd2D::getAgents() const noexcept {
    readMotions();
    agents.clear();
    for (const Crowd2DClient::AgentMotion& motion : motions) {
        agents.push_back(motion.agent);
    }

    return agents;
}

bool ContractCrowd2D::setTarget(Crowd2D::AgentId id, math::Vec2 target) {
    return client.setTarget(id, target);
}

void ContractCrowd2D::setVelocity(Crowd2D::AgentId id, math::Vec2 velocity) {
    client.setVelocity(id, velocity);
}

void ContractCrowd2D::clearTarget(Crowd2D::AgentId id) {
    client.clearTarget(id);
}

bool ContractCrowd2D::setPosition(Crowd2D::AgentId id, math::Vec2 position) {
    return client.setPosition(id, position);
}

bool ContractCrowd2D::completeLink(Crowd2D::AgentId id) {
    return client.completeLink(id);
}

// The crowd of a plugin spreads its work over the jobs of `haylen.core.Jobs` itself.
void ContractCrowd2D::step(float deltaSeconds, core::JobSystem*) {
    client.step(deltaSeconds);
}

math::Vec2 ContractCrowd2D::getPosition(Crowd2D::AgentId id) const {
    return client.getAgent(id).position;
}

math::Vec2 ContractCrowd2D::getVelocity(Crowd2D::AgentId id) const {
    return client.getAgent(id).velocity;
}

Crowd2D::AgentState ContractCrowd2D::getState(Crowd2D::AgentId id) const {
    return ContractTypes2D::toEnum<Crowd2D::AgentState>(client.getAgent(id).state);
}

bool ContractCrowd2D::isPartial(Crowd2D::AgentId id) const {
    return client.getAgent(id).partial;
}

std::optional<math::Vec2> ContractCrowd2D::getTarget(Crowd2D::AgentId id) const {
    const Crowd2DClient::AgentFacts facts = client.getAgent(id);
    if (!facts.hasTarget) {
        return std::nullopt;
    }

    return facts.target;
}

void ContractCrowd2D::readPositions(std::span<float> values) const {
    readMotions();
    for (std::size_t index = 0; index < motions.size(); ++index) {
        values[index * 2] = motions[index].position.x;
        values[index * 2 + 1] = motions[index].position.y;
    }
}

void ContractCrowd2D::readVelocities(std::span<float> values) const {
    readMotions();
    for (std::size_t index = 0; index < motions.size(); ++index) {
        values[index * 2] = motions[index].velocity.x;
        values[index * 2 + 1] = motions[index].velocity.y;
    }
}

const std::vector<Crowd2D::LinkEntry>& ContractCrowd2D::getLinkEntries() const noexcept {
    crossingEntries.clear();
    client.readLinkEntries(ContractTypes2D::keepIn(crossingEntries));
    linkEntries.clear();
    for (const Crowd2DClient::LinkEntry& entry : crossingEntries) {
        linkEntries.push_back(ContractTypes2D::fromContract(entry));
    }

    return linkEntries;
}

void ContractCrowd2D::debugDraw(const debug::DebugDrawClient& target) const {
    client.drawDebug(target);
}

void ContractCrowd2D::readMotions() const noexcept {
    motions.clear();
    client.readAgents(ContractTypes2D::keepIn(motions));
}

} // namespace haylen::navigation2d
