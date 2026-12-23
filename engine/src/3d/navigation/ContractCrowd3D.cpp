#include "3d/navigation/ContractCrowd3D.hpp"

#include "3d/navigation/ContractTypes3D.hpp"

namespace haylen::navigation3d {

ContractCrowd3D::~ContractCrowd3D() {
    client.release();
}

std::size_t ContractCrowd3D::addFilter(const NavQueryFilter3D& filter) {
    return client.addFilter(ContractTypes3D::toContract(filter));
}

void ContractCrowd3D::setFilter(std::size_t index, const NavQueryFilter3D& filter) {
    client.setFilter(static_cast<std::uint32_t>(index), ContractTypes3D::toContract(filter));
}

Crowd3D::AgentId ContractCrowd3D::addAgent(const Crowd3D::AgentOptions& options) {
    return client.addAgent(ContractTypes3D::toContract(options));
}

void ContractCrowd3D::setAgent(Crowd3D::AgentId id, const Crowd3D::AgentOptions& options) {
    client.setAgent(id, ContractTypes3D::toContract(options));
}

bool ContractCrowd3D::removeAgent(Crowd3D::AgentId id) {
    return client.removeAgent(id);
}

bool ContractCrowd3D::hasAgent(Crowd3D::AgentId id) const noexcept {
    return client.hasAgent(id);
}

const std::vector<Crowd3D::AgentId>& ContractCrowd3D::getAgents() const noexcept {
    readMotions();
    agents.clear();
    for (const Crowd3DClient::AgentMotion& motion : motions) {
        agents.push_back(motion.agent);
    }

    return agents;
}

bool ContractCrowd3D::setTarget(Crowd3D::AgentId id, math::Vec3 target) {
    return client.setTarget(id, target);
}

void ContractCrowd3D::setVelocity(Crowd3D::AgentId id, math::Vec3 velocity) {
    client.setVelocity(id, velocity);
}

void ContractCrowd3D::clearTarget(Crowd3D::AgentId id) {
    client.clearTarget(id);
}

bool ContractCrowd3D::setPosition(Crowd3D::AgentId id, math::Vec3 position) {
    return client.setPosition(id, position);
}

bool ContractCrowd3D::completeLink(Crowd3D::AgentId id) {
    return client.completeLink(id);
}

// The crowd of a plugin spreads its work over the jobs of `haylen.core.Jobs` itself.
void ContractCrowd3D::step(float deltaSeconds, core::JobSystem*) {
    client.step(deltaSeconds);
}

math::Vec3 ContractCrowd3D::getPosition(Crowd3D::AgentId id) const {
    return client.getAgent(id).position;
}

math::Vec3 ContractCrowd3D::getVelocity(Crowd3D::AgentId id) const {
    return client.getAgent(id).velocity;
}

Crowd3D::AgentState ContractCrowd3D::getState(Crowd3D::AgentId id) const {
    return ContractTypes3D::toEnum<Crowd3D::AgentState>(client.getAgent(id).state);
}

bool ContractCrowd3D::isPartial(Crowd3D::AgentId id) const {
    return client.getAgent(id).partial;
}

std::optional<math::Vec3> ContractCrowd3D::getTarget(Crowd3D::AgentId id) const {
    const Crowd3DClient::AgentFacts facts = client.getAgent(id);
    if (!facts.hasTarget) {
        return std::nullopt;
    }

    return facts.target;
}

void ContractCrowd3D::readPositions(std::span<float> values) const {
    readMotions();
    for (std::size_t index = 0; index < motions.size(); ++index) {
        values[index * 3] = motions[index].position.x;
        values[index * 3 + 1] = motions[index].position.y;
        values[index * 3 + 2] = motions[index].position.z;
    }
}

void ContractCrowd3D::readVelocities(std::span<float> values) const {
    readMotions();
    for (std::size_t index = 0; index < motions.size(); ++index) {
        values[index * 3] = motions[index].velocity.x;
        values[index * 3 + 1] = motions[index].velocity.y;
        values[index * 3 + 2] = motions[index].velocity.z;
    }
}

const std::vector<Crowd3D::LinkEntry>& ContractCrowd3D::getLinkEntries() const noexcept {
    crossingEntries.clear();
    client.readLinkEntries(ContractTypes3D::keepIn(crossingEntries));
    linkEntries.clear();
    for (const Crowd3DClient::LinkEntry& entry : crossingEntries) {
        linkEntries.push_back(ContractTypes3D::fromContract(entry));
    }

    return linkEntries;
}

void ContractCrowd3D::debugDraw(const debug::DebugDrawClient& target) const {
    client.drawDebug(target);
}

void ContractCrowd3D::readMotions() const noexcept {
    motions.clear();
    client.readAgents(ContractTypes3D::keepIn(motions));
}

} // namespace haylen::navigation3d
