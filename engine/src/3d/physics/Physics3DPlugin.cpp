#include "haylen/3d/physics/Physics3DPlugin.hpp"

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

namespace haylen::physics3d {

Physics3DPlugin::Physics3DPlugin() : treeWorlds(std::make_shared<TreeWorlds3D>()) {}

Physics3DPlugin::~Physics3DPlugin() = default;

void Physics3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics3d");
    definition.setName("3D physics");
    definition.provide(*this);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.readSection(kSection);
    definition.hook<&Physics3DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics3DPlugin::start(core::Engine& engine) {
    running = &engine;
    const int workers = static_cast<int>(engine.getJobs().getWorkerCount());
    defaults.threads = std::clamp(workers, 1, kDefaultThreads);
    const core::AppConfig& config = engine.getConfig();
    if (const auto section = config.sections.find(kSection); section != config.sections.end()) {
        defaults.readSection(section->second);
        categories.readSection(section->second);
    }

    backends.add(std::make_unique<jolt::Backend>());
    core::TypeRegistry& registry = engine.getTypes();
    registry.add<CollisionShape3D>();
    registry.add<World>();
    registry.add<Body>();
    registry.add<Joint>();
    registry.add<SoftBody3D>();
    registry.add<Character3D>();
    registry.add<WheeledVehicle3D>();
    vehicleWheel = std::make_shared<VehicleWheelComponent3D>(registry);
    vehicle = std::make_shared<VehicleComponent3D>(registry, treeWorlds, vehicleWheel);
    vehicle->setClock(&engine.getClock());
    body = std::make_shared<BodyComponent3D>(registry, treeWorlds);
    body->setClock(&engine.getClock());
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(body);
    types.add(vehicle);
    types.add(vehicleWheel);

    drawings = debug::DrawingsClient(drawingsObject);
    if (drawings.isPresent()) {
        drawer = drawings.add(kDrawing, getClient(), 0);
    }
}

void Physics3DPlugin::stop(core::Engine&) {
    if (drawer != 0) {
        drawings.remove(std::exchange(drawer, 0));
    }

    worlds.clear();
    running = nullptr;
}

std::shared_ptr<World> Physics3DPlugin::createWorld(const WorldSettings& settings) {
    return createWorld(settings, backends.getSelected());
}

std::shared_ptr<World> Physics3DPlugin::createWorld(const WorldSettings& settings, Backend& backend) {
    const std::shared_ptr<World> world = std::make_shared<World>(settings, backend, &running->getJobs());
    worlds.add(world);
    return world;
}

std::shared_ptr<const CollisionShape3D> Physics3DPlugin::createShape(const CollisionShape3D::Settings& settings) const {
    return backends.getSelected().createShape(settings);
}

void Physics3DPlugin::createShapeAsync(CollisionShape3D::Settings settings, ShapeCompletion completion) const {
    createShapeAsync(std::move(settings), backends.getSelected(), std::move(completion));
}

// The pools of the engine stop before its plugins, so the backend outlives every shape that builds on them.
void Physics3DPlugin::createShapeAsync(CollisionShape3D::Settings settings, const Backend& backend, ShapeCompletion completion) const {
    running->getJobs().run([&backend, settings = std::move(settings)] { return backend.createShape(settings); }, std::move(completion));
}

std::shared_ptr<const SoftBodyShape3D> Physics3DPlugin::createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const {
    return backends.getSelected().createSoftBodyShape(settings);
}

void Physics3DPlugin::createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, SoftBodyShapeCompletion completion) const {
    createSoftBodyShapeAsync(std::move(settings), backends.getSelected(), std::move(completion));
}

void Physics3DPlugin::createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, const Backend& backend, SoftBodyShapeCompletion completion) const {
    running->getJobs().run([&backend, settings = std::move(settings)] { return backend.createSoftBodyShape(settings); }, std::move(completion));
}

void Physics3DPlugin::attachTree(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<World>& world) {
    treeWorlds->attach(tree, world);
}

void Physics3DPlugin::detachTree(const nodes3d::NodeTree3D& tree) {
    treeWorlds->detach(tree);
}

std::shared_ptr<World> Physics3DPlugin::findTreeWorld(const nodes3d::NodeTree3D& tree) const {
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

std::optional<Body> Physics3DPlugin::findBody(const nodes::Component& component) const {
    if (component.getType() != body) {
        throw std::invalid_argument("A body of a node needs a component of the type \"body3d\".");
    }

    return BodyComponent3D::findBody(component);
}

void Physics3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics3DPlugin::isMoving() const {
    return worlds.any([](const World& world) { return !world.isDestroyed() && world.getStats().activeBodies > 0; });
}

Physics3DPlugin::OwnedWorld::OwnedWorld(const std::shared_ptr<World>& owned) : world(owned) {}

void Physics3DPlugin::OwnedWorld::disconnect() {
    if (const std::shared_ptr<World> owned = world.lock()) {
        owned->destroy();
    }

    world.reset();
}

bool Physics3DPlugin::OwnedWorld::isConnected() const noexcept {
    const std::shared_ptr<World> owned = world.lock();
    return owned != nullptr && !owned->isDestroyed();
}

void Physics3DPlugin::OwnedWorld::setBlocked(bool value) {
    blocked = value;
}

bool Physics3DPlugin::OwnedWorld::isBlocked() const noexcept {
    return blocked;
}

void Physics3DPlugin::draw(debug::DebugDrawClient target) {
    if (target.getDestination() != debug::DrawingDestination::View) {
        return;
    }

    worlds.forEach([&target](const World& world) { world.drawDebug(target); });
}

} // namespace haylen::physics3d
