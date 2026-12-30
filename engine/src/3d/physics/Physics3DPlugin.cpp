#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/physics/Backends3DService.hpp"
#include "3d/physics/Bodies3DService.hpp"
#include "3d/physics/BodyComponent3D.hpp"
#include "3d/physics/Characters3DService.hpp"
#include "3d/physics/ForceFields3DService.hpp"
#include "3d/physics/Joints3DService.hpp"
#include "3d/physics/PhysicsGround3D.hpp"
#include "3d/physics/Ragdolls3DService.hpp"
#include "3d/physics/Shapes3DService.hpp"
#include "3d/physics/SoundOcclusions3DService.hpp"
#include "3d/physics/TreeWorlds3D.hpp"
#include "3d/physics/VehicleComponent3D.hpp"
#include "3d/physics/VehicleWheelComponent3D.hpp"
#include "3d/physics/Vehicles3DService.hpp"
#include "3d/physics/WorldPart3D.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backends3DClient.hpp"
#include "haylen/3d/physics/Bodies3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/Characters3DClient.hpp"
#include "haylen/3d/physics/ForceFields3DClient.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Joints3DClient.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/3d/physics/Ragdolls3DClient.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/Shapes3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoundOcclusions3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::physics3d {

Physics3DPlugin::Physics3DPlugin() : shapesService(std::make_unique<Shapes3DService>(*this)), worldsService(std::make_unique<Worlds3DService>(*this, *shapesService)), bodiesService(std::make_unique<Bodies3DService>(*this, *worldsService)), jointsService(std::make_unique<Joints3DService>(*worldsService, *bodiesService)), vehiclesService(std::make_unique<Vehicles3DService>(*this, *worldsService, *shapesService)), ragdollsService(std::make_unique<Ragdolls3DService>(*worldsService, *bodiesService, *shapesService)), forceFieldsService(std::make_unique<ForceFields3DService>(*worldsService)), soundOcclusionsService(std::make_unique<SoundOcclusions3DService>(*worldsService)), charactersService(std::make_unique<Characters3DService>(*worldsService, *bodiesService, *shapesService)), backendsService(std::make_unique<Backends3DService>(backends, *worldsService)), treeWorlds(std::make_shared<TreeWorlds3D>()), ground(std::make_unique<PhysicsGround3D>(treeWorlds, categories)) {}

Physics3DPlugin::~Physics3DPlugin() = default;

void Physics3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics3d");
    definition.setName("3D physics");
    definition.provide(*this);
    definition.provide(static_cast<animation3d::Ground3D&>(*ground));
    definition.provide(Backends3DClient::kName, backendsService->getObject());
    definition.provide(Bodies3DClient::kName, bodiesService->getObject());
    definition.provide(Characters3DClient::kName, charactersService->getObject());
    definition.provide(ForceFields3DClient::kName, forceFieldsService->getObject());
    definition.provide(Joints3DClient::kName, jointsService->getObject());
    definition.provide(Ragdolls3DClient::kName, ragdollsService->getObject());
    definition.provide(Shapes3DClient::kName, shapesService->getObject());
    definition.provide(SoundOcclusions3DClient::kName, soundOcclusionsService->getObject());
    definition.provide(Vehicles3DClient::kName, vehiclesService->getObject());
    definition.provide(Worlds3DClient::kName, worldsService->getObject());
    definition.require(nodes::NodesPlugin::kService, nodesObject);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.readSection(kSection);
    definition.hook<&Physics3DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics3DPlugin::start(core::Engine& engine) {
    running = &engine;
    shapesService->start(core::Owners(engine.getKernel()));
    worldsService->start(engine);
    bodiesService->start(engine);
    jointsService->start(engine);
    vehiclesService->start(engine);
    ragdollsService->start(engine);
    charactersService->start(engine);
    forceFieldsService->start(engine);
    soundOcclusionsService->start(engine);
    backendsService->start(core::Owners(engine.getKernel()), engine.getJobs());
    const int workers = static_cast<int>(engine.getJobs().getWorkerCount());
    defaults.threads = std::clamp(workers, 1, kDefaultThreads);
    const core::AppConfig& config = engine.getConfig();
    if (const auto section = config.sections.find(kSection); section != config.sections.end()) {
        const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
        defaults.readSection(reader);
        categories.readSection(reader);
        readBackend(reader);
    }

    core::TypeRegistry& registry = engine.getTypes();
    registry.add<CollisionShape3D>();
    registry.add<PhysicsWorld3D>();
    registry.add<Body3D>();
    registry.add<Joint3D>();
    registry.add<SoftBody3D>();
    registry.add<Character3D>();
    registry.add<RigidCharacter3D>();
    registry.add<WheeledVehicle3D>();
    registry.add<TrackedVehicle3D>();
    registry.add<Ragdoll3D>();
    vehicleWheel = std::make_shared<VehicleWheelComponent3D>(registry);
    vehicle = std::make_shared<VehicleComponent3D>(registry, treeWorlds, vehicleWheel);
    vehicle->setClock(&engine.getClock());
    body = std::make_shared<BodyComponent3D>(registry, treeWorlds, vehicle);
    body->setClock(&engine.getClock());
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(body);
    types.add(vehicle);
    types.add(vehicleWheel);

    const debug::DrawingsClient drawings(drawingsObject);
    if (drawings.isPresent()) {
        drawings.add(kDrawing, getClient(), getOwner());
    }
}

void Physics3DPlugin::stop(core::Engine&) {
    backendsService->stop();
    soundOcclusionsService->stop();
    forceFieldsService->stop();
    charactersService->stop();
    ragdollsService->stop();
    vehiclesService->stop();
    jointsService->stop();
    bodiesService->stop();
    worldsService->stop();
    shapesService->stop();
    worlds.clear();
    running = nullptr;
}

void Physics3DPlugin::readBackend(const core::JsonReader& section) {
    const std::optional<core::JsonReader> found = section.find(WorldSettings3D::kBackendKey);
    if (!found) {
        return;
    }

    std::string name = found->readText();
    if (name.empty()) {
        found->fail("the name of a 3D physics backend, such as \"jolt\"");
    }

    backends.choose(std::move(name));
}

std::shared_ptr<PhysicsWorld3D> Physics3DPlugin::getWorld(nodes::World& world) {
    if (std::shared_ptr<PhysicsWorld3D> found = findWorld(world)) {
        return found;
    }

    return createWorld(world, defaults);
}

std::shared_ptr<PhysicsWorld3D> Physics3DPlugin::createWorld(nodes::World& world, const WorldSettings3D& settings) {
    return createWorld(world, settings, backends.getSelected());
}

std::shared_ptr<PhysicsWorld3D> Physics3DPlugin::createWorld(nodes::World& world, const WorldSettings3D& settings, std::shared_ptr<Backend3D> backend) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world.getTree<nodes3d::NodeTree3D>();
    auto made = std::make_shared<PhysicsWorld3D>(settings, std::move(backend), &running->getJobs());
    world.setPart(kWorldPart, std::make_unique<WorldPart3D>(made, *tree));
    worlds.add(made);
    worldsService->add(made);
    treeWorlds->attach(tree, made);
    return made;
}

std::shared_ptr<PhysicsWorld3D> Physics3DPlugin::findWorld(const nodes::World& world) const {
    const auto* part = static_cast<const WorldPart3D*>(world.findPart(kWorldPart));
    if (part == nullptr || part->getWorld()->isDestroyed()) {
        return nullptr;
    }

    return part->getWorld();
}

std::shared_ptr<const CollisionShape3D> Physics3DPlugin::createShape(const CollisionShape3D::Settings& settings) const {
    return backends.getSelected()->createShape(settings);
}

void Physics3DPlugin::createShapeAsync(CollisionShape3D::Settings settings, ShapeCompletion completion, core::Lifetime owner) const {
    createShapeAsync(std::move(settings), *backends.getSelected(), std::move(completion), std::move(owner));
}

// The job holds the backend, which may leave the registry before the shape builds.
void Physics3DPlugin::createShapeAsync(CollisionShape3D::Settings settings, const Backend3D& backend, ShapeCompletion completion, core::Lifetime owner) const {
    running->getJobs().run([held = backend.shared_from_this(), settings = std::move(settings)] { return held->createShape(settings); }, std::move(completion), {.owner = std::move(owner)});
}

std::shared_ptr<const SoftBodyShape3D> Physics3DPlugin::createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const {
    return backends.getSelected()->createSoftBodyShape(settings);
}

void Physics3DPlugin::createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, SoftBodyShapeCompletion completion, core::Lifetime owner) const {
    createSoftBodyShapeAsync(std::move(settings), *backends.getSelected(), std::move(completion), std::move(owner));
}

void Physics3DPlugin::createSoftBodyShapeAsync(SoftBodyShape3D::Settings settings, const Backend3D& backend, SoftBodyShapeCompletion completion, core::Lifetime owner) const {
    running->getJobs().run([held = backend.shared_from_this(), settings = std::move(settings)] { return held->createSoftBodyShape(settings); }, std::move(completion), {.owner = std::move(owner)});
}

std::shared_ptr<PhysicsWorld3D> Physics3DPlugin::findTreeWorld(const nodes3d::NodeTree3D& tree) const {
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

std::optional<Body3D> Physics3DPlugin::findBody(const nodes::Component& component) const {
    if (component.getType() != body) {
        throw std::invalid_argument("A body of a node needs a component of the type \"body3d\".");
    }

    return BodyComponent3D::findBody(component);
}

nodes3d::Node3D Physics3DPlugin::findNode(const Body3D& value) const {
    if (!value.isValid()) {
        return {};
    }

    const std::shared_ptr<nodes3d::NodeTree3D> tree = treeWorlds->findTree(*value.getWorld());
    return tree != nullptr ? body->findNode(*tree, value) : nodes3d::Node3D();
}

void Physics3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics3DPlugin::isMoving() const {
    return worlds.any([](const PhysicsWorld3D& world) { return !world.isDestroyed() && world.getStats().activeBodies > 0; });
}

void Physics3DPlugin::draw(debug::DebugDrawClient target) {
    if (target.getDestination() != debug::DrawingDestination::View) {
        return;
    }

    // clang-format off
    worlds.forEach([this, &target](const PhysicsWorld3D& world) {
        if (world.getCapabilities().debugDrawing) {
            world.debugDraw(target);
        } else {
            noteUndrawn(world);
        }
    });
    // clang-format on
}

// The log says once which backend leaves its worlds out of the drawing, since the drawing covers every world of the app.
void Physics3DPlugin::noteUndrawn(const PhysicsWorld3D& world) {
    if (!std::exchange(undrawnNoted, true)) {
        core::Log::warning("The debug drawing \"physics3d\" leaves out the worlds of the 3D physics backend \"{}\", which {}.", world.getBackendName(), Simulation3DClient::kWithoutDebugDrawing);
    }
}

} // namespace haylen::physics3d
