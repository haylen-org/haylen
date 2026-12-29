#include "haylen/3d/navigation/Crowd3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/CrowdBackend3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::navigation3d {

const Crowd3D::Options Crowd3D::kDefaultOptions{};

void Crowd3D::describe(core::TypeBuilder<Crowd3D>& type) {
    type.name("Crowd3D").property<&Crowd3D::getAgentCount>("count", {.flags = {.inspect = true}});
}

Crowd3D::Crowd3D(const NavMesh3D& mesh, const Options& value) : options(value), areas(mesh.getAreas()), drawn(mesh.getCapabilities().debugDrawing) {
    if (options.maxAgents == 0 || options.maxAgents > kMaxAgents) {
        throw std::invalid_argument("A crowd holds from 1 to 65535 agents.");
    }
    if (!std::isfinite(options.maxAgentRadius) || options.maxAgentRadius <= 0.0F) {
        throw std::invalid_argument("The largest radius of the agents of a crowd must be a finite number of meters above zero.");
    }
    if (options.pathBudget == 0) {
        throw std::invalid_argument("The path budget of a crowd must be at least 1.");
    }

    mesh.requireCapability(mesh.getCapabilities().crowds, NavMesh3DClient::kWithoutCrowds);
    backend = mesh.getBackend().createCrowd(options);
}

Crowd3D::~Crowd3D() = default;

std::size_t Crowd3D::addFilter(const NavQueryFilter3D& filter) {
    if (filters.size() >= kMaxFilters) {
        throw std::invalid_argument("A crowd holds at most 16 filters.");
    }

    const std::size_t index = backend->addFilter(filter);
    filters.push_back(filter);
    return index;
}

void Crowd3D::setFilter(std::size_t index, const NavQueryFilter3D& filter) {
    if (index >= filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(index) + ".");
    }

    backend->setFilter(index, filter);
    filters[index] = filter;
}

std::size_t Crowd3D::shareFilter(const NavQueryFilter3D& filter) {
    const auto found = std::ranges::find(filters, filter);
    if (found != filters.end()) {
        return static_cast<std::size_t>(found - filters.begin());
    }

    if (filters.size() < kMaxFilters) {
        const std::size_t index = addFilter(filter);
        shared.set(index);
        return index;
    }

    // A filter that this function added and that no agent walks by any more gives its place to the new one.
    std::bitset<kMaxFilters> walked;
    for (const auto& [id, agent] : agents) {
        walked.set(agent.filter);
    }
    for (std::size_t index = 0; index < kMaxFilters; ++index) {
        if (shared.test(index) && !walked.test(index)) {
            setFilter(index, filter);
            return index;
        }
    }

    throw std::invalid_argument("The agents of a crowd walk by at most 16 different filters at once, the one of the agents that name none included.");
}

Crowd3D::AgentId Crowd3D::addAgent(const AgentOptions& value) {
    requireOptions(value);
    if (backend->getAgents().size() >= options.maxAgents) {
        throw std::invalid_argument("The crowd is full with its " + std::to_string(options.maxAgents) + " agents, the \"maxAgents\" it was made with.");
    }

    const AgentId id = backend->addAgent(resolve(value));
    agents.insert_or_assign(id, value);
    return id;
}

void Crowd3D::setAgent(AgentId id, const AgentOptions& value) {
    requireAgent(id);
    AgentOptions changed = value;
    changed.position = agents.at(id).position;
    requireOptions(changed);
    backend->setAgent(id, resolve(changed));
    agents.insert_or_assign(id, changed);
}

const Crowd3D::AgentOptions& Crowd3D::getAgentOptions(AgentId id) const {
    requireAgent(id);
    return agents.at(id);
}

void Crowd3D::AgentOptions::check() const {
    const std::array<float, 7> positive{radius, height, maxSpeed, maxAcceleration, climbSpeed, separationWeight + 1.0F, jumpHeight + 1.0F};
    const bool finite = position.isFinite() && std::ranges::all_of(std::array{collisionRange, pathOptimizationRange}, [](std::optional<float> range) { return !range || (std::isfinite(*range) && *range > 0.0F); });
    const bool sized = std::ranges::all_of(positive, [](float number) { return std::isfinite(number) && number > 0.0F; });
    if (!finite || !sized || separationWeight < 0.0F || jumpHeight < 0.0F) {
        throw std::invalid_argument("The radius, height, speeds and acceleration of an agent must be finite numbers above zero, as its ranges where it names them, and its separation weight and jump height finite numbers of at least zero.");
    }
}

void Crowd3D::requireOptions(const AgentOptions& value) const {
    value.check();
    if (value.radius > options.maxAgentRadius) {
        throw std::invalid_argument("The radius of an agent cannot pass the largest radius of the agents of its crowd.");
    }
    if (value.filter >= filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(value.filter) + ".");
    }
}

Crowd3D::AgentOptions Crowd3D::resolve(const AgentOptions& value) noexcept {
    AgentOptions resolved = value;
    resolved.collisionRange = value.collisionRange.value_or(value.radius * 12.0F);
    resolved.pathOptimizationRange = value.pathOptimizationRange.value_or(value.radius * 30.0F);
    return resolved;
}

bool Crowd3D::removeAgent(AgentId id) {
    agents.erase(id);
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

    // One bad target refuses them all, so no agent leaves for a list that the app got an error for.
    const std::span<const float> targets = values.first(ids.size() * 3);
    if (!std::ranges::all_of(targets, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        setTarget(ids[index], {targets[index * 3], targets[index * 3 + 1], targets[index * 3 + 2]});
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
    core::ContractCapabilities::require(drawn, "backend of the crowd", Crowd3DClient::kWithoutDebugDrawing);
    backend->debugDraw(target);
}

} // namespace haylen::navigation3d
