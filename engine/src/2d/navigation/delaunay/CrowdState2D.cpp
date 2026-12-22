#include "2d/navigation/delaunay/CrowdState2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "haylen/core/JobSystem.hpp"

namespace haylen::navigation2d {

Crowd2D::State::State(const NavMesh2D& navMesh, const Options& crowdOptions) : mesh(navMesh.state), options(crowdOptions) {
    if (options.maxAgents == 0 || options.maxAgents > kMaxAgents) {
        throw std::invalid_argument("A crowd holds from 1 to 65535 agents.");
    }
    if (!std::isfinite(options.maxAgentRadius) || options.maxAgentRadius <= 0.0F) {
        throw std::invalid_argument("The largest radius of the agents of a crowd must be a finite number above zero.");
    }
    if (options.pathBudget == 0) {
        throw std::invalid_argument("The path budget of a crowd must be at least 1.");
    }

    // A placement looks farther than the radius, since it also brings back agents that left the mesh.
    placementExtents = math::Vec2{options.maxAgentRadius, options.maxAgentRadius} * 2.0F;
    agents.resize(options.maxAgents);
    ids.reserve(options.maxAgents);
    active.reserve(options.maxAgents);
    requests.reserve(options.maxAgents);
    linkEntries.reserve(options.maxAgents);
    filters.reserve(kMaxFilters);
    filters.emplace_back();
}

std::optional<std::size_t> Crowd2D::State::findSlot(AgentId id) const noexcept {
    const std::size_t slot = id & 0xFFFFU;
    if (slot >= options.maxAgents || !agents[slot].active || agents[slot].generation != (id >> 16U)) {
        return std::nullopt;
    }

    return slot;
}

std::size_t Crowd2D::State::requireSlot(AgentId id) const {
    const std::optional<std::size_t> slot = findSlot(id);
    if (!slot) {
        throw std::invalid_argument("The crowd has no agent " + std::to_string(id) + ".");
    }

    return *slot;
}

NavMesh2D::QueryOptions Crowd2D::State::getQuery(const Agent& agent) const noexcept {
    NavMesh2D::QueryOptions agentQuery;
    agentQuery.filter = &filters[agent.options.filter];
    agentQuery.searchExtents = placementExtents;
    agentQuery.maxPoints = kMaxPathPoints;
    agentQuery.radius = agent.options.radius;
    return agentQuery;
}

void Crowd2D::State::validate(const AgentOptions& agentOptions) const {
    const std::array<float, 5> positive{agentOptions.radius, agentOptions.maxSpeed, agentOptions.maxAcceleration, agentOptions.climbSpeed, agentOptions.separationWeight + 1.0F};
    const bool finite = agentOptions.position.isFinite() && std::isfinite(agentOptions.collisionRange) && std::isfinite(agentOptions.pathOptimizationRange) && agentOptions.collisionRange >= 0.0F && agentOptions.pathOptimizationRange >= 0.0F;
    const bool sized = std::ranges::all_of(positive, [](float value) { return std::isfinite(value) && value > 0.0F; });
    if (!finite || !sized || agentOptions.separationWeight < 0.0F) {
        throw std::invalid_argument("The radius, speeds and acceleration of an agent must be finite numbers above zero, and its ranges and separation weight finite numbers of at least zero.");
    }
    if (agentOptions.radius > options.maxAgentRadius) {
        throw std::invalid_argument("The radius of an agent cannot pass the largest radius of the agents of its crowd.");
    }
    if (agentOptions.filter >= filters.size()) {
        throw std::invalid_argument("The crowd has no filter " + std::to_string(agentOptions.filter) + ".");
    }
}

void Crowd2D::State::rebuildIds() {
    ids.clear();
    for (std::size_t slot = 0; slot < agents.size(); ++slot) {
        if (agents[slot].active) {
            ids.push_back(makeId(slot, agents[slot].generation));
        }
    }
}

void Crowd2D::State::requestPath(std::size_t slot) {
    Agent& agent = agents[slot];
    agent.topologyTime = 0.0F;
    if (!agent.queued) {
        agent.queued = true;
        requests.push_back(slot);
    }
}

std::optional<NavMesh2D::Location> Crowd2D::State::place(const Agent& agent, math::Vec2 point) {
    return query.findNearest(mesh->getGraph(), point, getQuery(agent));
}

void Crowd2D::State::planPaths() {
    // Requests run in the order they came, and the request that passes the budget still finishes.
    const NavGraph2D& graph = mesh->getGraph();
    std::size_t spent = 0;
    while (nextRequest < requests.size() && spent < options.pathBudget) {
        Agent& agent = agents[requests[nextRequest++]];
        agent.queued = false;
        if (!agent.active || agent.state == AgentState::Invalid || (agent.target != Target::Waiting && agent.target != Target::Valid)) {
            continue;
        }

        spent += query.findPath(graph, agent.position, agent.targetPoint, getQuery(agent), agent.path);
        if (agent.path.status == NavMesh2D::Path::Status::Outside) {
            agent.target = Target::Failed;
            continue;
        }

        agent.target = Target::Valid;
        agent.corner = std::min<std::size_t>(1, agent.path.points.size() - 1);
    }

    if (nextRequest * 2 >= requests.size()) {
        requests.erase(requests.begin(), requests.begin() + static_cast<std::ptrdiff_t>(nextRequest));
        nextRequest = 0;
    }
}

void Crowd2D::State::followPath(std::size_t slot, float deltaSeconds) {
    Agent& agent = agents[slot];
    agent.desired = {};
    if (agent.state != AgentState::Walking) {
        return;
    }
    if (agent.target == Target::Velocity) {
        agent.desired = agent.requested;
        return;
    }
    if (agent.target != Target::Valid || agent.path.points.empty()) {
        return;
    }

    if (agent.options.optimizeTopology) {
        agent.topologyTime += deltaSeconds;
        if (agent.topologyTime >= kTopologyInterval) {
            requestPath(slot);
        }
    }

    const std::vector<math::Vec2>& points = agent.path.points;
    const std::vector<std::uint32_t>& links = agent.path.links;
    const float reach = agent.options.radius * kCornerReach;
    const std::size_t last = points.size() - 1;
    while (agent.corner < last && links[agent.corner] == 0 && math::Vec2::distance(agent.position, points[agent.corner]) <= reach) {
        ++agent.corner;
    }

    // An agent at the start of a link crosses it toward the next point of its path, which is the end of the link.
    if (links[agent.corner] != 0 && agent.corner < last && math::Vec2::distance(agent.position, points[agent.corner]) <= reach) {
        const auto found = mesh->links.find(links[agent.corner]);
        const NavLink2D::Kind kind = found != mesh->links.end() ? found->second.link.kind : NavLink2D::Kind::Jump;
        const math::Vec2 start = points[agent.corner];
        const math::Vec2 end = points[agent.corner + 1];
        const float length = math::Vec2::distance(start, end);
        float duration = 0.0F;
        if (kind == NavLink2D::Kind::Jump) {
            duration = length / agent.options.maxSpeed;
        } else if (kind == NavLink2D::Kind::Ladder) {
            duration = length / agent.options.climbSpeed;
        }

        agent.crossing = {.active = true, .waiting = agent.options.linkTraversal == LinkTraversal::Manual, .start = start, .end = end, .time = 0.0F, .duration = duration};
        agent.state = AgentState::OnLink;
        agent.velocity = {};
        linkEntries.push_back({.agent = makeId(slot, agent.generation), .link = links[agent.corner], .kind = kind, .start = start, .end = end});
        ++agent.corner;
        return;
    }

    // A corner that the agent sees past is skipped, so the path shortens as the agent moves.
    const float optimization = agent.options.pathOptimizationRange;
    if (agent.options.optimizeVisibility && agent.corner < last && links[agent.corner] == 0 && math::Vec2::distance(agent.position, points[agent.corner]) <= optimization) {
        if (!query.raycast(mesh->getGraph(), agent.position, points[agent.corner + 1], getQuery(agent))) {
            ++agent.corner;
        }
    }

    const math::Vec2 offset = points[agent.corner] - agent.position;
    const float distance = offset.getLength();
    const bool final = agent.corner == last;
    if (distance <= agent.options.radius * 0.05F) {
        return;
    }

    math::Vec2 direction = offset / distance;
    if (agent.options.anticipateTurns && !final && links[agent.corner] == 0) {
        const math::Vec2 ahead = points[agent.corner + 1] - agent.position;
        const float blend = std::clamp(1.0F - distance / (agent.options.radius * 3.0F), 0.0F, 1.0F) * 0.5F;
        const math::Vec2 turned = direction + (ahead.isZero() ? direction : ahead.getNormalized()) * blend;
        if (!turned.isZero()) {
            direction = turned.getNormalized();
        }
    }

    float speed = agent.options.maxSpeed;
    if (final) {
        speed = std::min(speed, agent.options.maxSpeed * distance / (agent.options.radius * kSlowDown));
    }
    agent.desired = direction * speed;
}

void Crowd2D::State::forEachAgent(core::JobSystem* jobs, void (State::*phase)(Agent&)) {
    // clang-format off
    const auto run = [this, phase](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            (this->*phase)(agents[active[index]]);
        }
    };
    // clang-format on
    if (jobs == nullptr) {
        run(0, active.size());
        return;
    }

    jobs->parallelFor(0, active.size(), kGrainSize, run);
}

void Crowd2D::State::sortAgents() {
    grid.clear();
    for (const std::size_t slot : active) {
        grid.add(agents[slot].position, static_cast<std::uint32_t>(slot));
    }

    grid.build(options.maxAgentRadius * kGridCellRadii);
}

void Crowd2D::State::findNeighbors(Agent& agent) {
    if (agent.state != AgentState::Walking) {
        agent.neighbors.clear();
        return;
    }

    grid.findNearest(agent.position, agent.options.collisionRange, kMaxNeighbors, getSlot(agent), agent.neighbors);
}

void Crowd2D::State::addSeparation(Agent& agent) {
    if (!agent.options.separation || agent.state != AgentState::Walking) {
        return;
    }

    math::Vec2 push;
    std::size_t count = 0;
    const float range = agent.options.collisionRange;
    for (const auto& [distanceSquared, slot] : agent.neighbors) {
        const math::Vec2 away = agent.position - agents[slot].position;
        const float distance = std::sqrt(distanceSquared);
        if (distance > 0.0F) {
            push += away / distance * (1.0F - distance / range);
            ++count;
        }
    }

    if (count > 0) {
        agent.desired = (agent.desired + push * (agent.options.separationWeight * agent.options.maxSpeed / static_cast<float>(count))).clampedLength(agent.options.maxSpeed);
    }
}

void Crowd2D::State::integrate(Agent& agent, float deltaSeconds) {
    if (agent.state != AgentState::Walking) {
        return;
    }

    const math::Vec2 planned = avoidance.getVelocity(agent.avoidanceId);
    agent.velocity = agent.velocity + (planned - agent.velocity).clampedLength(agent.options.maxAcceleration * deltaSeconds);
    agent.start = agent.position;
    agent.position = agent.position + agent.velocity * deltaSeconds;
}

void Crowd2D::State::separate(Agent& agent) {
    agent.displacement = {};
    if (agent.state != AgentState::Walking) {
        return;
    }

    // Agents that overlap push each other apart, each one half of the way, and two on the same spot part to the sides of their way.
    float weight = 0.0F;
    const std::uint32_t self = getSlot(agent);
    for (const auto& [distanceSquared, slot] : agent.neighbors) {
        const Agent& other = agents[slot];
        math::Vec2 away = agent.position - other.position;
        const float reach = agent.options.radius + other.options.radius;
        const float distance = away.getLength();
        if (distance > reach) {
            continue;
        }

        float push = 0.0F;
        if (distance < reach * kSameSpot) {
            away = self > slot ? math::Vec2{-agent.desired.y, agent.desired.x} : math::Vec2{agent.desired.y, -agent.desired.x};
            push = 0.01F;
        } else {
            push = (reach - distance) * 0.5F * kCollisionResolve / distance;
        }

        agent.displacement += away * push;
        weight += 1.0F;
    }

    if (weight > 0.0F) {
        agent.displacement /= weight;
    }
}

void Crowd2D::State::displace(Agent& agent) {
    if (agent.state == AgentState::Walking) {
        agent.position += agent.displacement;
    }
}

void Crowd2D::State::constrain(Agent& agent) {
    if (agent.state != AgentState::Walking) {
        return;
    }

    // The agent slides along the mesh from where the step started to where it moved, so it never crosses a wall.
    const std::optional<NavMesh2D::Location> moved = query.moveAlongSurface(mesh->getGraph(), agent.start, agent.position, getQuery(agent));
    if (!moved) {
        agent.state = AgentState::Invalid;
        agent.velocity = {};
        return;
    }

    agent.position = moved->position;
}

void Crowd2D::State::crossLink(Agent& agent, float deltaSeconds) {
    if (!agent.crossing.active || agent.crossing.waiting) {
        return;
    }

    agent.crossing.time += deltaSeconds;
    const float share = agent.crossing.duration > 0.0F ? std::min(agent.crossing.time / agent.crossing.duration, 1.0F) : 1.0F;
    agent.position = math::Vec2::lerp(agent.crossing.start, agent.crossing.end, share);
    if (share >= 1.0F) {
        agent.crossing = {};
        agent.state = AgentState::Walking;
    }
}

} // namespace haylen::navigation2d
