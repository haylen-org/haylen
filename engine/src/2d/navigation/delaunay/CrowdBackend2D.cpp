#include "2d/navigation/delaunay/CrowdBackend2D.hpp"

#include <utility>

#include "2d/navigation/NavigationDrawing2D.hpp"
#include "2d/navigation/delaunay/CrowdState2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/DebugDrawClient.hpp"

namespace haylen::navigation2d::delaunay {

CrowdBackend2D::CrowdBackend2D(std::shared_ptr<NavMeshState2D> mesh, const Crowd2D::Options& options) : state(std::make_unique<CrowdState2D>(std::move(mesh), options)) {}

CrowdBackend2D::~CrowdBackend2D() = default;

std::size_t CrowdBackend2D::addFilter(const NavQueryFilter2D& filter) {
    state->filters.push_back(filter);
    return state->filters.size() - 1;
}

void CrowdBackend2D::setFilter(std::size_t index, const NavQueryFilter2D& filter) {
    state->filters[index] = filter;
}

Crowd2D::AgentId CrowdBackend2D::addAgent(const Crowd2D::AgentOptions& options) {
    std::size_t slot = 0;
    while (state->agents[slot].active) {
        ++slot;
    }

    CrowdState2D::Agent& agent = state->agents[slot];
    const std::uint16_t generation = agent.generation == 0xFFFFU ? std::uint16_t{1} : static_cast<std::uint16_t>(agent.generation + 1);
    agent = {};
    agent.generation = generation;
    agent.neighbors.reserve(CrowdState2D::kMaxNeighbors);
    agent.options = options;

    const std::optional<NavMesh2D::Location> placed = state->place(agent, options.position);
    agent.position = placed ? placed->position : options.position;
    agent.state = placed ? Crowd2D::AgentState::Walking : Crowd2D::AgentState::Invalid;
    state->avoid(agent);
    agent.active = true;

    state->rebuildIds();
    return CrowdState2D::makeId(slot, agent.generation);
}

// Another radius or filter changes the ways that an agent fits through, so the way to its target is planned again while it walks on.
void CrowdBackend2D::setAgent(Crowd2D::AgentId id, const Crowd2D::AgentOptions& options) {
    const std::size_t slot = state->requireSlot(id);
    CrowdState2D::Agent& agent = state->agents[slot];
    const bool replan = agent.options.radius != options.radius || agent.options.filter != options.filter;
    agent.options = options;
    state->avoidance.removeAgent(agent.avoidanceId);
    state->avoid(agent);
    if (agent.target == CrowdState2D::Target::Failed && replan) {
        agent.target = CrowdState2D::Target::Waiting;
    }
    if (replan && (agent.target == CrowdState2D::Target::Waiting || agent.target == CrowdState2D::Target::Valid)) {
        state->requestPath(slot);
    }
}

bool CrowdBackend2D::removeAgent(Crowd2D::AgentId id) {
    const std::optional<std::size_t> slot = state->findSlot(id);
    if (!slot) {
        return false;
    }

    CrowdState2D::Agent& agent = state->agents[*slot];
    state->avoidance.removeAgent(agent.avoidanceId);
    agent.active = false;
    state->rebuildIds();
    return true;
}

bool CrowdBackend2D::hasAgent(Crowd2D::AgentId id) const noexcept {
    return state->findSlot(id).has_value();
}

const std::vector<Crowd2D::AgentId>& CrowdBackend2D::getAgents() const noexcept {
    return state->ids;
}

bool CrowdBackend2D::setTarget(Crowd2D::AgentId id, math::Vec2 target) {
    const std::size_t slot = state->requireSlot(id);
    CrowdState2D::Agent& agent = state->agents[slot];
    const std::optional<NavMesh2D::Location> placed = state->place(agent, target);
    if (!placed) {
        return false;
    }

    agent.targetPoint = placed->position;
    agent.target = CrowdState2D::Target::Waiting;
    agent.path.points.clear();
    agent.path.links.clear();
    agent.corner = 0;
    state->requestPath(slot);
    return true;
}

void CrowdBackend2D::setVelocity(Crowd2D::AgentId id, math::Vec2 velocity) {
    CrowdState2D::Agent& agent = state->agents[state->requireSlot(id)];
    agent.requested = velocity;
    agent.target = CrowdState2D::Target::Velocity;
}

void CrowdBackend2D::clearTarget(Crowd2D::AgentId id) {
    CrowdState2D::Agent& agent = state->agents[state->requireSlot(id)];
    agent.desired = {};
    agent.path.points.clear();
    agent.path.links.clear();
    agent.target = CrowdState2D::Target::None;
}

bool CrowdBackend2D::setPosition(Crowd2D::AgentId id, math::Vec2 position) {
    const std::size_t slot = state->requireSlot(id);
    CrowdState2D::Agent& agent = state->agents[slot];
    const std::optional<NavMesh2D::Location> placed = state->place(agent, position);
    if (!placed) {
        return false;
    }

    // A short move over the mesh keeps the agent on its path at its velocity, and a corner that a wall hides from its new place plans the path again on the way.
    const bool isShort = agent.state == Crowd2D::AgentState::Walking && math::Vec2::distance(agent.position, placed->position) <= *agent.options.pathOptimizationRange;
    if (isShort && state->isOpenWay(agent, agent.position, placed->position)) {
        agent.position = placed->position;
        state->avoidance.setPosition(agent.avoidanceId, agent.position);
        if (agent.target == CrowdState2D::Target::Valid && !agent.path.points.empty() && !state->isOpenWay(agent, agent.position, agent.path.points[agent.corner])) {
            state->requestPath(slot);
        }
        return true;
    }

    agent.position = placed->position;
    agent.velocity = {};
    agent.crossing = {};
    agent.state = Crowd2D::AgentState::Walking;
    state->avoidance.setPosition(agent.avoidanceId, agent.position);
    if (agent.target == CrowdState2D::Target::Waiting || agent.target == CrowdState2D::Target::Valid || agent.target == CrowdState2D::Target::Failed) {
        agent.target = CrowdState2D::Target::Waiting;
        state->requestPath(slot);
    }
    return true;
}

bool CrowdBackend2D::completeLink(Crowd2D::AgentId id) {
    CrowdState2D::Agent& agent = state->agents[state->requireSlot(id)];
    if (!agent.crossing.active || !agent.crossing.waiting) {
        return false;
    }

    agent.crossing.waiting = false;
    agent.crossing.duration = 0.0F;
    return true;
}

void CrowdBackend2D::step(float deltaSeconds, core::JobSystem* jobs) {
    state->linkEntries.clear();
    if (deltaSeconds <= 0.0F) {
        return;
    }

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
    state->forEachAgent(jobs, &CrowdState2D::findNeighbors);
    state->forEachAgent(jobs, &CrowdState2D::addSeparation);

    // Avoidance picks the velocities of every agent from where all of them stand, and agents that do not walk only stand in the way.
    for (const std::size_t slot : state->active) {
        const CrowdState2D::Agent& agent = state->agents[slot];
        state->avoidance.setPosition(agent.avoidanceId, agent.position);
        state->avoidance.setPreferredVelocity(agent.avoidanceId, agent.state == Crowd2D::AgentState::Walking ? agent.desired : math::Vec2{});
    }
    state->avoidance.step(deltaSeconds, jobs);

    for (const std::size_t slot : state->active) {
        state->integrate(state->agents[slot], deltaSeconds);
    }

    // Agents that still overlap push each other apart in a few passes, and every move then slides along the mesh from where the step started.
    for (int iteration = 0; iteration < CrowdState2D::kCollisionIterations; ++iteration) {
        state->forEachAgent(jobs, &CrowdState2D::separate);
        state->forEachAgent(jobs, &CrowdState2D::displace);
    }
    for (const std::size_t slot : state->active) {
        state->constrain(state->agents[slot]);
    }
    for (const std::size_t slot : state->active) {
        state->crossLink(state->agents[slot], deltaSeconds);
    }
}

math::Vec2 CrowdBackend2D::getPosition(Crowd2D::AgentId id) const {
    return state->agents[state->requireSlot(id)].position;
}

math::Vec2 CrowdBackend2D::getVelocity(Crowd2D::AgentId id) const {
    return state->agents[state->requireSlot(id)].velocity;
}

Crowd2D::AgentState CrowdBackend2D::getState(Crowd2D::AgentId id) const {
    return state->agents[state->requireSlot(id)].state;
}

bool CrowdBackend2D::isPartial(Crowd2D::AgentId id) const {
    const CrowdState2D::Agent& agent = state->agents[state->requireSlot(id)];
    return agent.target == CrowdState2D::Target::Failed || (agent.target == CrowdState2D::Target::Valid && agent.path.status == NavMesh2D::Path::Status::Partial);
}

std::optional<math::Vec2> CrowdBackend2D::getTarget(Crowd2D::AgentId id) const {
    const CrowdState2D::Agent& agent = state->agents[state->requireSlot(id)];
    if (agent.target == CrowdState2D::Target::None || agent.target == CrowdState2D::Target::Velocity) {
        return std::nullopt;
    }

    return agent.targetPoint;
}

void CrowdBackend2D::readPositions(std::span<float> values) const {
    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const math::Vec2 position = state->agents[state->ids[index] & 0xFFFFU].position;
        values[index * 2] = position.x;
        values[index * 2 + 1] = position.y;
    }
}

void CrowdBackend2D::readVelocities(std::span<float> values) const {
    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const math::Vec2 velocity = state->agents[state->ids[index] & 0xFFFFU].velocity;
        values[index * 2] = velocity.x;
        values[index * 2 + 1] = velocity.y;
    }
}

const std::vector<Crowd2D::LinkEntry>& CrowdBackend2D::getLinkEntries() const noexcept {
    return state->linkEntries;
}

void CrowdBackend2D::debugDraw(const debug::DebugDrawClient& target) const {
    for (const Crowd2D::AgentId id : state->ids) {
        const CrowdState2D::Agent& agent = state->agents[id & 0xFFFFU];
        math::Color color = NavigationDrawing2D::kWalking;
        if (agent.state == Crowd2D::AgentState::OnLink) {
            color = NavigationDrawing2D::kOnLink;
        } else if (agent.state == Crowd2D::AgentState::Invalid) {
            color = NavigationDrawing2D::kInvalid;
        }

        NavigationDrawing2D::drawRing(target, agent.position, agent.options.radius, NavigationDrawing2D::kRegular, color);
        NavigationDrawing2D::drawLine(target, agent.position, agent.position + agent.velocity, NavigationDrawing2D::kRegular, NavigationDrawing2D::kVelocity);
        if (agent.target == CrowdState2D::Target::None || agent.target == CrowdState2D::Target::Velocity) {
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

} // namespace haylen::navigation2d::delaunay
