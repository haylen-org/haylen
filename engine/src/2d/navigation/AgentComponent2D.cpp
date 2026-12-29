#include "2d/navigation/AgentComponent2D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::navigation2d {

void AgentComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("AgentComponent2D");
    type.defaults();
    type.field<&Settings::mesh>("mesh", {.flags = saved});
    type.field<&Settings::radius>("radius", {.flags = saved});
    type.field<&Settings::maxSpeed>("maxSpeed", {.flags = saved, .unit = "units per second"});
    type.field<&Settings::maxAcceleration>("maxAcceleration", {.flags = saved});
    type.field<&Settings::collisionRange>("collisionRange", {.flags = saved});
    type.field<&Settings::pathOptimizationRange>("pathOptimizationRange", {.flags = saved});
    type.field<&Settings::separationWeight>("separationWeight", {.flags = saved});
    type.field<&Settings::avoidance>("avoidance", {.flags = saved});
    type.field<&Settings::anticipateTurns>("anticipateTurns", {.flags = saved});
    type.field<&Settings::optimizeVisibility>("optimizeVisibility", {.flags = saved});
    type.field<&Settings::optimizeTopology>("optimizeTopology", {.flags = saved});
    type.field<&Settings::separation>("separation", {.flags = saved});
    type.field<&Settings::linkTraversal>("linkTraversal", {.flags = saved});
    type.field<&Settings::climbSpeed>("climbSpeed", {.flags = saved, .unit = "units per second"});
    type.field<&Settings::movesNode>("movesNode", {.flags = saved});
    type.field<&Settings::turnSpeed>("turnSpeed", {.flags = saved, .unit = "radians per second"});
    type.field<&Settings::stoppingDistance>("stoppingDistance", {.flags = saved});
}

Crowd2D::AgentOptions AgentComponent2D::Settings::toOptions() const noexcept {
    return {
        .position = {},
        .radius = radius,
        .maxSpeed = maxSpeed,
        .maxAcceleration = maxAcceleration,
        .collisionRange = collisionRange,
        .pathOptimizationRange = pathOptimizationRange,
        .separationWeight = separationWeight,
        .avoidance = avoidance,
        .anticipateTurns = anticipateTurns,
        .optimizeVisibility = optimizeVisibility,
        .optimizeTopology = optimizeTopology,
        .separation = separation,
        .linkTraversal = linkTraversal,
        .climbSpeed = climbSpeed,
    };
}

AgentComponent2D::AgentComponent2D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes2D> worlds) : ComponentType(types.add<Settings>()), meshes(std::move(worlds)), notices(std::make_unique<std::vector<Notice>>()) {}

AgentComponent2D::Found AgentComponent2D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    const auto& pool = static_cast<const Pool&>(place.pool);
    return {.pool = pool, .agent = pool.at(place.index)};
}

NavMesh2D::QueryOptions AgentComponent2D::getQuery(const WorldMeshes2D::Place& place, const Agent& agent) noexcept {
    const float reach = place.maxAgentRadius * 2.0F;
    return {.filter = &agent.filter, .searchExtents = {reach, reach}, .radius = agent.settings.radius};
}

core::Connection AgentComponent2D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Agent2D agent(component);
    // clang-format off
    if (nodes::ComponentEvents::read<Agent2D::Event>(*this, event) == Agent2D::Event::Arrive) {
        return agent.onArrive([slot = std::move(slot)](const Agent2D::Arrival& arrival) {
            slot(core::Variant::fromMap({{"position", core::Variant::of(arrival.position)}, {"partial", core::Variant::of(arrival.partial)}}));
        }, nodes::ComponentEvents::convert<const Agent2D::Arrival&>(std::move(options)));
    }

    return agent.onLink([slot = std::move(slot)](const Crowd2D::LinkEntry& entry) {
        slot(core::Variant::fromMap({
            {"link", core::Variant::of(entry.link)},
            {"kind", core::Variant::of(core::EnumNames<NavLink2D::Kind>::name(entry.kind))},
            {"start", core::Variant::of(entry.start)},
            {"end", core::Variant::of(entry.end)},
        }));
    }, nodes::ComponentEvents::convert<const Crowd2D::LinkEntry&>(std::move(options)));
    // clang-format on
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> AgentComponent2D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes2d::NodeTree2D&>(tree));
}

void AgentComponent2D::finishPhase(nodes::Phase, float) const {
    core::FailureList failures;
    for (const Notice& notice : *notices) {
        if (notice.agent->removed) {
            continue;
        }

        try {
            if (notice.arrival) {
                notice.agent->arrived.emit(*notice.arrival);
            } else {
                notice.agent->linkReached.emit(notice.link);
            }
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    notices->clear();
    failures.raise();
}

void AgentComponent2D::leaveCrowd(Agent& agent) {
    if (agent.place) {
        agent.place->crowd->removeAgent(agent.id);
        agent.place.reset();
    }
}

// A target with no mesh near it ends the walk where it starts, as one that no way reaches does.
void AgentComponent2D::join(const std::shared_ptr<Agent>& agent, const std::shared_ptr<const WorldMeshes2D::Place>& place) const {
    const math::Vec2 position = agent->node.getWorldPosition();
    if (!place->mesh->findNearest(position, getQuery(*place, *agent))) {
        return;
    }

    Crowd2D& crowd = *place->crowd;
    Crowd2D::AgentOptions options = agent->settings.toOptions();
    options.position = position;
    try {
        options.filter = crowd.shareFilter(agent->filter);
        agent->id = crowd.addAgent(options);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The agent of the node \"" + agent->node.getPath() + "\" does not join the crowd of its mesh. " + error.what());
    }

    agent->place = place;
    agent->placed = position;
    agent->nodePlaced = true;
    agent->changed = false;
    agent->beginWalk();
    if (agent->steering) {
        crowd.setVelocity(agent->id, *agent->steering);
    } else if (agent->target && !crowd.setTarget(agent->id, *agent->target)) {
        endWalk(agent, true);
    }
}

// An agent that the app moved off the mesh, or whose mesh went away under it, leaves its crowd and joins again once the mesh is near its node.
bool AgentComponent2D::update(Agent& agent) {
    Crowd2D& crowd = *agent.place->crowd;
    if (agent.changed) {
        Crowd2D::AgentOptions options = agent.settings.toOptions();
        agent.changed = false;
        try {
            options.filter = crowd.shareFilter(agent.filter);
            crowd.setAgent(agent.id, options);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("The agent of the node \"" + agent.node.getPath() + "\" does not take its new values. " + error.what());
        }
    }

    // An agent that crosses a link goes over it by itself, also when the app moves its node.
    const math::Vec2 position = agent.node.getWorldPosition();
    const Crowd2D::AgentState state = crowd.getState(agent.id);
    const bool moved = agent.settings.movesNode ? agent.nodePlaced && math::Vec2::distance(position, agent.placed) > kMovedDistance : state != Crowd2D::AgentState::OnLink;
    const bool lost = state == Crowd2D::AgentState::Invalid;
    if ((moved || lost) && !crowd.setPosition(agent.id, position)) {
        leaveCrowd(agent);
        return false;
    }

    if (moved || lost) {
        agent.reached.reset();
    }

    return true;
}

void AgentComponent2D::placeNode(Agent& agent, float deltaSeconds) {
    const Crowd2D& crowd = *agent.place->crowd;
    const nodes2d::Node2D parent = agent.node.getParent();
    agent.nodePlaced = !parent.isValid() || parent.getWorldTransform().isInvertible();
    if (!agent.nodePlaced) {
        return;
    }

    agent.node.setWorldPosition(crowd.getPosition(agent.id));
    agent.placed = agent.node.getWorldPosition();

    const math::Vec2 velocity = crowd.getVelocity(agent.id);
    if (agent.settings.turnSpeed <= 0.0F || velocity.getLength() < agent.settings.maxSpeed * kTurningSpeed) {
        return;
    }

    const float rotation = agent.node.getWorldRotation();
    const float turn = math::Math::wrapAngle(velocity.getAngle() - rotation);
    const float limit = agent.settings.turnSpeed * deltaSeconds;
    agent.node.setWorldRotation(rotation + std::clamp(turn, -limit, limit));
}

void AgentComponent2D::checkArrival(const std::shared_ptr<Agent>& agent, std::span<const std::shared_ptr<Agent>> agents, float deltaSeconds) const {
    const Crowd2D& crowd = *agent->place->crowd;
    if (!agent->target || crowd.getState(agent->id) != Crowd2D::AgentState::Walking) {
        agent->standing = 0.0F;
        return;
    }

    const std::optional<math::Vec2> target = crowd.getTarget(agent->id);
    const float distance = target ? math::Vec2::distance(crowd.getPosition(agent->id), *target) : 0.0F;
    if (target && distance <= agent->settings.stoppingDistance) {
        endWalk(agent, false);
        return;
    }

    if (!target || crowd.isPartial(agent->id)) {
        const bool stands = !target || crowd.getVelocity(agent->id).getLength() < agent->settings.maxSpeed * kTurningSpeed;
        agent->standing = stands ? agent->standing + deltaSeconds : 0.0F;
        if (agent->standing >= kStandingTime) {
            endWalk(agent, true);
        }

        return;
    }

    if (distance < agent->nearest - agent->settings.radius * kCloser) {
        agent->nearest = distance;
        agent->standing = 0.0F;
        return;
    }

    // An agent in a queue asks again after each while, so many of them cost little.
    const float turns = std::floor(agent->standing / kStandingTime);
    agent->standing += deltaSeconds;
    if (std::floor(agent->standing / kStandingTime) > turns && isHeldOff(*agent, *target, agents)) {
        endWalk(agent, false);
    }
}

bool AgentComponent2D::isHeldOff(const Agent& agent, math::Vec2 target, std::span<const std::shared_ptr<Agent>> agents) {
    const Crowd2D& crowd = *agent.place->crowd;
    const math::Vec2 position = crowd.getPosition(agent.id);
    const float distance = math::Vec2::distance(position, target);

    // clang-format off
    return std::ranges::any_of(agents, [&](const std::shared_ptr<Agent>& other) {
        if (other.get() == &agent || other->place != agent.place || other->steering) {
            return false;
        }

        // Agents keep apart as they walk around each other, so one that holds another off leaves less room between them than a third one takes.
        const float together = agent.settings.radius + other->settings.radius;
        const float room = together + agent.settings.radius * 2.0F;
        const math::Vec2 stands = crowd.getPosition(other->id);
        if (math::Vec2::distance(position, stands) >= room) {
            return false;
        }

        const auto isThere = [&target, together](math::Vec2 point) { return math::Vec2::distance(point, target) < together; };
        if (other->target) {
            const std::optional<math::Vec2> goal = crowd.getTarget(other->id);
            return distance < room && goal && isThere(*goal) && other->standing >= kStandingTime;
        }

        const bool nearer = math::Vec2::distance(stands, target) < distance;
        return nearer && (isThere(stands) || (other->reached && isThere(*other->reached)));
    });
    // clang-format on
}

void AgentComponent2D::endWalk(const std::shared_ptr<Agent>& agent, bool partial) const {
    agent->beginWalk();
    agent->target.reset();
    agent->reached = agent->place->crowd->getTarget(agent->id);
    agent->place->crowd->clearTarget(agent->id);
    notices->push_back({.agent = agent, .arrival = Agent2D::Arrival{.position = agent->place->crowd->getPosition(agent->id), .partial = partial}});
}

AgentComponent2D::Pool::Pool(const AgentComponent2D& agentType, nodes2d::NodeTree2D& owner) : ComponentPool(agentType), agentComponent(agentType), tree(owner) {}

AgentComponent2D::Pool::~Pool() {
    for (const std::shared_ptr<Agent>& agent : agents) {
        leaveCrowd(*agent);
    }
}

void AgentComponent2D::Pool::add(const nodes::Node& node) {
    auto agent = std::make_shared<Agent>();
    agent->node = nodes2d::Node2D::from(node);
    agents.push_back(std::move(agent));
}

void AgentComponent2D::Pool::remove(std::size_t index) {
    leaveCrowd(*agents[index]);
    agents[index]->removed = true;
    agents[index] = std::move(agents.back());
    agents.pop_back();
}

void AgentComponent2D::Pool::apply(std::size_t index) {
    Agent& agent = *agents[index];
    agent.settings.toOptions().check();
    const auto isPositive = [](float value) { return std::isfinite(value) && value > 0.0F; };
    if (!std::isfinite(agent.settings.turnSpeed) || agent.settings.turnSpeed < 0.0F) {
        throw std::invalid_argument("The property \"turnSpeed\" of the \"agent2d\" component takes a finite number of radians per second of at least zero.");
    }
    if (!isPositive(agent.settings.stoppingDistance)) {
        throw std::invalid_argument("The property \"stoppingDistance\" of the \"agent2d\" component takes a finite number above zero.");
    }

    agent.changed = true;
}

void AgentComponent2D::Pool::copy(std::size_t index, const nodes::Node& node) {
    ComponentPool::copy(index, node);
    const Agent& source = *agents[index];
    Agent& made = *agents.back();
    made.filter = source.filter;
    made.target = source.target;
    made.steering = source.steering;
}

std::shared_ptr<const WorldMeshes2D::Place> AgentComponent2D::Pool::findPlace(const Agent& agent) const {
    const std::shared_ptr<const WorldMeshes2D> world = agentComponent.meshes->find(tree);
    return world ? world->find(agent.settings.mesh) : nullptr;
}

void AgentComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<const WorldMeshes2D> world = agentComponent.meshes->find(tree);
    for (std::size_t index = 0; index < agents.size(); ++index) {
        const std::shared_ptr<Agent>& agent = agents[index];
        const bool active = batch.active[index] != 0;
        const std::shared_ptr<const WorldMeshes2D::Place> place = world && active ? world->find(agent->settings.mesh) : nullptr;
        if (agent->place != place) {
            leaveCrowd(*agent);
        }
        if (!place) {
            continue;
        }

        if (!agent->place) {
            agentComponent.join(agent, place);
            continue;
        }
        if (!update(*agent)) {
            continue;
        }

        if (agent->settings.movesNode) {
            placeNode(*agent, batch.deltaSeconds);
        }

        agentComponent.checkArrival(agent, agents, batch.deltaSeconds);
    }

    if (!world) {
        return;
    }

    for (const std::shared_ptr<const WorldMeshes2D::Place>& place : world->getPlaces()) {
        for (const Crowd2D::LinkEntry& entry : place->crowd->getLinkEntries()) {
            const auto found = std::ranges::find_if(agents, [&place, &entry](const std::shared_ptr<Agent>& agent) { return agent->place == place && agent->id == entry.agent; });
            if (found != agents.end()) {
                agentComponent.notices->push_back({.agent = *found, .link = entry});
            }
        }
    }
}

// An agent on its way keeps the frames coming, also while it stands short of its target until its walk ends.
bool AgentComponent2D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < agents.size(); ++index) {
        if (active[index] != 0 && agents[index]->place && (agents[index]->target || agents[index]->steering)) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::navigation2d
