#include "haylen/3d/navigation/Crowd3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

#include "haylen/3d/navigation/CrowdBackend3D.hpp"
#include "haylen/3d/navigation/NavMeshBackend3D.hpp"

namespace haylen::navigation3d {

const Crowd3D::Options Crowd3D::kDefaultOptions{};

Crowd3D::Crowd3D(const NavMesh3D& mesh, const Options& value) : options(value) {
    if (options.maxAgents == 0 || options.maxAgents > kMaxAgents) {
        throw std::invalid_argument("A crowd holds from 1 to 65535 agents.");
    }
    if (!std::isfinite(options.maxAgentRadius) || options.maxAgentRadius <= 0.0F) {
        throw std::invalid_argument("The largest radius of the agents of a crowd must be a finite number of meters above zero.");
    }
    if (options.pathBudget == 0) {
        throw std::invalid_argument("The path budget of a crowd must be at least 1.");
    }

    backend = mesh.getBackend().createCrowd(options);
}

Crowd3D::~Crowd3D() = default;

std::size_t Crowd3D::addFilter(const NavQueryFilter3D& filter) {
    if (filterCount >= kMaxFilters) {
        throw std::invalid_argument("A crowd holds at most 16 filters.");
    }

    const std::size_t index = backend->addFilter(filter);
    ++filterCount;
    return index;
}

void Crowd3D::setFilter(std::size_t index, const NavQueryFilter3D& filter) {
    if (index >= filterCount) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(index) + ".");
    }

    backend->setFilter(index, filter);
}

Crowd3D::AgentId Crowd3D::addAgent(const AgentOptions& agentOptions) {
    const std::array<float, 7> positive{agentOptions.radius, agentOptions.height, agentOptions.maxSpeed, agentOptions.maxAcceleration, agentOptions.climbSpeed, agentOptions.separationWeight + 1.0F, agentOptions.jumpHeight + 1.0F};
    const bool finite = agentOptions.position.isFinite() && std::isfinite(agentOptions.collisionRange) && std::isfinite(agentOptions.pathOptimizationRange) && agentOptions.collisionRange >= 0.0F && agentOptions.pathOptimizationRange >= 0.0F;
    const bool sized = std::ranges::all_of(positive, [](float number) { return std::isfinite(number) && number > 0.0F; });
    if (!finite || !sized || agentOptions.separationWeight < 0.0F || agentOptions.jumpHeight < 0.0F) {
        throw std::invalid_argument("The radius, height, speeds and acceleration of an agent must be finite numbers above zero, and its ranges, separation weight and jump height finite numbers of at least zero.");
    }
    if (agentOptions.radius > options.maxAgentRadius) {
        throw std::invalid_argument("The radius of an agent cannot pass the largest radius of the agents of its crowd.");
    }
    if (agentOptions.filter >= filterCount) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(agentOptions.filter) + ".");
    }
    if (backend->getAgents().size() >= options.maxAgents) {
        throw std::invalid_argument("The crowd is full with its " + std::to_string(options.maxAgents) + " agents, the \"maxAgents\" it was made with.");
    }

    // A range of zero takes its share of the radius, so the backend receives every range.
    AgentOptions resolved = agentOptions;
    if (resolved.collisionRange == 0.0F) {
        resolved.collisionRange = agentOptions.radius * 12.0F;
    }
    if (resolved.pathOptimizationRange == 0.0F) {
        resolved.pathOptimizationRange = agentOptions.radius * 30.0F;
    }

    return backend->addAgent(resolved);
}

bool Crowd3D::removeAgent(AgentId id) {
    return backend->removeAgent(id);
}

bool Crowd3D::hasAgent(AgentId id) const noexcept {
    return backend->hasAgent(id);
}

std::size_t Crowd3D::getAgentCount() const noexcept {
    return backend->getAgents().size();
}

const std::vector<Crowd3D::AgentId>& Crowd3D::getAgents() const noexcept {
    return backend->getAgents();
}

void Crowd3D::requireAgent(AgentId id) const {
    if (!backend->hasAgent(id)) {
        throw std::invalid_argument("The crowd has no agent " + std::to_string(id) + ".");
    }
}

bool Crowd3D::setTarget(AgentId id, math::Vec3 target) {
    if (!target.isFinite()) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    requireAgent(id);
    return backend->setTarget(id, target);
}

void Crowd3D::setTargets(std::span<const float> values) {
    const std::vector<AgentId>& ids = backend->getAgents();
    if (values.size() < ids.size() * 3) {
        throw std::invalid_argument("The targets of " + std::to_string(ids.size()) + " agents need " + std::to_string(ids.size() * 3) + " numbers, but there are " + std::to_string(values.size()) + ".");
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        setTarget(ids[index], {values[index * 3], values[index * 3 + 1], values[index * 3 + 2]});
    }
}

void Crowd3D::setVelocity(AgentId id, math::Vec3 velocity) {
    if (!velocity.isFinite()) {
        throw std::invalid_argument("The velocity of an agent must be a vector of finite numbers.");
    }

    requireAgent(id);
    backend->setVelocity(id, velocity);
}

void Crowd3D::clearTarget(AgentId id) {
    requireAgent(id);
    backend->clearTarget(id);
}

bool Crowd3D::setPosition(AgentId id, math::Vec3 position) {
    if (!position.isFinite()) {
        throw std::invalid_argument("The position of an agent must be a point of finite numbers.");
    }

    requireAgent(id);
    return backend->setPosition(id, position);
}

bool Crowd3D::completeLink(AgentId id) {
    requireAgent(id);
    return backend->completeLink(id);
}

void Crowd3D::step(float deltaSeconds, core::JobSystem* jobs) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The step of a crowd takes a finite number of seconds of at least zero.");
    }

    backend->step(deltaSeconds, jobs);
}

math::Vec3 Crowd3D::getPosition(AgentId id) const {
    requireAgent(id);
    return backend->getPosition(id);
}

math::Vec3 Crowd3D::getVelocity(AgentId id) const {
    requireAgent(id);
    return backend->getVelocity(id);
}

Crowd3D::AgentState Crowd3D::getState(AgentId id) const {
    requireAgent(id);
    return backend->getState(id);
}

bool Crowd3D::isPartial(AgentId id) const {
    requireAgent(id);
    return backend->isPartial(id);
}

std::optional<math::Vec3> Crowd3D::getTarget(AgentId id) const {
    requireAgent(id);
    return backend->getTarget(id);
}

void Crowd3D::readPositions(std::span<float> values) const {
    const std::size_t count = backend->getAgents().size();
    if (values.size() < count * 3) {
        throw std::invalid_argument("The positions of " + std::to_string(count) + " agents need " + std::to_string(count * 3) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    backend->readPositions(values);
}

void Crowd3D::readVelocities(std::span<float> values) const {
    const std::size_t count = backend->getAgents().size();
    if (values.size() < count * 3) {
        throw std::invalid_argument("The velocities of " + std::to_string(count) + " agents need " + std::to_string(count * 3) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    backend->readVelocities(values);
}

const std::vector<Crowd3D::LinkEntry>& Crowd3D::getLinkEntries() const noexcept {
    return backend->getLinkEntries();
}

void Crowd3D::debugDraw(const debug::DebugDrawClient& target) const {
    backend->debugDraw(target);
}

} // namespace haylen::navigation3d
