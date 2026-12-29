#include "haylen/3d/navigation/Agent3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/navigation/AgentComponent3D.hpp"

namespace haylen::navigation3d {

Agent3D::Agent3D(nodes::Component agent) : component(std::move(agent)) {
    if (dynamic_cast<const AgentComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("An agent needs a component of the type \"agent3d\".");
    }
}

// An agent that has not joined checks the point against the mesh that it will join, once its world has it.
bool Agent3D::walkTo(math::Vec3 point) const {
    if (!point.isFinite()) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    const AgentComponent3D::Found found = AgentComponent3D::find(component);
    AgentComponent3D::Agent& agent = *found.agent;
    if (Crowd3D* crowd = AgentComponent3D::findCrowd(agent)) {
        if (!crowd->setTarget(agent.id, agent.place->toMesh(agent.node.getTree(), point))) {
            return false;
        }
    } else if (const std::shared_ptr<const WorldMeshes3D::Place> place = found.pool.findPlace(agent); place && !place->mesh->findNearest(place->toMesh(agent.node.getTree(), point), AgentComponent3D::getQuery(*place, agent.filter))) {
        return false;
    }

    // An app that sends its agent to one place in every frame leaves it on the walk it is on.
    if (!agent.target || math::Vec3::distance(*agent.target, point) > agent.settings.stoppingDistance) {
        agent.beginWalk();
    }

    agent.target = point;
    agent.steering.reset();
    return true;
}

void Agent3D::steer(math::Vec3 velocity) const {
    if (!velocity.isFinite()) {
        throw std::invalid_argument("The velocity of an agent must be a vector of finite numbers.");
    }

    AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    agent.beginWalk();
    agent.target.reset();
    agent.steering = velocity;
    if (Crowd3D* crowd = AgentComponent3D::findCrowd(agent)) {
        crowd->setVelocity(agent.id, velocity);
    }
}

void Agent3D::stop() const {
    AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    agent.target.reset();
    agent.steering.reset();
    if (Crowd3D* crowd = AgentComponent3D::findCrowd(agent)) {
        crowd->clearTarget(agent.id);
    }
}

bool Agent3D::completeLink() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    Crowd3D* crowd = AgentComponent3D::findCrowd(agent);
    return crowd != nullptr && crowd->completeLink(agent.id);
}

std::optional<math::Vec3> Agent3D::getTarget() const {
    return AgentComponent3D::find(component).agent->target;
}

math::Vec3 Agent3D::getVelocity() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    const Crowd3D* crowd = AgentComponent3D::findCrowd(agent);
    return crowd != nullptr ? crowd->getVelocity(agent.id) : math::Vec3{};
}

Crowd3D::AgentState Agent3D::getState() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    const Crowd3D* crowd = AgentComponent3D::findCrowd(agent);
    return crowd != nullptr ? crowd->getState(agent.id) : Crowd3D::AgentState::Invalid;
}

bool Agent3D::isPartial() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    const Crowd3D* crowd = AgentComponent3D::findCrowd(agent);
    return crowd != nullptr && crowd->isPartial(agent.id);
}

NavQueryFilter3D Agent3D::getFilter() const {
    return AgentComponent3D::find(component).agent->filter;
}

void Agent3D::setFilter(const NavQueryFilter3D& filter) const {
    AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    agent.filter = filter;
    agent.changed = true;
}

std::shared_ptr<NavMesh3D> Agent3D::getMesh() const {
    const AgentComponent3D::Found found = AgentComponent3D::find(component);
    const std::shared_ptr<const WorldMeshes3D::Place> place = found.agent->place ? found.agent->place : found.pool.findPlace(*found.agent);
    return place ? place->mesh : nullptr;
}

std::shared_ptr<Crowd3D> Agent3D::getCrowd() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    return agent.place ? agent.place->crowd : nullptr;
}

std::optional<Crowd3D::AgentId> Agent3D::getId() const {
    const AgentComponent3D::Agent& agent = *AgentComponent3D::find(component).agent;
    return agent.place ? std::optional(agent.id) : std::nullopt;
}

core::Connection Agent3D::onArrive(core::Signal<const Arrival&>::Slot slot, core::Signal<const Arrival&>::Options options) const {
    return AgentComponent3D::find(component).agent->arrived.connect(std::move(slot), std::move(options));
}

core::Connection Agent3D::onLink(core::Signal<const Crowd3D::LinkEntry&>::Slot slot, core::Signal<const Crowd3D::LinkEntry&>::Options options) const {
    return AgentComponent3D::find(component).agent->linkReached.connect(std::move(slot), std::move(options));
}

} // namespace haylen::navigation3d
