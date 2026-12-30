#include "haylen/2d/physics/Physics2DPlugin.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/physics/Backends2DService.hpp"
#include "2d/physics/Bodies2DService.hpp"
#include "2d/physics/BodyComponent2D.hpp"
#include "2d/physics/Characters2DService.hpp"
#include "2d/physics/ForceFields2DService.hpp"
#include "2d/physics/Joints2DService.hpp"
#include "2d/physics/Ragdolls2DService.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "2d/physics/SoundOcclusions2DService.hpp"
#include "2d/physics/TreeWorlds2D.hpp"
#include "2d/physics/Vehicles2DService.hpp"
#include "2d/physics/WorldPart2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Backends2DClient.hpp"
#include "haylen/2d/physics/Bodies2DClient.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/ForceFields2DClient.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Joints2DClient.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/Ragdolls2DClient.hpp"
#include "haylen/2d/physics/RigidCharacter2D.hpp"
#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/SoundOcclusions2DClient.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::physics2d {

Physics2DPlugin::Physics2DPlugin() : shapes(std::make_unique<Shapes2DService>()), worldsService(std::make_unique<Worlds2DService>(*this, *shapes)), bodiesService(std::make_unique<Bodies2DService>(*this, *worldsService)), jointsService(std::make_unique<Joints2DService>(*worldsService, *bodiesService)), vehiclesService(std::make_unique<Vehicles2DService>(*worldsService)), ragdollsService(std::make_unique<Ragdolls2DService>(*worldsService, *bodiesService)), forceFieldsService(std::make_unique<ForceFields2DService>(*worldsService)), soundOcclusionsService(std::make_unique<SoundOcclusions2DService>(*worldsService)), charactersService(std::make_unique<Characters2DService>(*worldsService, *bodiesService, *shapes)), backendsService(std::make_unique<Backends2DService>(backends, *worldsService, *shapes)), treeWorlds(std::make_shared<TreeWorlds2D>()) {}

Physics2DPlugin::~Physics2DPlugin() = default;

void Physics2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics2d");
    definition.setName("2D physics");
    definition.provide(*this);
    definition.provide(Backends2DClient::kName, backendsService->getObject());
    definition.provide(Bodies2DClient::kName, bodiesService->getObject());
    definition.provide(Characters2DClient::kName, charactersService->getObject());
    definition.provide(ForceFields2DClient::kName, forceFieldsService->getObject());
    definition.provide(Joints2DClient::kName, jointsService->getObject());
    definition.provide(Ragdolls2DClient::kName, ragdollsService->getObject());
    definition.provide(Shapes2DClient::kName, shapes->getObject());
    definition.provide(SoundOcclusions2DClient::kName, soundOcclusionsService->getObject());
    definition.provide(Vehicles2DClient::kName, vehiclesService->getObject());
    definition.provide(Worlds2DClient::kName, worldsService->getObject());
    definition.readSection(kSection);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Physics2DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics2DPlugin::start(core::Engine& engine) {
    jobs = &engine.getJobs();
    const core::LifetimesClient lifetimes(lifetimesObject);
    shapes->start(core::Owners(engine.getKernel()));
    worldsService->start(engine, lifetimes);
    bodiesService->start(engine);
    jointsService->start(engine);
    vehiclesService->start(engine);
    ragdollsService->start(engine);
    charactersService->start(engine);
    forceFieldsService->start(engine);
    soundOcclusionsService->start(engine);
    backendsService->start(lifetimes, *jobs);
    defaults.threads = std::min(static_cast<int>(jobs->getWorkerCount()), kDefaultThreads);
    const core::AppConfig& config = engine.getConfig();
    if (const auto section = config.sections.find(kSection); section != config.sections.end()) {
        const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
        defaults.readSection(reader);
        categories.readSection(reader);
        if (const std::optional<core::JsonReader> backend = reader.find("backend")) {
            std::string name = backend->readText();
            if (name.empty()) {
                backend->fail("the name of a 2D physics backend");
            }

            backends.choose(std::move(name));
        }
    }

    engine.getTypes().add<Body2D>();
    engine.getTypes().add<Joint2D>();
    engine.getTypes().add<Character2D>();
    engine.getTypes().add<RigidCharacter2D>();
    engine.getTypes().add<Vehicle2D>();
    engine.getTypes().add<TopDownVehicle2D>();
    engine.getTypes().add<Ragdoll2D>();

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    body = std::make_shared<BodyComponent2D>(engine.getTypes(), treeWorlds, categories);
    body->setClock(&engine.getClock());
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(body);
    }

    const debug::DrawingsClient drawings(drawingsObject);
    if (drawings.isPresent()) {
        drawings.add(kDrawing, getClient(), getOwner());
    }
}

void Physics2DPlugin::stop(core::Engine&) {
    backendsService->stop();
    soundOcclusionsService->stop();
    forceFieldsService->stop();
    charactersService->stop();
    ragdollsService->stop();
    vehiclesService->stop();
    jointsService->stop();
    bodiesService->stop();
    worldsService->stop();
    shapes->stop();
    worlds.clear();
    jobs = nullptr;
}

std::shared_ptr<PhysicsWorld2D> Physics2DPlugin::getWorld(nodes::World& world) {
    if (std::shared_ptr<PhysicsWorld2D> found = findWorld(world)) {
        return found;
    }

    return createWorld(world, defaults);
}

std::shared_ptr<PhysicsWorld2D> Physics2DPlugin::createWorld(nodes::World& world, const WorldSettings2D& settings) {
    return createWorld(world, settings, backends.getSelected());
}

std::shared_ptr<PhysicsWorld2D> Physics2DPlugin::createWorld(nodes::World& world, const WorldSettings2D& settings, std::shared_ptr<Backend2D> backend) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world.getTree<nodes2d::NodeTree2D>();
    pruneWorlds();
    auto made = std::make_shared<PhysicsWorld2D>(settings, std::move(backend), jobs);
    world.setPart(kWorldPart, std::make_unique<WorldPart2D>(made));
    worlds.emplace_back(made);
    worldsService->add(made);
    treeWorlds->attach(tree, made);
    return made;
}

std::shared_ptr<PhysicsWorld2D> Physics2DPlugin::findWorld(const nodes::World& world) const {
    const auto* part = static_cast<const WorldPart2D*>(world.findPart(kWorldPart));
    if (part == nullptr || part->getWorld()->isDestroyed()) {
        return nullptr;
    }

    return part->getWorld();
}

std::shared_ptr<const nodes::ComponentType> Physics2DPlugin::getBodyType() const noexcept {
    return body;
}

std::optional<Body2D> Physics2DPlugin::findBody(const nodes::Component& component) const {
    if (component.getType() != body) {
        throw std::invalid_argument("A body of a 2D node needs a component of the type \"body2d\".");
    }

    return BodyComponent2D::findBody(component);
}

nodes2d::Node2D Physics2DPlugin::findNode(const Body2D& value) const {
    if (!value.isValid()) {
        return {};
    }

    const std::shared_ptr<nodes2d::NodeTree2D> tree = treeWorlds->findTree(*value.getWorld());
    return tree != nullptr ? body->findNode(*tree, value) : nodes2d::Node2D();
}

void Physics2DPlugin::pruneWorlds() {
    // clang-format off
    std::erase_if(worlds, [](const std::weak_ptr<PhysicsWorld2D>& known) {
        const std::shared_ptr<PhysicsWorld2D> world = known.lock();
        return world == nullptr || world->isDestroyed();
    });
    // clang-format on
}

void Physics2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics2DPlugin::isMoving() const {
    for (const std::weak_ptr<PhysicsWorld2D>& known : worlds) {
        if (const std::shared_ptr<PhysicsWorld2D> world = known.lock(); world && !world->isDestroyed() && world->getActiveBodyCount() > 0) {
            return true;
        }
    }

    return false;
}

// The log says once which backend leaves its worlds out of the drawing, since the drawing covers every world of the app.
void Physics2DPlugin::noteUndrawn(const PhysicsWorld2D& world) {
    if (!std::exchange(undrawnNoted, true)) {
        core::Log::warning("The debug drawing \"physics2d\" leaves out the worlds of the 2D physics backend \"{}\", which {}.", world.getBackendName(), Simulation2DClient::kWithoutDebugDrawing);
    }
}

void Physics2DPlugin::draw(debug::DebugDrawClient target) {
    const debug::DrawingDestination destination = target.getDestination();
    if (destination != debug::DrawingDestination::World && destination != debug::DrawingDestination::Target) {
        return;
    }

    for (const std::weak_ptr<PhysicsWorld2D>& known : worlds) {
        const std::shared_ptr<PhysicsWorld2D> world = known.lock();
        if (!world || world->isDestroyed()) {
            continue;
        }

        if (!world->getCapabilities().debugDrawing) {
            noteUndrawn(*world);
            continue;
        }

        world->debugDraw(target);
    }
}

} // namespace haylen::physics2d
