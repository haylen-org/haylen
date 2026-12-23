#include "3d/navigation/recast/CrowdBackend3D.hpp"

#include <DetourCommon.h>

#include <algorithm>
#include <array>
#include <utility>

#include "3d/navigation/NavigationDrawing3D.hpp"
#include "3d/navigation/recast/CrowdState.hpp"
#include "3d/navigation/recast/DetourVector.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/DebugDrawClient.hpp"

namespace haylen::navigation3d::recast {

CrowdBackend3D::CrowdBackend3D(std::shared_ptr<NavMeshState> mesh, const Crowd3D::Options& options) : state(std::make_unique<CrowdState>(std::move(mesh), options)) {}

CrowdBackend3D::~CrowdBackend3D() = default;

std::size_t CrowdBackend3D::addFilter(const NavQueryFilter3D& filter) {
    state->filters.emplace_back(filter);
    return state->filters.size() - 1;
}

void CrowdBackend3D::setFilter(std::size_t index, const NavQueryFilter3D& filter) {
    state->filters[index] = AreaFilter(filter);
}

Crowd3D::AgentId CrowdBackend3D::addAgent(const Crowd3D::AgentOptions& options) {
    std::size_t slot = 0;
    while (state->agents[slot].active) {
        ++slot;
    }

    CrowdState::Agent& agent = state->agents[slot];
    agent.options = options;

    const AreaFilter& filter = state->getFilter(agent);
    const std::array<float, 3> position = DetourVector::of(options.position);
    std::array<float, 3> nearest = position;
    dtPolyRef polygon = 0;
    if (dtStatusFailed(state->getMainWorkspace().query->findNearestPoly(position.data(), state->placementExtents.data(), &filter, &polygon, nearest.data()))) {
        nearest = position;
        polygon = 0;
    }

    agent.corridor.reset(polygon, nearest.data());
    agent.boundary.reset();
    agent.partial = false;
    agent.topologyTime = 0.0F;
    agent.replanTime = 0.0F;
    agent.neighborCount = 0;
    agent.cornerCount = 0;
    agent.desired = {};
    agent.planned = {};
    agent.velocity = {};
    agent.position = nearest;
    agent.desiredSpeed = 0.0F;
    agent.state = polygon != 0 ? Crowd3D::AgentState::Walking : Crowd3D::AgentState::Invalid;
    agent.target = CrowdState::Target::None;
    agent.crossing = {};
    agent.generation = static_cast<std::uint16_t>(agent.generation + 1);
    if (agent.generation == 0) {
        agent.generation = 1;
    }
    agent.active = true;

    state->rebuildIds();
    return CrowdState::makeId(slot, agent.generation);
}

// The walls near the agent are looked for again in its new range, and another filter plans the way to its target again.
void CrowdBackend3D::setAgent(Crowd3D::AgentId id, const Crowd3D::AgentOptions& options) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    const bool replan = agent.options.filter != options.filter;
    agent.options = options;
    agent.boundary.reset();
    if (replan && agent.target != CrowdState::Target::None && agent.target != CrowdState::Target::Velocity && agent.targetPolygon != 0) {
        state->requestTarget(agent, agent.targetPolygon, agent.targetPosition, true);
    }
}

bool CrowdBackend3D::removeAgent(Crowd3D::AgentId id) {
    const std::optional<std::size_t> slot = state->findSlot(id);
    if (!slot) {
        return false;
    }

    state->agents[*slot].active = false;
    state->rebuildIds();
    return true;
}

bool CrowdBackend3D::hasAgent(Crowd3D::AgentId id) const noexcept {
    return state->findSlot(id).has_value();
}

const std::vector<Crowd3D::AgentId>& CrowdBackend3D::getAgents() const noexcept {
    return state->ids;
}

bool CrowdBackend3D::setTarget(Crowd3D::AgentId id, math::Vec3 target) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    const std::array<float, 3> point = DetourVector::of(target);
    std::array<float, 3> nearest = point;
    dtPolyRef polygon = 0;
    state->getMainWorkspace().query->findNearestPoly(point.data(), state->placementExtents.data(), &state->getFilter(agent), &polygon, nearest.data());
    if (polygon == 0) {
        return false;
    }

    state->requestTarget(agent, polygon, nearest, false);
    return true;
}

void CrowdBackend3D::setVelocity(Crowd3D::AgentId id, math::Vec3 velocity) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    agent.targetPolygon = 0;
    agent.targetPosition = DetourVector::of(velocity);
    agent.pathRequest = DT_PATHQ_INVALID;
    agent.replan = false;
    agent.target = CrowdState::Target::Velocity;
}

void CrowdBackend3D::clearTarget(Crowd3D::AgentId id) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    agent.targetPolygon = 0;
    agent.targetPosition = {};
    agent.desired = {};
    agent.pathRequest = DT_PATHQ_INVALID;
    agent.replan = false;
    agent.target = CrowdState::Target::None;
}

bool CrowdBackend3D::setPosition(Crowd3D::AgentId id, math::Vec3 position) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    const std::array<float, 3> point = DetourVector::of(position);
    std::array<float, 3> nearest = point;
    dtPolyRef polygon = 0;
    state->getMainWorkspace().query->findNearestPoly(point.data(), state->placementExtents.data(), &state->getFilter(agent), &polygon, nearest.data());
    if (polygon == 0) {
        return false;
    }

    // A short move over the mesh takes the start of the corridor along, so the agent goes on along its path at its velocity.
    const float range = agent.options.pathOptimizationRange;
    const bool isShort = agent.state == Crowd3D::AgentState::Walking && dtVdistSqr(agent.position.data(), nearest.data()) <= range * range;
    if (isShort && agent.corridor.movePosition(nearest.data(), state->getMainWorkspace().query.get(), &state->getFilter(agent)) && dtVdist2D(agent.corridor.getPos(), nearest.data()) <= kReachedDistance) {
        dtVcopy(agent.position.data(), agent.corridor.getPos());
        return true;
    }

    agent.corridor.reset(polygon, nearest.data());
    agent.boundary.reset();
    agent.position = nearest;
    agent.velocity = {};
    agent.crossing = {};
    agent.state = Crowd3D::AgentState::Walking;
    if (agent.target != CrowdState::Target::None && agent.target != CrowdState::Target::Velocity && agent.targetPolygon != 0) {
        state->requestTarget(agent, agent.targetPolygon, agent.targetPosition, false);
    }
    return true;
}

bool CrowdBackend3D::completeLink(Crowd3D::AgentId id) {
    CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    if (!agent.crossing.active || !agent.crossing.waiting) {
        return false;
    }

    agent.crossing.waiting = false;
    agent.crossing.duration = 0.0F;
    return true;
}

void CrowdBackend3D::step(float deltaSeconds, core::JobSystem* jobs) {
    if (jobs != nullptr) {
        state->addWorkspaces(jobs->getWorkerCount() + 1);
    }

    state->active.clear();
    for (std::size_t slot = 0; slot < state->options.maxAgents; ++slot) {
        if (state->agents[slot].active) {
            state->active.push_back(slot);
        }
    }

    state->forEachAgent(jobs, &CrowdState::checkPath, deltaSeconds);
    state->updateRequests();
    state->optimizeTopology(deltaSeconds);

    state->grid->clear();
    for (std::size_t index = 0; index < state->active.size(); ++index) {
        const CrowdState::Agent& agent = state->agents[state->active[index]];
        const float radius = agent.options.radius;
        state->grid->addItem(static_cast<unsigned short>(index), agent.position[0] - radius, agent.position[2] - radius, agent.position[0] + radius, agent.position[2] + radius);
    }

    state->forEachAgent(jobs, &CrowdState::findNeighbors, deltaSeconds);
    state->forEachAgent(jobs, &CrowdState::findCorners, deltaSeconds);
    state->enterLinks();
    state->forEachAgent(jobs, &CrowdState::steer, deltaSeconds);
    state->forEachAgent(jobs, &CrowdState::plan, deltaSeconds);
    state->forEachAgent(jobs, &CrowdState::integrate, deltaSeconds);
    for (int iteration = 0; iteration < CrowdState::kCollisionIterations; ++iteration) {
        state->forEachAgent(jobs, &CrowdState::separate, deltaSeconds);
        state->forEachAgent(jobs, &CrowdState::displace, deltaSeconds);
    }
    state->forEachAgent(jobs, &CrowdState::constrain, deltaSeconds);
    state->crossLinks(deltaSeconds);
}

math::Vec3 CrowdBackend3D::getPosition(Crowd3D::AgentId id) const {
    return DetourVector::toVec3(state->agents[state->requireSlot(id)].position.data());
}

math::Vec3 CrowdBackend3D::getVelocity(Crowd3D::AgentId id) const {
    return DetourVector::toVec3(state->agents[state->requireSlot(id)].velocity.data());
}

Crowd3D::AgentState CrowdBackend3D::getState(Crowd3D::AgentId id) const {
    return state->agents[state->requireSlot(id)].state;
}

bool CrowdBackend3D::isPartial(Crowd3D::AgentId id) const {
    const CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    return agent.target == CrowdState::Target::Failed || (agent.target != CrowdState::Target::None && agent.target != CrowdState::Target::Velocity && agent.partial);
}

std::optional<math::Vec3> CrowdBackend3D::getTarget(Crowd3D::AgentId id) const {
    const CrowdState::Agent& agent = state->agents[state->requireSlot(id)];
    if (agent.target == CrowdState::Target::None || agent.target == CrowdState::Target::Velocity) {
        return std::nullopt;
    }

    return DetourVector::toVec3(agent.targetPosition.data());
}

void CrowdBackend3D::readPositions(std::span<float> values) const {
    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const CrowdState::Agent& agent = state->agents[state->ids[index] & 0xFFFFU];
        std::copy(agent.position.begin(), agent.position.end(), values.begin() + static_cast<std::ptrdiff_t>(index * 3));
    }
}

void CrowdBackend3D::readVelocities(std::span<float> values) const {
    for (std::size_t index = 0; index < state->ids.size(); ++index) {
        const CrowdState::Agent& agent = state->agents[state->ids[index] & 0xFFFFU];
        std::copy(agent.velocity.begin(), agent.velocity.end(), values.begin() + static_cast<std::ptrdiff_t>(index * 3));
    }
}

const std::vector<Crowd3D::LinkEntry>& CrowdBackend3D::getLinkEntries() const noexcept {
    return state->linkEntries;
}

// The agents draw from the moment they join the crowd until they leave it, whether the crowd steps or not.
void CrowdBackend3D::debugDraw(const debug::DebugDrawClient& target) const {
    const math::Vec3 lift{0.0F, NavigationDrawing3D::kLift, 0.0F};
    for (const CrowdState::Agent& agent : state->agents) {
        if (!agent.active) {
            continue;
        }

        const math::Vec3 position = DetourVector::toVec3(agent.position.data());
        math::Color color = NavigationDrawing3D::kWalking;
        if (agent.state == Crowd3D::AgentState::OnLink) {
            color = NavigationDrawing3D::kOnLink;
        } else if (agent.state == Crowd3D::AgentState::Invalid) {
            color = NavigationDrawing3D::kInvalid;
        }

        NavigationDrawing3D::drawCylinder(target, position, agent.options.radius, agent.options.height, NavigationDrawing3D::kRegular, color);
        target.drawLine(position + lift, position + lift + DetourVector::toVec3(agent.velocity.data()), NavigationDrawing3D::kRegular, NavigationDrawing3D::kVelocity);
        if (agent.target == CrowdState::Target::None || agent.target == CrowdState::Target::Velocity) {
            continue;
        }

        // The path runs from the agent through the corners ahead of it, and the target shows as a cross where the path should end.
        math::Vec3 previous = position + lift;
        for (std::size_t corner = 0; corner < agent.cornerCount; ++corner) {
            const math::Vec3 next = DetourVector::toVec3(&agent.corners[corner * 3]) + lift;
            target.drawLine(previous, next, NavigationDrawing3D::kRegular, NavigationDrawing3D::kPath);
            previous = next;
        }

        const bool partial = agent.target == CrowdState::Target::Failed || agent.partial;
        const math::Color goal = partial ? NavigationDrawing3D::kInvalid : NavigationDrawing3D::kPath;
        const math::Vec3 point = DetourVector::toVec3(agent.targetPosition.data()) + lift;
        const float size = agent.options.radius * 0.5F;
        target.drawLine(point - math::Vec3{size, 0.0F, size}, point + math::Vec3{size, 0.0F, size}, NavigationDrawing3D::kThick, goal);
        target.drawLine(point - math::Vec3{size, 0.0F, -size}, point + math::Vec3{size, 0.0F, -size}, NavigationDrawing3D::kThick, goal);
    }
}

} // namespace haylen::navigation3d::recast
