#include "3d/navigation/AgentComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::navigation3d {

void AgentComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("AgentComponent3D");
    type.defaults();
    type.field<&Settings::mesh>("mesh", {.flags = saved});
    type.field<&Settings::radius>("radius", {.flags = saved, .unit = "meters"});
    type.field<&Settings::height>("height", {.flags = saved, .unit = "meters"});
    type.field<&Settings::maxSpeed>("maxSpeed", {.flags = saved, .unit = "meters per second"});
    type.field<&Settings::maxAcceleration>("maxAcceleration", {.flags = saved, .unit = "meters per second squared"});
    type.field<&Settings::collisionRange>("collisionRange", {.flags = saved, .unit = "meters"});
    type.field<&Settings::pathOptimizationRange>("pathOptimizationRange", {.flags = saved, .unit = "meters"});
    type.field<&Settings::separationWeight>("separationWeight", {.flags = saved});
    type.field<&Settings::avoidance>("avoidance", {.flags = saved});
    type.field<&Settings::anticipateTurns>("anticipateTurns", {.flags = saved});
    type.field<&Settings::optimizeVisibility>("optimizeVisibility", {.flags = saved});
    type.field<&Settings::optimizeTopology>("optimizeTopology", {.flags = saved});
    type.field<&Settings::separation>("separation", {.flags = saved});
    type.field<&Settings::linkTraversal>("linkTraversal", {.flags = saved});
    type.field<&Settings::jumpHeight>("jumpHeight", {.flags = saved, .unit = "meters"});
    type.field<&Settings::climbSpeed>("climbSpeed", {.flags = saved, .unit = "meters per second"});
    type.field<&Settings::movesNode>("movesNode", {.flags = saved});
    type.field<&Settings::turnSpeed>("turnSpeed", {.flags = saved, .unit = "radians per second"});
    type.field<&Settings::stoppingDistance>("stoppingDistance", {.flags = saved, .unit = "meters"});
}

Crowd3D::AgentOptions AgentComponent3D::Settings::toOptions() const noexcept {
    return {
        .position = {},
        .radius = radius,
        .height = height,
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
        .jumpHeight = jumpHeight,
        .climbSpeed = climbSpeed,
    };
}

AgentComponent3D::AgentComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes3D> worlds) : ComponentType(types.add<Settings>()), meshes(std::move(worlds)), notices(std::make_unique<std::vector<Notice>>()) {}

AgentComponent3D::Found AgentComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    const auto& pool = static_cast<const Pool&>(place.pool);
    return {.pool = pool, .agent = pool.at(place.index)};
}

NavMesh3D::QueryOptions AgentComponent3D::getQuery(const WorldMeshes3D::Place& place, const NavQueryFilter3D& filter) noexcept {
    const float reach = place.maxAgentRadius * 2.0F;
    return {.filter = &filter, .searchExtents = {reach, place.maxAgentRadius * 1.5F, reach}};
}

core::Connection AgentComponent3D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    const Agent3D agent(component);
    // clang-format off
    if (nodes::ComponentEvents::read<Agent3D::Event>(*this, event) == Agent3D::Event::Arrive) {
        return agent.onArrive([slot = std::move(slot)](const Agent3D::Arrival& arrival) {
            slot(core::Variant::fromMap({{"position", core::Variant::of(arrival.position)}, {"partial", core::Variant::of(arrival.partial)}}));
        }, nodes::ComponentEvents::convert<const Agent3D::Arrival&>(std::move(options)));
    }

    return agent.onLink([slot = std::move(slot)](const Crowd3D::LinkEntry& entry) {
        slot(core::Variant::fromMap({
            {"link", core::Variant::of(entry.link)},
            {"kind", core::Variant::of(core::EnumNames<NavLink3D::Kind>::name(entry.kind))},
            {"start", core::Variant::of(entry.start)},
            {"end", core::Variant::of(entry.end)},
        }));
    }, nodes::ComponentEvents::convert<const Crowd3D::LinkEntry&>(std::move(options)));
    // clang-format on
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> AgentComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

void AgentComponent3D::finishPhase(nodes::Phase, float) const {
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

void AgentComponent3D::leaveCrowd(Agent& agent) {
    if (agent.place) {
        agent.place->crowd->removeAgent(agent.id);
        agent.place.reset();
    }
}

// A target with no mesh near it ends the walk where it starts, as one that no way reaches does.
void AgentComponent3D::join(const std::shared_ptr<Agent>& agent, const std::shared_ptr<const WorldMeshes3D::Place>& place) const {
    const nodes3d::NodeTree3D& tree = agent->node.getTree();
    const math::Vec3 stands = agent->node.getWorldPosition();
    const math::Vec3 position = place->toMesh(tree, stands);
    if (!place->mesh->findNearest(position, getQuery(*place, agent->filter))) {
        return;
    }

    Crowd3D& crowd = *place->crowd;
    Crowd3D::AgentOptions options = agent->settings.toOptions();
    options.position = position;
    try {
        options.filter = crowd.shareFilter(agent->filter);
        agent->id = crowd.addAgent(options);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The agent of the node \"" + agent->node.getPath() + "\" does not join the crowd of its mesh. " + error.what());
    }

    agent->place = place;
    agent->placed = stands;
    agent->nodePlaced = true;
    agent->changed = false;
    agent->beginWalk();
    if (agent->steering) {
        crowd.setVelocity(agent->id, *agent->steering);
    } else if (agent->target && !crowd.setTarget(agent->id, place->toMesh(tree, *agent->target))) {
        endWalk(agent, true);
    }
}

// An agent that the app moved off the mesh, or whose mesh went away under it, leaves its crowd and joins again once the mesh is near its node.
bool AgentComponent3D::update(Agent& agent) {
    Crowd3D& crowd = *agent.place->crowd;
    if (agent.changed) {
        Crowd3D::AgentOptions options = agent.settings.toOptions();
        agent.changed = false;
        try {
            options.filter = crowd.shareFilter(agent.filter);
            crowd.setAgent(agent.id, options);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("The agent of the node \"" + agent.node.getPath() + "\" does not take its new values. " + error.what());
        }
    }

    // An agent that crosses a link goes over it by itself, also when the app moves its node.
    const math::Vec3 position = getStand(agent);
    const Crowd3D::AgentState state = crowd.getState(agent.id);
    const bool moved = agent.settings.movesNode ? agent.nodePlaced && math::Vec3::distance(position, agent.placed) > kMovedDistance : state != Crowd3D::AgentState::OnLink;
    const bool lost = state == Crowd3D::AgentState::Invalid;
    if ((moved || lost) && !crowd.setPosition(agent.id, agent.place->toMesh(agent.node.getTree(), position))) {
        leaveCrowd(agent);
        return false;
    }

    if (moved || lost) {
        agent.reached.reset();
    }

    return true;
}

math::Vec3 AgentComponent3D::getStand(const Agent& agent) {
    math::Vec3 position = agent.node.getWorldPosition();
    if (agent.settings.movesNode) {
        return position;
    }

    const float ground = agent.getPosition().y;
    if (std::abs(position.y - ground) <= agent.settings.height) {
        position.y = ground;
    }

    return position;
}

void AgentComponent3D::placeNode(Agent& agent, float deltaSeconds) {
    const Crowd3D& crowd = *agent.place->crowd;
    agent.nodePlaced = nodes3d::NodePlacer3D::placeInWorld(agent.node, agent.getPosition());
    if (!agent.nodePlaced) {
        return;
    }

    agent.placed = agent.node.getWorldPosition();

    const math::Vec3 velocity = crowd.getVelocity(agent.id);
    const float speed = math::Vec2{velocity.x, velocity.z}.getLength();
    if (agent.settings.turnSpeed <= 0.0F || speed < agent.settings.maxSpeed * kTurningSpeed) {
        return;
    }

    const math::Quat rotation = agent.node.getWorldRotation();
    const math::Vec3 forward = rotation.rotate(math::Vec3::forward());
    const float turn = math::Math::wrapAngle(math::Math::atan2(-velocity.x, -velocity.z) - math::Math::atan2(-forward.x, -forward.z));
    const float limit = agent.settings.turnSpeed * deltaSeconds;
    agent.node.setWorldRotation(math::Quat::fromAxisAngle(math::Vec3::up(), std::clamp(turn, -limit, limit)) * rotation);
}

void AgentComponent3D::checkArrival(const std::shared_ptr<Agent>& agent, std::span<const std::shared_ptr<Agent>> agents, float deltaSeconds) const {
    const Crowd3D& crowd = *agent->place->crowd;
    if (!agent->target || crowd.getState(agent->id) != Crowd3D::AgentState::Walking) {
        agent->standing = 0.0F;
        return;
    }

    const std::optional<math::Vec3> target = crowd.getTarget(agent->id);
    const float distance = target ? math::Vec3::distance(crowd.getPosition(agent->id), *target) : 0.0F;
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

bool AgentComponent3D::isHeldOff(const Agent& agent, math::Vec3 target, std::span<const std::shared_ptr<Agent>> agents) {
    const Crowd3D& crowd = *agent.place->crowd;
    const math::Vec3 position = crowd.getPosition(agent.id);
    const float distance = math::Vec3::distance(position, target);

    // clang-format off
    return std::ranges::any_of(agents, [&](const std::shared_ptr<Agent>& other) {
        if (other.get() == &agent || other->place != agent.place || other->steering) {
            return false;
        }

        // Agents keep apart as they walk around each other, so one that holds another off leaves less room between them than a third one takes.
        const float together = agent.settings.radius + other->settings.radius;
        const float room = together + agent.settings.radius * 2.0F;
        const math::Vec3 stands = crowd.getPosition(other->id);
        if (math::Vec3::distance(position, stands) >= room) {
            return false;
        }

        const auto isThere = [&target, together](math::Vec3 point) { return math::Vec3::distance(point, target) < together; };
        if (other->target) {
            const std::optional<math::Vec3> goal = crowd.getTarget(other->id);
            return distance < room && goal && isThere(*goal) && other->standing >= kStandingTime;
        }

        const bool nearer = math::Vec3::distance(stands, target) < distance;
        return nearer && (isThere(stands) || (other->reached && isThere(*other->reached)));
    });
    // clang-format on
}

void AgentComponent3D::endWalk(const std::shared_ptr<Agent>& agent, bool partial) const {
    agent->beginWalk();
    agent->target.reset();
    agent->reached = agent->place->crowd->getTarget(agent->id);
    agent->place->crowd->clearTarget(agent->id);
    notices->push_back({.agent = agent, .arrival = Agent3D::Arrival{.position = agent->getPosition(), .partial = partial}});
}

// The mesh and its crowd stay as the origin of the tree moves, and only what the agents keep of the tree moves along.
AgentComponent3D::Pool::Pool(const AgentComponent3D& agentType, nodes3d::NodeTree3D& owner) : ComponentPool(agentType), agentComponent(agentType), tree(owner) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) {
        for (const std::shared_ptr<Agent>& agent : agents) {
            agent->placed = shift.offset.rebase(agent->placed);
            if (agent->target) {
                agent->target = shift.offset.rebase(*agent->target);
            }
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    // clang-format on
}

AgentComponent3D::Pool::~Pool() {
    shifted.disconnect();
    for (const std::shared_ptr<Agent>& agent : agents) {
        leaveCrowd(*agent);
    }
}

void AgentComponent3D::Pool::add(const nodes::Node& node) {
    auto agent = std::make_shared<Agent>();
    agent->node = nodes3d::Node3D::from(node);
    agents.push_back(std::move(agent));
}

void AgentComponent3D::Pool::remove(std::size_t index) {
    leaveCrowd(*agents[index]);
    agents[index]->removed = true;
    agents[index] = std::move(agents.back());
    agents.pop_back();
}

void AgentComponent3D::Pool::apply(std::size_t index) {
    Agent& agent = *agents[index];
    agent.settings.toOptions().check();
    const auto isPositive = [](float value) { return std::isfinite(value) && value > 0.0F; };
    if (!std::isfinite(agent.settings.turnSpeed) || agent.settings.turnSpeed < 0.0F) {
        throw std::invalid_argument("The property \"turnSpeed\" of the \"agent3d\" component takes a finite number of radians per second of at least zero.");
    }
    if (!isPositive(agent.settings.stoppingDistance)) {
        throw std::invalid_argument("The property \"stoppingDistance\" of the \"agent3d\" component takes a finite number of meters above zero.");
    }

    agent.changed = true;
}

void AgentComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    ComponentPool::copy(index, node);
    const Agent& source = *agents[index];
    Agent& made = *agents.back();
    made.filter = source.filter;
    made.target = source.target;
    made.steering = source.steering;
}

std::shared_ptr<const WorldMeshes3D::Place> AgentComponent3D::Pool::findPlace(const Agent& agent) const {
    const std::shared_ptr<const WorldMeshes3D> world = agentComponent.meshes->find(tree);
    return world ? world->find(agent.settings.mesh) : nullptr;
}

void AgentComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<const WorldMeshes3D> world = agentComponent.meshes->find(tree);
    for (std::size_t index = 0; index < agents.size(); ++index) {
        const std::shared_ptr<Agent>& agent = agents[index];
        const bool active = batch.active[index] != 0;
        const std::shared_ptr<const WorldMeshes3D::Place> place = world && active ? world->find(agent->settings.mesh) : nullptr;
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

    for (const std::shared_ptr<const WorldMeshes3D::Place>& place : world->getPlaces()) {
        for (const Crowd3D::LinkEntry& entry : place->crowd->getLinkEntries()) {
            const auto found = std::ranges::find_if(agents, [&place, &entry](const std::shared_ptr<Agent>& agent) { return agent->place == place && agent->id == entry.agent; });
            if (found != agents.end()) {
                Crowd3D::LinkEntry reached = entry;
                reached.start = place->toTree(tree, entry.start);
                reached.end = place->toTree(tree, entry.end);
                agentComponent.notices->push_back({.agent = *found, .link = reached});
            }
        }
    }
}

// An agent on its way keeps the frames coming, also while it stands short of its target until its walk ends.
bool AgentComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < agents.size(); ++index) {
        if (active[index] != 0 && agents[index]->place && (agents[index]->target || agents[index]->steering)) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::navigation3d
