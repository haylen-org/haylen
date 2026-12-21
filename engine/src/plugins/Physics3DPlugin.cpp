#include "haylen/plugins/Physics3DPlugin.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/physics/BodyComponent3D.hpp"
#include "3d/physics/TreeWorlds3D.hpp"
#include "3d/physics/VehicleComponent3D.hpp"
#include "3d/physics/VehicleWheelComponent3D.hpp"
#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/Joint.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::plugins {

Physics3DPlugin::Physics3DPlugin() : treeWorlds(std::make_shared<physics3d::TreeWorlds3D>()) {}

Physics3DPlugin::~Physics3DPlugin() = default;

void Physics3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics3d");
    definition.setName("3D physics");
    definition.provide(*this);
    definition.hook<&Physics3DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics3DPlugin::start(core::Engine& engine) {
    running = &engine;
    const int workers = static_cast<int>(engine.getJobs().getWorkerCount());
    defaults.threads = std::clamp(workers, 1, kDefaultThreads);
    defaults.readSection(engine.getConfig().physics3d);
    categories.readSection(engine.getConfig().physics3d);
    backends.add(std::make_unique<physics3d::jolt::Backend>());
    core::TypeRegistry& registry = engine.getTypes();
    registry.add<physics3d::CollisionShape3D>();
    registry.add<physics3d::World>();
    registry.add<physics3d::Body>();
    registry.add<physics3d::Joint>();
    registry.add<physics3d::SoftBody3D>();
    registry.add<physics3d::Character3D>();
    registry.add<physics3d::WheeledVehicle3D>();
    vehicleWheel = std::make_shared<physics3d::VehicleWheelComponent3D>(registry);
    vehicle = std::make_shared<physics3d::VehicleComponent3D>(registry, treeWorlds, vehicleWheel);
    vehicle->setClock(&engine.getClock());
    body = std::make_shared<physics3d::BodyComponent3D>(registry, treeWorlds);
    body->setClock(&engine.getClock());
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(body);
    types.add(vehicle);
    types.add(vehicleWheel);
}

void Physics3DPlugin::stop(core::Engine&) {
    worlds.clear();
    running = nullptr;
}

std::shared_ptr<physics3d::World> Physics3DPlugin::createWorld(const physics3d::WorldSettings& settings) {
    const std::shared_ptr<physics3d::World> world = std::make_shared<physics3d::World>(settings, backends.getSelected(), &running->getJobs());
    worlds.add(world);
    return world;
}

std::shared_ptr<const physics3d::CollisionShape3D> Physics3DPlugin::createShape(const physics3d::CollisionShape3D::Settings& settings) const {
    return backends.getSelected().createShape(settings);
}

// The pools of the engine stop before its plugins, so the backend outlives every shape that builds on them.
void Physics3DPlugin::createShapeAsync(physics3d::CollisionShape3D::Settings settings, ShapeCompletion completion) const {
    const physics3d::Backend& backend = backends.getSelected();
    running->getJobs().run([&backend, settings = std::move(settings)] { return backend.createShape(settings); }, std::move(completion));
}

std::shared_ptr<const physics3d::SoftBodyShape3D> Physics3DPlugin::createSoftBodyShape(const physics3d::SoftBodyShape3D::Settings& settings) const {
    return backends.getSelected().createSoftBodyShape(settings);
}

void Physics3DPlugin::createSoftBodyShapeAsync(physics3d::SoftBodyShape3D::Settings settings, SoftBodyShapeCompletion completion) const {
    const physics3d::Backend& backend = backends.getSelected();
    running->getJobs().run([&backend, settings = std::move(settings)] { return backend.createSoftBodyShape(settings); }, std::move(completion));
}

void Physics3DPlugin::attachTree(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<physics3d::World>& world) {
    treeWorlds->attach(tree, world);
}

void Physics3DPlugin::detachTree(const nodes3d::NodeTree3D& tree) {
    treeWorlds->detach(tree);
}

std::shared_ptr<physics3d::World> Physics3DPlugin::findTreeWorld(const nodes3d::NodeTree3D& tree) const {
    return treeWorlds->find(tree);
}

std::shared_ptr<const nodes::ComponentType> Physics3DPlugin::getVehicleType() const noexcept {
    return vehicle;
}

std::shared_ptr<const nodes::ComponentType> Physics3DPlugin::getVehicleWheelType() const noexcept {
    return vehicleWheel;
}

std::shared_ptr<const nodes::ComponentType> Physics3DPlugin::getBodyType() const noexcept {
    return body;
}

std::optional<physics3d::Body> Physics3DPlugin::findBody(const nodes::Component& component) const {
    if (component.getType() != body) {
        throw std::invalid_argument("A body of a node needs a component of the type \"body\".");
    }

    return physics3d::BodyComponent3D::findBody(component);
}

void Physics3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics3DPlugin::isMoving() const {
    return worlds.any([](const physics3d::World& world) { return !world.isDestroyed() && world.getStats().activeBodies > 0; });
}

Physics3DPlugin::OwnedWorld::OwnedWorld(const std::shared_ptr<physics3d::World>& owned) : world(owned) {}

void Physics3DPlugin::OwnedWorld::disconnect() {
    if (const std::shared_ptr<physics3d::World> owned = world.lock()) {
        owned->destroy();
    }

    world.reset();
}

bool Physics3DPlugin::OwnedWorld::isConnected() const noexcept {
    const std::shared_ptr<physics3d::World> owned = world.lock();
    return owned != nullptr && !owned->isDestroyed();
}

void Physics3DPlugin::OwnedWorld::setBlocked(bool value) {
    blocked = value;
}

bool Physics3DPlugin::OwnedWorld::isBlocked() const noexcept {
    return blocked;
}

} // namespace haylen::plugins
