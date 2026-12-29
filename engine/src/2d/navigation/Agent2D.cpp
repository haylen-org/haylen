#include "haylen/2d/navigation/Agent2D.hpp"

#include <stdexcept>
#include <utility>

#include "2d/navigation/AgentComponent2D.hpp"

namespace haylen::navigation2d {

Agent2D::Agent2D(nodes::Component agent) : component(std::move(agent)) {
    if (dynamic_cast<const AgentComponent2D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("An agent needs a component of the type \"agent2d\".");
    }
}

// An agent that has not joined checks the point against the mesh that it will join, once its world has it.
bool Agent2D::walkTo(math::Vec2 point) const {
    if (!point.isFinite()) {
        throw std::invalid_argument("The target of an agent must be a point of finite numbers.");
    }

    const AgentComponent2D::Found found = AgentComponent2D::find(component);
    AgentComponent2D::Agent& agent = *found.agent;
    if (Crowd2D* crowd = AgentComponent2D::findCrowd(agent)) {
        if (!crowd->setTarget(agent.id, point)) {
            return false;
        }
    } else if (const std::shared_ptr<const WorldMeshes2D::Place> place = found.pool.findPlace(agent); place && !place->mesh->findNearest(point, AgentComponent2D::getQuery(*place, agent))) {
        return false;
    }

    // An app that sends its agent to one place in every frame leaves it on the walk it is on.
    if (!agent.target || math::Vec2::distance(*agent.target, point) > agent.settings.stoppingDistance) {
        agent.beginWalk();
    }

    agent.target = point;
    agent.steering.reset();
    return true;
}

void Agent2D::steer(math::Vec2 velocity) const {
    if (!velocity.isFinite()) {
        throw std::invalid_argument("The velocity of an agent must be a vector of finite numbers.");
    }

    AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    agent.beginWalk();
    agent.target.reset();
    agent.steering = velocity;
    if (Crowd2D* crowd = AgentComponent2D::findCrowd(agent)) {
        crowd->setVelocity(agent.id, velocity);
    }
}

void Agent2D::stop() const {
    AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    agent.target.reset();
    agent.steering.reset();
    if (Crowd2D* crowd = AgentComponent2D::findCrowd(agent)) {
        crowd->clearTarget(agent.id);
    }
}

bool Agent2D::completeLink() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    Crowd2D* crowd = AgentComponent2D::findCrowd(agent);
    return crowd != nullptr && crowd->completeLink(agent.id);
}

std::optional<math::Vec2> Agent2D::getTarget() const {
    return AgentComponent2D::find(component).agent->target;
}

math::Vec2 Agent2D::getVelocity() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    const Crowd2D* crowd = AgentComponent2D::findCrowd(agent);
    return crowd != nullptr ? crowd->getVelocity(agent.id) : math::Vec2{};
}

Crowd2D::AgentState Agent2D::getState() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    const Crowd2D* crowd = AgentComponent2D::findCrowd(agent);
    return crowd != nullptr ? crowd->getState(agent.id) : Crowd2D::AgentState::Invalid;
}

bool Agent2D::isPartial() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    const Crowd2D* crowd = AgentComponent2D::findCrowd(agent);
    return crowd != nullptr && crowd->isPartial(agent.id);
}

NavQueryFilter2D Agent2D::getFilter() const {
    return AgentComponent2D::find(component).agent->filter;
}

void Agent2D::setFilter(const NavQueryFilter2D& filter) const {
    AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    agent.filter = filter;
    agent.changed = true;
}

std::shared_ptr<NavMesh2D> Agent2D::getMesh() const {
    const AgentComponent2D::Found found = AgentComponent2D::find(component);
    const std::shared_ptr<const WorldMeshes2D::Place> place = found.agent->place ? found.agent->place : found.pool.findPlace(*found.agent);
    return place ? place->mesh : nullptr;
}

std::shared_ptr<Crowd2D> Agent2D::getCrowd() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    return agent.place ? agent.place->crowd : nullptr;
}

std::optional<Crowd2D::AgentId> Agent2D::getId() const {
    const AgentComponent2D::Agent& agent = *AgentComponent2D::find(component).agent;
    return agent.place ? std::optional(agent.id) : std::nullopt;
}

core::Connection Agent2D::onArrive(core::Signal<const Arrival&>::Slot slot, core::Signal<const Arrival&>::Options options) const {
    return AgentComponent2D::find(component).agent->arrived.connect(std::move(slot), std::move(options));
}

core::Connection Agent2D::onLink(core::Signal<const Crowd2D::LinkEntry&>::Slot slot, core::Signal<const Crowd2D::LinkEntry&>::Options options) const {
    return AgentComponent2D::find(component).agent->linkReached.connect(std::move(slot), std::move(options));
}

} // namespace haylen::navigation2d
