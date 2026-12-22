#include "haylen/2d/navigation/Crowd2D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

#include "2d/navigation/NavigationDrawing2D.hpp"
#include "2d/navigation/delaunay/CrowdState2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/DebugDrawClient.hpp"

namespace haylen::navigation2d {

const Crowd2D::Options Crowd2D::kDefaultOptions{};

Crowd2D::Crowd2D(const NavMesh2D& mesh, const Options& options) : state(std::make_unique<State>(mesh, options)) {}

Crowd2D::~Crowd2D() = default;

std::size_t Crowd2D::addFilter(const NavQueryFilter2D& filter) {
    if (state->filters.size() >= kMaxFilters) {
        throw std::invalid_argument("A crowd holds at most 16 filters.");
    }

    state->filters.push_back(filter);
    return state->filters.size() - 1;
}

void Crowd2D::setFilter(std::size_t index, const NavQueryFilter2D& filter) {
    if (index >= state->filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(index) + ".");
    }

    state->filters[index] = filter;
}

Crowd2D::AgentId Crowd2D::addAgent(const AgentOptions& options) {
    state->validate(options);

    std::size_t slot = 0;
    while (slot < state->options.maxAgents && state->agents[slot].active) {
        ++slot;
    }
    if (slot == state->options.maxAgents) {
        throw std::invalid_argument("The crowd is full with its " + std::to_string(state->options.maxAgents) + " agents, the \"maxAgents\" it was made with.");
    }

    State::Agent& agent = state->agents[slot];
    const std::uint16_t generation = agent.generation == 0xFFFFU ? std::uint16_t{1} : static_cast<std::uint16_t>(agent.generation + 1);
    agent = {};
    agent.generation = generation;
    agent.neighbors.reserve(State::kMaxNeighbors);
    agent.options = options;
    if (agent.options.collisionRange == 0.0F) {
        agent.options.collisionRange = options.radius * 12.0F;
    }
    if (agent.options.pathOptimizationRange == 0.0F) {
        agent.options.pathOptimizationRange = options.radius * 30.0F;
    }

    const std::optional<NavMesh2D::Location> placed = state->place(agent, options.position);
    agent.position = placed ? placed->position : options.position;
    agent.state = placed ? AgentState::Walking : AgentState::Invalid;
    agent.avoidanceId = state->avoidance.addAgent({
        .position = agent.position,
        .velocity = {},
        .radius = options.radius,
        .maxSpeed = options.maxSpeed,
        .neighborDistance = agent.options.collisionRange,
        .maxNeighbors = State::kNeighbors[static_cast<std::size_t>(options.avoidance)],
        .timeHorizon = 2.0F,
        .obstacleTimeHorizon = 1.0F,
    });
    agent.active = true;

    state->rebuildIds();
    return State::makeId(slot, agent.generation);
}

bool Crowd2D::removeAgent(AgentId id) {
    const std::optional<std::size_t> slot = state->findSlot(id);
    if (!slot) {
        return false;
    }

    State::Agent& agent = state->agents[*slot];
    state->avoidance.removeAgent(agent.avoidanceId);
    agent.active = false;
    state->rebuildIds();
    return true;
}

bool Crowd2D::hasAgent(AgentId id) const noexcept {
    return state->findSlot(id).has_value();
}

std::size_t Crowd2D::getAgentCount() const noexcept {
    return state->ids.size();
}

const std::vector<Crowd2D::AgentId>& Crowd2D::getAgents() const noexcept {
    return state->ids;
}

bool Crowd2D::setTarget(AgentId id, math::Vec2 target) {
    if (!target.isFinite()) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    const std::size_t slot = state->requireSlot(id);
    State::Agent& agent = state->agents[slot];
    const std::optional<NavMesh2D::Location> placed = state->place(agent, target);
    if (!placed) {
        return false;
    }

    agent.targetPoint = placed->position;
    agent.target = State::Target::Waiting;
    agent.path.points.clear();
    agent.path.links.clear();
    agent.corner = 0;
    state->requestPath(slot);
    return true;
}

void Crowd2D::setTargets(std::span<const float> values) {
    if (values.size() < state->ids.size() * 2) {
        throw std::invalid_argument("The targets of " + std::to_string(state->ids.size()) + " agents need " + std::to_string(state->ids.size() * 2) + " numbers, but there are " + std::to_string(values.size()) + ".");
    }

    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        setTarget(state->ids[index], {values[index * 2], values[index * 2 + 1]});
    }
}

void Crowd2D::setVelocity(AgentId id, math::Vec2 velocity) {
    if (!velocity.isFinite()) {
        throw std::invalid_argument("The velocity of an agent must be a vector of finite numbers.");
    }

    State::Agent& agent = state->agents[state->requireSlot(id)];
    agent.requested = velocity;
    agent.target = State::Target::Velocity;
}

void Crowd2D::clearTarget(AgentId id) {
    State::Agent& agent = state->agents[state->requireSlot(id)];
    agent.desired = {};
    agent.path.points.clear();
    agent.path.links.clear();
    agent.target = State::Target::None;
}

bool Crowd2D::setPosition(AgentId id, math::Vec2 position) {
    if (!position.isFinite()) {
        throw std::invalid_argument("The position of an agent must be a point of finite numbers.");
    }

    const std::size_t slot = state->requireSlot(id);
    State::Agent& agent = state->agents[slot];
    const std::optional<NavMesh2D::Location> placed = state->place(agent, position);
    if (!placed) {
        return false;
    }

    agent.position = placed->position;
    agent.velocity = {};
    agent.crossing = {};
    agent.state = AgentState::Walking;
    state->avoidance.setPosition(agent.avoidanceId, agent.position);
    if (agent.target == State::Target::Waiting || agent.target == State::Target::Valid || agent.target == State::Target::Failed) {
        agent.target = State::Target::Waiting;
        state->requestPath(slot);
    }
    return true;
}

bool Crowd2D::completeLink(AgentId id) {
    State::Agent& agent = state->agents[state->requireSlot(id)];
    if (!agent.crossing.active || !agent.crossing.waiting) {
        return false;
    }

    agent.crossing.waiting = false;
    agent.crossing.duration = 0.0F;
    return true;
}

void Crowd2D::step(float deltaSeconds, core::JobSystem* jobs) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The step of a crowd takes a finite number of seconds of at least zero.");
    }

    state->linkEntries.clear();
    state->active.clear();
    for (std::size_t slot = 0; slot < state->options.maxAgents; ++slot) {
        if (state->agents[slot].active) {
            state->active.push_back(slot);
        }
    }

    state->planPaths();
    for (const std::size_t slot : state->active) {
        state->followPath(slot, deltaSeconds);
    }

    // Each agent finds its closest neighbors once, through the grid of the positions where the step starts, for its separation and for the push apart.
    state->sortAgents();
    state->forEachAgent(jobs, &State::findNeighbors);
    state->forEachAgent(jobs, &State::addSeparation);

    // Avoidance picks the velocities of every agent from where all of them stand, and agents that do not walk only stand in the way.
    for (const std::size_t slot : state->active) {
        const State::Agent& agent = state->agents[slot];
        state->avoidance.setPosition(agent.avoidanceId, agent.position);
        state->avoidance.setPreferredVelocity(agent.avoidanceId, agent.state == AgentState::Walking ? agent.desired : math::Vec2{});
    }
    state->avoidance.step(deltaSeconds, jobs);

    for (const std::size_t slot : state->active) {
        state->integrate(state->agents[slot], deltaSeconds);
    }

    // Agents that still overlap push each other apart in a few passes, and every move then slides along the mesh from where the step started.
    for (int iteration = 0; iteration < State::kCollisionIterations; ++iteration) {
        state->forEachAgent(jobs, &State::separate);
        state->forEachAgent(jobs, &State::displace);
    }
    for (const std::size_t slot : state->active) {
        state->constrain(state->agents[slot]);
    }
    for (const std::size_t slot : state->active) {
        state->crossLink(state->agents[slot], deltaSeconds);
    }
}

math::Vec2 Crowd2D::getPosition(AgentId id) const {
    return state->agents[state->requireSlot(id)].position;
}

math::Vec2 Crowd2D::getVelocity(AgentId id) const {
    return state->agents[state->requireSlot(id)].velocity;
}

Crowd2D::AgentState Crowd2D::getState(AgentId id) const {
    return state->agents[state->requireSlot(id)].state;
}

bool Crowd2D::isPartial(AgentId id) const {
    const State::Agent& agent = state->agents[state->requireSlot(id)];
    return agent.target == State::Target::Failed || (agent.target == State::Target::Valid && agent.path.status == NavMesh2D::Path::Status::Partial);
}

std::optional<math::Vec2> Crowd2D::getTarget(AgentId id) const {
    const State::Agent& agent = state->agents[state->requireSlot(id)];
    if (agent.target == State::Target::None || agent.target == State::Target::Velocity) {
        return std::nullopt;
    }

    return agent.targetPoint;
}

void Crowd2D::readPositions(std::span<float> values) const {
    if (values.size() < state->ids.size() * 2) {
        throw std::invalid_argument("The positions of " + std::to_string(state->ids.size()) + " agents need " + std::to_string(state->ids.size() * 2) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const math::Vec2 position = state->agents[state->ids[index] & 0xFFFFU].position;
        values[index * 2] = position.x;
        values[index * 2 + 1] = position.y;
    }
}

void Crowd2D::readVelocities(std::span<float> values) const {
    if (values.size() < state->ids.size() * 2) {
        throw std::invalid_argument("The velocities of " + std::to_string(state->ids.size()) + " agents need " + std::to_string(state->ids.size() * 2) + " numbers, but there is room for " + std::to_string(values.size()) + ".");
    }

    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const math::Vec2 velocity = state->agents[state->ids[index] & 0xFFFFU].velocity;
        values[index * 2] = velocity.x;
        values[index * 2 + 1] = velocity.y;
    }
}

const std::vector<Crowd2D::LinkEntry>& Crowd2D::getLinkEntries() const noexcept {
    return state->linkEntries;
}

void Crowd2D::debugDraw(const debug::DebugDrawClient& target) const {
    for (const AgentId id : state->ids) {
        const State::Agent& agent = state->agents[id & 0xFFFFU];
        math::Color color = NavigationDrawing2D::kWalking;
        if (agent.state == AgentState::OnLink) {
            color = NavigationDrawing2D::kOnLink;
        } else if (agent.state == AgentState::Invalid) {
            color = NavigationDrawing2D::kInvalid;
        }

        NavigationDrawing2D::drawRing(target, agent.position, agent.options.radius, NavigationDrawing2D::kRegular, color);
        NavigationDrawing2D::drawLine(target, agent.position, agent.position + agent.velocity, NavigationDrawing2D::kRegular, NavigationDrawing2D::kVelocity);
        if (agent.target == State::Target::None || agent.target == State::Target::Velocity) {
            continue;
        }

        // The path runs from the agent through the corners ahead of it, and the target shows as a cross where the path should end.
        math::Vec2 previous = agent.position;
        for (std::size_t corner = agent.corner; corner < agent.path.points.size(); ++corner) {
            NavigationDrawing2D::drawLine(target, previous, agent.path.points[corner], NavigationDrawing2D::kRegular, NavigationDrawing2D::kPath);
            previous = agent.path.points[corner];
        }

        const math::Color goal = isPartial(id) ? NavigationDrawing2D::kInvalid : NavigationDrawing2D::kPath;
        const float size = agent.options.radius * 0.5F;
        NavigationDrawing2D::drawLine(target, agent.targetPoint - math::Vec2{size, size}, agent.targetPoint + math::Vec2{size, size}, NavigationDrawing2D::kThick, goal);
        NavigationDrawing2D::drawLine(target, agent.targetPoint - math::Vec2{size, -size}, agent.targetPoint + math::Vec2{size, -size}, NavigationDrawing2D::kThick, goal);
    }
}

} // namespace haylen::navigation2d
