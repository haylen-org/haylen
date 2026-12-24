#include "3d/navigation/WorldMeshes3D.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

math::Vec3 WorldMeshes3D::Place::toMesh(const nodes3d::NodeTree3D& nodes, math::Vec3 position) const noexcept {
    return (nodes.toGlobal(position) - origin).toVec3();
}

math::Vec3 WorldMeshes3D::Place::toTree(const nodes3d::NodeTree3D& nodes, math::Vec3 point) const noexcept {
    return nodes.toLocal(origin + math::DVec3::fromVec3(point));
}

std::shared_ptr<Crowd3D> WorldMeshes3D::set(std::string_view name, std::shared_ptr<NavMesh3D> mesh, const Crowd3D::Options& options, const std::optional<math::DVec3>& origin) {
    const std::shared_ptr<const nodes3d::NodeTree3D> nodes = tree.lock();
    auto crowd = std::make_shared<Crowd3D>(*mesh, options);
    auto place = std::make_shared<const Place>(Place{.name = std::string(name), .mesh = std::move(mesh), .crowd = crowd, .maxAgentRadius = options.maxAgentRadius, .origin = origin.value_or(nodes ? nodes->getOrigin() : math::DVec3{})});
    const auto found = std::ranges::find(places, name, [](const std::shared_ptr<const Place>& held) { return std::string_view(held->name); });
    if (found != places.end()) {
        *found = std::move(place);
    } else {
        places.push_back(std::move(place));
    }

    return crowd;
}

void WorldMeshes3D::remove(std::string_view name) {
    std::erase_if(places, [name](const std::shared_ptr<const Place>& held) { return held->name == name; });
}

std::shared_ptr<const WorldMeshes3D::Place> WorldMeshes3D::find(std::string_view name) const {
    for (const std::shared_ptr<const Place>& place : places) {
        if (place->name == name) {
            return place;
        }
    }

    return nullptr;
}

std::optional<math::Vec3> WorldMeshes3D::findOffset(const NavMesh3D& mesh) const {
    const auto found = std::ranges::find_if(places, [&mesh](const std::shared_ptr<const Place>& held) { return held->mesh.get() == &mesh; });
    return getOffset(found != places.end() ? found->get() : nullptr);
}

std::optional<math::Vec3> WorldMeshes3D::findOffset(const Crowd3D& crowd) const {
    const auto found = std::ranges::find_if(places, [&crowd](const std::shared_ptr<const Place>& held) { return held->crowd.get() == &crowd; });
    return getOffset(found != places.end() ? found->get() : nullptr);
}

std::optional<math::Vec3> WorldMeshes3D::getOffset(const Place* place) const noexcept {
    const std::shared_ptr<const nodes3d::NodeTree3D> nodes = tree.lock();
    return place != nullptr && nodes ? std::optional(place->toTree(*nodes, {})) : std::nullopt;
}

bool WorldMeshes3D::holds(const nodes3d::NodeTree3D& nodes) const noexcept {
    return tree.lock().get() == &nodes;
}

void WorldMeshes3D::step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs) {
    if (!isRunning(clock)) {
        return;
    }

    for (const std::shared_ptr<const Place>& place : places) {
        if (place->crowd->getAgentCount() > 0) {
            place->crowd->step(deltaSeconds, &jobs);
        }
    }
}

bool WorldMeshes3D::isMoving(const core::FrameClock& clock) {
    return isRunning(clock) && std::ranges::any_of(places, [this](const std::shared_ptr<const Place>& place) { return isMoving(*place->crowd); });
}

bool WorldMeshes3D::isRunning(const core::FrameClock& clock) const {
    const std::shared_ptr<nodes3d::NodeTree3D> nodes = tree.lock();
    return !world.isPaused() && nodes && clock.canProcess(nodes->getProcessMode());
}

// An agent on a link moves without a velocity. An agent whose way ends short of its target stands there, so only a way that leads on keeps the crowd moving.
bool WorldMeshes3D::isMoving(const Crowd3D& crowd) {
    const std::vector<Crowd3D::AgentId>& agents = crowd.getAgents();
    velocities.resize(agents.size() * 3);
    crowd.readVelocities(velocities);
    if (std::ranges::any_of(velocities, [](float speed) { return speed > kRestingSpeed || speed < -kRestingSpeed; })) {
        return true;
    }

    // clang-format off
    return std::ranges::any_of(agents, [&crowd](Crowd3D::AgentId agent) {
        const Crowd3D::AgentState agentState = crowd.getState(agent);
        if (agentState == Crowd3D::AgentState::OnLink) {
            return true;
        }

        const std::optional<math::Vec3> target = crowd.getTarget(agent);
        return target && agentState == Crowd3D::AgentState::Walking && !crowd.isPartial(agent) && math::Vec3::distance(crowd.getPosition(agent), *target) > crowd.getAgentOptions(agent).radius;
    });
    // clang-format on
}

} // namespace haylen::navigation3d
