#include "2d/navigation/WorldMeshes2D.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

std::shared_ptr<Crowd2D> WorldMeshes2D::set(std::string_view name, std::shared_ptr<NavMesh2D> mesh, const Crowd2D::Options& options) {
    auto crowd = std::make_shared<Crowd2D>(*mesh, options);
    auto place = std::make_shared<const Place>(Place{.name = std::string(name), .mesh = std::move(mesh), .crowd = crowd, .maxAgentRadius = options.maxAgentRadius});
    const auto found = std::ranges::find(places, name, [](const std::shared_ptr<const Place>& held) { return std::string_view(held->name); });
    if (found != places.end()) {
        *found = std::move(place);
    } else {
        places.push_back(std::move(place));
    }

    return crowd;
}

void WorldMeshes2D::remove(std::string_view name) {
    std::erase_if(places, [name](const std::shared_ptr<const Place>& held) { return held->name == name; });
}

std::shared_ptr<const WorldMeshes2D::Place> WorldMeshes2D::find(std::string_view name) const {
    for (const std::shared_ptr<const Place>& place : places) {
        if (place->name == name) {
            return place;
        }
    }

    return nullptr;
}

bool WorldMeshes2D::holds(const nodes2d::NodeTree2D& nodes) const noexcept {
    return tree.lock().get() == &nodes;
}

void WorldMeshes2D::step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs) {
    if (!isRunning(clock)) {
        return;
    }

    for (const std::shared_ptr<const Place>& place : places) {
        if (place->crowd->getAgentCount() > 0) {
            place->crowd->step(deltaSeconds, &jobs);
        }
    }
}

bool WorldMeshes2D::isMoving(const core::FrameClock& clock) {
    return isRunning(clock) && std::ranges::any_of(places, [this](const std::shared_ptr<const Place>& place) { return isMoving(*place->crowd); });
}

bool WorldMeshes2D::isRunning(const core::FrameClock& clock) const {
    const std::shared_ptr<nodes2d::NodeTree2D> nodes = tree.lock();
    return !world.isPaused() && nodes && clock.canProcess(nodes->getProcessMode());
}

// An agent on a link moves without a velocity. An agent whose way ends short of its target stands there, so only a way that leads on keeps the crowd moving.
bool WorldMeshes2D::isMoving(const Crowd2D& crowd) {
    const std::vector<Crowd2D::AgentId>& agents = crowd.getAgents();
    velocities.resize(agents.size() * 2);
    crowd.readVelocities(velocities);
    if (std::ranges::any_of(velocities, [](float speed) { return speed > kRestingSpeed || speed < -kRestingSpeed; })) {
        return true;
    }

    // clang-format off
    return std::ranges::any_of(agents, [&crowd](Crowd2D::AgentId agent) {
        const Crowd2D::AgentState agentState = crowd.getState(agent);
        if (agentState == Crowd2D::AgentState::OnLink) {
            return true;
        }

        const std::optional<math::Vec2> target = crowd.getTarget(agent);
        return target && agentState == Crowd2D::AgentState::Walking && !crowd.isPartial(agent) && math::Vec2::distance(crowd.getPosition(agent), *target) > crowd.getAgentOptions(agent).radius;
    });
    // clang-format on
}

} // namespace haylen::navigation2d
