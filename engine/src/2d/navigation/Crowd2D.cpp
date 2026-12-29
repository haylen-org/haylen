#include "haylen/2d/navigation/Crowd2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/CrowdBackend2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::navigation2d {

const Crowd2D::Options Crowd2D::kDefaultOptions{};

void Crowd2D::describe(core::TypeBuilder<Crowd2D>& type) {
    type.name("Crowd2D").property<&Crowd2D::getAgentCount>("count", {.flags = {.inspect = true}});
}

Crowd2D::Crowd2D(const NavMesh2D& mesh, const Options& value) : options(value), areas(mesh.getAreas()), drawn(mesh.getCapabilities().debugDrawing) {
    if (options.maxAgents == 0 || options.maxAgents > kMaxAgents) {
        throw std::invalid_argument("A crowd holds from 1 to 65535 agents.");
    }
    if (!std::isfinite(options.maxAgentRadius) || options.maxAgentRadius <= 0.0F) {
        throw std::invalid_argument("The largest radius of the agents of a crowd must be a finite number above zero.");
    }
    if (options.pathBudget == 0) {
        throw std::invalid_argument("The path budget of a crowd must be at least 1.");
    }

    mesh.requireCapability(mesh.getCapabilities().crowds, NavMesh2DClient::kWithoutCrowds);
    backend = mesh.getBackend().createCrowd(options);
}

Crowd2D::~Crowd2D() = default;

std::size_t Crowd2D::addFilter(const NavQueryFilter2D& filter) {
    if (filters.size() >= kMaxFilters) {
        throw std::invalid_argument("A crowd holds at most 16 filters.");
    }

    const std::size_t index = backend->addFilter(filter);
    filters.push_back(filter);
    return index;
}

void Crowd2D::setFilter(std::size_t index, const NavQueryFilter2D& filter) {
    if (index >= filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(index) + ".");
    }

    backend->setFilter(index, filter);
    filters[index] = filter;
}

std::size_t Crowd2D::shareFilter(const NavQueryFilter2D& filter) {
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

Crowd2D::AgentId Crowd2D::addAgent(const AgentOptions& value) {
    requireOptions(value);
    if (backend->getAgents().size() >= options.maxAgents) {
        throw std::invalid_argument("The crowd is full with its " + std::to_string(options.maxAgents) + " agents, the \"maxAgents\" it was made with.");
    }

    const AgentId id = backend->addAgent(resolve(value));
    agents.insert_or_assign(id, value);
    return id;
}

void Crowd2D::setAgent(AgentId id, const AgentOptions& value) {
    requireAgent(id);
    AgentOptions changed = value;
    changed.position = agents.at(id).position;
    requireOptions(changed);
    backend->setAgent(id, resolve(changed));
    agents.insert_or_assign(id, changed);
}

const Crowd2D::AgentOptions& Crowd2D::getAgentOptions(AgentId id) const {
    requireAgent(id);
    return agents.at(id);
}

void Crowd2D::AgentOptions::check() const {
    const std::array<float, 5> positive{radius, maxSpeed, maxAcceleration, climbSpeed, separationWeight + 1.0F};
    const bool finite = position.isFinite() && std::ranges::all_of(std::array{collisionRange, pathOptimizationRange}, [](std::optional<float> range) { return !range || (std::isfinite(*range) && *range > 0.0F); });
    const bool sized = std::ranges::all_of(positive, [](float number) { return std::isfinite(number) && number > 0.0F; });
    if (!finite || !sized || separationWeight < 0.0F) {
        throw std::invalid_argument("The radius, speeds and acceleration of an agent must be finite numbers above zero, as its ranges where it names them, and its separation weight a finite number of at least zero.");
    }
}

void Crowd2D::requireOptions(const AgentOptions& value) const {
    value.check();
    if (value.radius > options.maxAgentRadius) {
        throw std::invalid_argument("The radius of an agent cannot pass the largest radius of the agents of its crowd.");
    }
    if (value.filter >= filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(value.filter) + ".");
    }
}

Crowd2D::AgentOptions Crowd2D::resolve(const AgentOptions& value) noexcept {
    AgentOptions resolved = value;
    resolved.collisionRange = value.collisionRange.value_or(value.radius * 12.0F);
    resolved.pathOptimizationRange = value.pathOptimizationRange.value_or(value.radius * 30.0F);
    return resolved;
}

bool Crowd2D::removeAgent(AgentId id) {
    agents.erase(id);
    return backend->removeAgent(id);
}

bool Crowd2D::hasAgent(AgentId id) const noexcept {
    return backend->hasAgent(id);
}

std::size_t Crowd2D::getAgentCount() const noexcept {
    return backend->getAgents().size();
}

const std::vector<Crowd2D::AgentId>& Crowd2D::getAgents() const noexcept {
    return backend->getAgents();
}

void Crowd2D::requireAgent(AgentId id) const {
    if (!backend->hasAgent(id)) {
        throw std::invalid_argument("The crowd has no agent " + std::to_string(id) + ".");
    }
}

bool Crowd2D::setTarget(AgentId id, math::Vec2 target) {
    if (!target.isFinite()) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    requireAgent(id);
    return backend->setTarget(id, target);
}

void Crowd2D::setTargets(std::span<const float> values) {
    const std::vector<AgentId>& ids = backend->getAgents();
    if (values.size() < ids.size() * 2) {
        throw std::invalid_argument("The targets of " + std::to_string(ids.size()) + " agents need " + std::to_string(ids.size() * 2) + " numbers, but there are " + std::to_string(values.size()) + ".");
    }

    // One bad target refuses them all, so no agent leaves for a list that the app got an error for.
    const std::span<const float> targets = values.first(ids.size() * 2);
    if (!std::ranges::all_of(targets, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    for (std::size_t index = 0; index < ids.size(); ++index) {
        setTarget(ids[index], {targets[index * 2], targets[index * 2 + 1]});
    }
}

void Crowd2D::setVelocity(AgentId id, math::Vec2 velocity) {
    if (!velocity.isFinite()) {
        throw std::invalid_argument("The velocity of an agent must be a vector of finite numbers.");
    }

    requireAgent(id);
    backend->setVelocity(id, velocity);
}

void Crowd2D::clearTarget(AgentId id) {
    requireAgent(id);
    backend->clearTarget(id);
}

bool Crowd2D::setPosition(AgentId id, math::Vec2 position) {
    if (!position.isFinite()) {
        throw std::invalid_argument("The position of an agent must be a point of finite numbers.");
    }

    requireAgent(id);
    return backend->setPosition(id, position);
}

bool Crowd2D::completeLink(AgentId id) {
    requireAgent(id);
    return backend->completeLink(id);
}

void Crowd2D::step(float deltaSeconds, core::JobSystem* jobs) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The step of a crowd takes a finite number of seconds of at least zero.");
    }

    backend->step(deltaSeconds, jobs);
}

math::Vec2 Crowd2D::getPosition(AgentId id) const {
    requireAgent(id);
    return backend->getPosition(id);
}

math::Vec2 Crowd2D::getVelocity(AgentId id) const {
    requireAgent(id);
    return backend->getVelocity(id);
}

Crowd2D::AgentState Crowd2D::getState(AgentId id) const {
    requireAgent(id);
    return backend->getState(id);
}

bool Crowd2D::isPartial(AgentId id) const {
    requireAgent(id);
    return backend->isPartial(id);
}

std::optional<math::Vec2> Crowd2D::getTarget(AgentId id) const {
    requireAgent(id);
    return backend->getTarget(id);
}

void Crowd2D::readPositions(std::span<float> values) const {
    const std::size_t count = backend->getAgents().size();
    if (values.size() < count * 2) {
        throw std::invalid_argument("The positions of " + std::to_string(count) + " agents need " + std::to_string(count * 2) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    backend->readPositions(values);
}

void Crowd2D::readVelocities(std::span<float> values) const {
    const std::size_t count = backend->getAgents().size();
    if (values.size() < count * 2) {
        throw std::invalid_argument("The velocities of " + std::to_string(count) + " agents need " + std::to_string(count * 2) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    backend->readVelocities(values);
}

const std::vector<Crowd2D::LinkEntry>& Crowd2D::getLinkEntries() const noexcept {
    return backend->getLinkEntries();
}

void Crowd2D::debugDraw(const debug::DebugDrawClient& target) const {
    core::ContractCapabilities::require(drawn, "backend of the crowd", Crowd2DClient::kWithoutDebugDrawing);
    backend->debugDraw(target);
}

} // namespace haylen::navigation2d
