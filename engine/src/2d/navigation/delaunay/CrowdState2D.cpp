#include "2d/navigation/delaunay/CrowdState2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/navigation/ApproachSpeed.hpp"

namespace haylen::navigation2d::delaunay {

CrowdState2D::CrowdState2D(std::shared_ptr<NavMeshState2D> navMesh, const Crowd2D::Options& crowdOptions) : mesh(std::move(navMesh)), options(crowdOptions) {
    // A placement looks farther than the radius, since it also brings back agents that left the mesh.
    placementExtents = math::Vec2{options.maxAgentRadius, options.maxAgentRadius} * 2.0F;
    agents.resize(options.maxAgents);
    ids.reserve(options.maxAgents);
    active.reserve(options.maxAgents);
    requests.reserve(options.maxAgents);
    linkEntries.reserve(options.maxAgents);
    filters.reserve(Crowd2D::kMaxFilters);
    filters.emplace_back();
}

std::optional<std::size_t> CrowdState2D::findSlot(Crowd2D::AgentId id) const noexcept {
    const std::size_t slot = id & 0xFFFFU;
    if (slot >= options.maxAgents || !agents[slot].active || agents[slot].generation != (id >> 16U)) {
        return std::nullopt;
    }

    return slot;
}

std::size_t CrowdState2D::requireSlot(Crowd2D::AgentId id) const {
    const std::optional<std::size_t> slot = findSlot(id);
    if (!slot) {
        throw std::invalid_argument("The crowd has no agent " + std::to_string(id) + ".");
    }

    return *slot;
}

NavMesh2D::QueryOptions CrowdState2D::getQuery(const Agent& agent) const noexcept {
    NavMesh2D::QueryOptions agentQuery;
    agentQuery.filter = &filters[agent.options.filter];
    agentQuery.searchExtents = placementExtents;
    agentQuery.maxPoints = Crowd2D::kMaxPathPoints;
    agentQuery.radius = agent.options.radius;
    return agentQuery;
}

void CrowdState2D::rebuildIds() {
    ids.clear();
    for (std::size_t slot = 0; slot < agents.size(); ++slot) {
        if (agents[slot].active) {
            ids.push_back(makeId(slot, agents[slot].generation));
        }
    }
}

void CrowdState2D::avoid(Agent& agent) {
    agent.avoidanceId = avoidance.addAgent({
        .position = agent.position,
        .velocity = agent.velocity,
        .radius = agent.options.radius,
        .maxSpeed = agent.options.maxSpeed,
        .neighborDistance = *agent.options.collisionRange,
        .maxNeighbors = kNeighbors[static_cast<std::size_t>(agent.options.avoidance)],
        .timeHorizon = 2.0F,
        .obstacleTimeHorizon = 1.0F,
    });
}

void CrowdState2D::requestPath(std::size_t slot) {
    Agent& agent = agents[slot];
    agent.topologyTime = 0.0F;
    if (!agent.queued) {
        agent.queued = true;
        requests.push_back(slot);
    }
}

std::optional<NavMesh2D::Location> CrowdState2D::place(const Agent& agent, math::Vec2 point) {
    return query.findNearest(mesh->getGraph(), point, getQuery(agent));
}

bool CrowdState2D::isOpenWay(const Agent& agent, math::Vec2 from, math::Vec2 to) {
    return !query.raycast(mesh->getGraph(), from, to, getQuery(agent));
}

void CrowdState2D::planPaths() {
    // Requests run in the order they came, and the request that passes the budget still finishes.
    const NavGraph2D& graph = mesh->getGraph();
    std::size_t spent = 0;
    while (nextRequest < requests.size() && spent < options.pathBudget) {
        Agent& agent = agents[requests[nextRequest++]];
        agent.queued = false;
        if (!agent.active || agent.state == Crowd2D::AgentState::Invalid || (agent.target != Target::Waiting && agent.target != Target::Valid)) {
            continue;
        }

        // An agent on a link walks on from the end of the link.
        const math::Vec2 from = agent.crossing.active ? agent.crossing.end : agent.position;
        spent += query.findPath(graph, from, agent.targetPoint, getQuery(agent), agent.path);
        agent.graphVersion = mesh->graphVersion;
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

void CrowdState2D::followPath(std::size_t slot, float deltaSeconds) {
    Agent& agent = agents[slot];
    agent.desired = {};
    if (agent.state != Crowd2D::AgentState::Walking) {
        return;
    }
    if (agent.target == Target::Velocity) {
        agent.desired = agent.requested;
        return;
    }
    if (agent.target != Target::Valid || agent.path.points.empty()) {
        return;
    }

    if (agent.options.optimizeTopology || agent.graphVersion != mesh->graphVersion) {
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

        agent.crossing = {.active = true, .waiting = agent.options.linkTraversal == Crowd2D::LinkTraversal::Manual, .start = start, .end = end, .time = 0.0F, .duration = duration};
        agent.state = Crowd2D::AgentState::OnLink;
        agent.velocity = {};
        linkEntries.push_back({.agent = makeId(slot, agent.generation), .link = links[agent.corner], .kind = kind, .from = start, .to = end});
        ++agent.corner;
        return;
    }

    // A corner that the agent passes with its radius on a straight way to the next one is skipped, so the path shortens as the agent moves.
    const float optimization = *agent.options.pathOptimizationRange;
    if (agent.options.optimizeVisibility && agent.corner < last && links[agent.corner] == 0 && math::Vec2::distance(agent.position, points[agent.corner]) <= optimization) {
        if (query.isWayClear(mesh->getGraph(), agent.position, points[agent.corner + 1], getQuery(agent))) {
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
        const navigation::ApproachSpeed approach{.maxSpeed = speed, .maxAcceleration = agent.options.maxAcceleration, .easing = agent.options.radius * kSlowDown};
        speed = approach.at(distance, deltaSeconds);
    }
    agent.desired = direction * speed;
}

void CrowdState2D::forEachAgent(core::JobSystem* jobs, void (CrowdState2D::*phase)(Agent&)) {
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

void CrowdState2D::sortAgents() {
    grid.clear();
    for (const std::size_t slot : active) {
        grid.add(agents[slot].position, static_cast<std::uint32_t>(slot));
    }

    grid.build(options.maxAgentRadius * kGridCellRadii);
}

void CrowdState2D::findNeighbors(Agent& agent) {
    if (agent.state != Crowd2D::AgentState::Walking) {
        agent.neighbors.clear();
        return;
    }

    grid.findNearest(agent.position, *agent.options.collisionRange, kMaxNeighbors, agent.neighbors, [self = getSlot(agent)](std::uint32_t slot) { return slot != self; });
}

void CrowdState2D::addSeparation(Agent& agent) {
    if (!agent.options.separation || agent.state != Crowd2D::AgentState::Walking) {
        return;
    }

    math::Vec2 push;
    std::size_t count = 0;
    const float range = *agent.options.collisionRange;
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

void CrowdState2D::integrate(Agent& agent, float deltaSeconds) {
    if (agent.state != Crowd2D::AgentState::Walking) {
        return;
    }

    const math::Vec2 planned = avoidance.getVelocity(agent.avoidanceId);
    agent.velocity = agent.velocity + (planned - agent.velocity).clampedLength(agent.options.maxAcceleration * deltaSeconds);
    agent.start = agent.position;
    agent.position = agent.position + agent.velocity * deltaSeconds;
}

void CrowdState2D::separate(Agent& agent) {
    agent.displacement = {};
    if (agent.state != Crowd2D::AgentState::Walking) {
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

void CrowdState2D::displace(Agent& agent) {
    if (agent.state == Crowd2D::AgentState::Walking) {
        agent.position += agent.displacement;
    }
}

void CrowdState2D::constrain(Agent& agent) {
    if (agent.state != Crowd2D::AgentState::Walking) {
        return;
    }

    // The agent slides along the mesh from where the step started to where it moved, so it never crosses a wall.
    const std::optional<NavMesh2D::Location> moved = query.moveAlongSurface(mesh->getGraph(), agent.start, agent.position, getQuery(agent));
    if (!moved) {
        agent.state = Crowd2D::AgentState::Invalid;
        agent.velocity = {};
        return;
    }

    agent.position = moved->position;
}

void CrowdState2D::crossLink(Agent& agent, float deltaSeconds) {
    if (!agent.crossing.active || agent.crossing.waiting) {
        return;
    }

    agent.crossing.time += deltaSeconds;
    const float share = agent.crossing.duration > 0.0F ? std::min(agent.crossing.time / agent.crossing.duration, 1.0F) : 1.0F;
    agent.position = math::Vec2::lerp(agent.crossing.start, agent.crossing.end, share);
    if (share >= 1.0F) {
        agent.crossing = {};
        agent.state = Crowd2D::AgentState::Walking;
    }
}

} // namespace haylen::navigation2d::delaunay
