#include "haylen/2d/physics/Physics2DPlugin.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "2d/physics/BodyComponent2D.hpp"
#include "2d/physics/TreeWorlds2D.hpp"
#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::physics2d {

Physics2DPlugin::Physics2DPlugin() : treeWorlds(std::make_shared<TreeWorlds2D>()) {}

Physics2DPlugin::~Physics2DPlugin() = default;

void Physics2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.physics2d");
    definition.setName("2D physics");
    definition.provide(*this);
    definition.readSection(kSection);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Physics2DPlugin::requestFrames>(core::Stages::kPlatform);
}

void Physics2DPlugin::start(core::Engine& engine) {
    jobs = &engine.getJobs();
    backends.add(std::make_unique<box2d::Backend2D>());
    defaults.threads = std::min(static_cast<int>(jobs->getWorkerCount()), kDefaultThreads);
    const core::AppConfig& config = engine.getConfig();
    if (const auto section = config.sections.find(kSection); section != config.sections.end()) {
        const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
        defaults.readSection(reader);
        categories.readSection(reader);
    }

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    body = std::make_shared<BodyComponent2D>(engine.getTypes(), treeWorlds, categories);
    body->setClock(&engine.getClock());
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(body);
    }

    drawings = debug::DrawingsClient(drawingsObject);
    if (drawings.isPresent()) {
        drawer = drawings.add(kDrawing, getClient(), 0);
    }
}

void Physics2DPlugin::stop(core::Engine&) {
    if (drawer != 0) {
        drawings.remove(std::exchange(drawer, 0));
    }

    worlds.clear();
    jobs = nullptr;
}

std::shared_ptr<World2D> Physics2DPlugin::createWorld(const WorldSettings2D& settings) {
    return createWorld(settings, backends.getSelected());
}

std::shared_ptr<World2D> Physics2DPlugin::createWorld(const WorldSettings2D& settings, Backend2D& backend) {
    pruneWorlds();
    std::shared_ptr<World2D> world = std::make_shared<World2D>(settings, backend, jobs);
    worlds.emplace_back(world);
    return world;
}

void Physics2DPlugin::attachTree(const std::shared_ptr<nodes2d::NodeTree2D>& tree, const std::shared_ptr<World2D>& world) {
    treeWorlds->attach(tree, world);
}

void Physics2DPlugin::detachTree(const nodes2d::NodeTree2D& tree) {
    treeWorlds->detach(tree);
}

std::shared_ptr<World2D> Physics2DPlugin::findTreeWorld(const nodes2d::NodeTree2D& tree) const {
    return treeWorlds->find(tree);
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

void Physics2DPlugin::pruneWorlds() {
    // clang-format off
    std::erase_if(worlds, [](const std::weak_ptr<World2D>& known) {
        const std::shared_ptr<World2D> world = known.lock();
        return world == nullptr || world->isDestroyed();
    });
    // clang-format on
}

Physics2DPlugin::OwnedWorld::OwnedWorld(const std::shared_ptr<World2D>& owned) : world(owned) {}

void Physics2DPlugin::OwnedWorld::disconnect() {
    if (const std::shared_ptr<World2D> owned = world.lock()) {
        owned->destroy();
    }

    world.reset();
}

bool Physics2DPlugin::OwnedWorld::isConnected() const noexcept {
    const std::shared_ptr<World2D> owned = world.lock();
    return owned != nullptr && !owned->isDestroyed();
}

void Physics2DPlugin::OwnedWorld::setBlocked(bool value) {
    blocked = value;
}

bool Physics2DPlugin::OwnedWorld::isBlocked() const noexcept {
    return blocked;
}

void Physics2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Physics2DPlugin::isMoving() const {
    for (const std::weak_ptr<World2D>& known : worlds) {
        if (const std::shared_ptr<World2D> world = known.lock(); world && !world->isDestroyed() && world->getActiveBodyCount() > 0) {
            return true;
        }
    }

    return false;
}

void Physics2DPlugin::draw(debug::DebugDrawClient target) {
    const debug::DrawingDestination destination = target.getDestination();
    if (destination != debug::DrawingDestination::World && destination != debug::DrawingDestination::Target) {
        return;
    }

    for (const std::weak_ptr<World2D>& known : worlds) {
        if (const std::shared_ptr<World2D> world = known.lock(); world && !world->isDestroyed()) {
            world->debugDraw(target);
        }
    }
}

} // namespace haylen::physics2d
