#include "haylen/2d/navigation/Navigation2DPlugin.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "2d/navigation/AgentComponent2D.hpp"
#include "2d/navigation/Agents2DService.hpp"
#include "2d/navigation/Backends2DService.hpp"
#include "2d/navigation/NavMeshes2DService.hpp"
#include "2d/navigation/ObstacleComponent2D.hpp"
#include "2d/navigation/TreeMeshes2D.hpp"
#include "2d/navigation/WorldMeshes2D.hpp"
#include "haylen/2d/navigation/Agents2DClient.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshes2DClient.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::navigation2d {

Navigation2DPlugin::Navigation2DPlugin() : backendsService(std::make_unique<Backends2DService>(backends)), treeMeshes(std::make_shared<TreeMeshes2D>()), meshesService(std::make_unique<NavMeshes2DService>(*this, treeMeshes)), agentsService(std::make_unique<Agents2DService>(*this)) {}

Navigation2DPlugin::~Navigation2DPlugin() = default;

void Navigation2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation2d");
    definition.setName("2D navigation");
    definition.provide(*this);
    definition.provide(Backends2DClient::kName, backendsService->getObject());
    definition.provide(NavMeshes2DClient::kName, meshesService->getObject());
    definition.provide(Agents2DClient::kName, agentsService->getObject());
    definition.readSection(kSection);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(nodes::NodesPlugin::kService, nodesObject);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Navigation2DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Navigation2DPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&Navigation2DPlugin::stepCrowds>(core::Stages::kUpdate, {.before = {"haylen.nodes"}, .after = {}});
}

void Navigation2DPlugin::start(core::Engine& engine) {
    readSection(engine.getConfig());
    backendsService->start(core::LifetimesClient(lifetimesObject), engine.getJobs());
    meshesService->start(engine);
    agentsService->start(engine);

    // clang-format off
    engine.getAssets().addType<std::shared_ptr<NavMesh2D>, std::shared_ptr<NavMesh2D>, NavMesh2D>({
        .name = "navMesh2d",
        .extensions = {".navmesh2d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [this](assets::Manager::Request& request) { return std::make_shared<NavMesh2D>(NavMesh2D::decode(*backends.getSelected(), request.bytes, request.path)); },
        .finalize = [this](std::shared_ptr<NavMesh2D> decoded, const assets::Manager::Request&) {
            track(decoded);
            return decoded;
        },
    }, getLifetime());
    engine.getAssets().addKind<std::shared_ptr<NavMesh2D>, NavMesh2D>("navMesh2d", engine.getTypes(), [](NavMesh2D& mesh, const assets::Manager::Request&) { return mesh.shared_from_this(); });
    // clang-format on

    // The obstacles stand before the agents take their way around them.
    obstacle = std::make_shared<ObstacleComponent2D>(engine.getTypes(), treeMeshes);
    agent = std::make_shared<AgentComponent2D>(engine.getTypes(), treeMeshes);
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(obstacle);
    types.add(agent);

    const debug::DrawingsClient drawings(drawingsObject);
    if (drawings.isPresent()) {
        drawings.add(kDrawing, getClient(), getOwner());
    }
}

void Navigation2DPlugin::readSection(const core::AppConfig& config) {
    const auto section = config.sections.find(kSection);
    if (section == config.sections.end()) {
        return;
    }

    const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
    reader.requireObject(kSectionKeys);
    if (const std::optional<core::JsonReader> backend = reader.find("backend")) {
        std::string name = backend->readText();
        if (name.empty()) {
            backend->fail("the name of a 2D navigation backend");
        }

        backends.choose(std::move(name));
    }
}

void Navigation2DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    core::JobSystem& jobs = engine.getJobs();
    meshes.forEach([&jobs](NavMesh2D& mesh) { mesh.update(&jobs); });
    std::erase_if(rebuilding, [](const std::shared_ptr<NavMesh2D>& mesh) { return mesh->isUpToDate(); });
}

// The agents walk before the components of the nodes run, so their nodes stand where the agents are before the scenes update.
void Navigation2DPlugin::stepCrowds(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    treeMeshes->step(engine.getClock(), deltaSeconds, engine.getJobs());
}

std::shared_ptr<Crowd2D> Navigation2DPlugin::setMesh(nodes::World& world, std::shared_ptr<NavMesh2D> mesh, std::string_view name, const Crowd2D::Options& options) {
    std::shared_ptr<WorldMeshes2D> held = findMeshes(world);
    if (!mesh) {
        if (held) {
            held->remove(name);
        }

        return nullptr;
    }

    if (!held) {
        held = std::make_shared<WorldMeshes2D>(world, world.getTree<nodes2d::NodeTree2D>());
        world.setPart(kWorldPart, std::make_unique<WorldMeshes2D::Part>(held));
        treeMeshes->add(held);
    }

    track(mesh);
    std::shared_ptr<Crowd2D> crowd = held->set(name, std::move(mesh), options);
    track(crowd);
    return crowd;
}

std::shared_ptr<NavMesh2D> Navigation2DPlugin::findMesh(const nodes::World& world, std::string_view name) const {
    const std::shared_ptr<WorldMeshes2D> held = findMeshes(world);
    const std::shared_ptr<const WorldMeshes2D::Place> place = held ? held->find(name) : nullptr;
    return place ? place->mesh : nullptr;
}

std::shared_ptr<Crowd2D> Navigation2DPlugin::findCrowd(const nodes::World& world, std::string_view name) const {
    const std::shared_ptr<WorldMeshes2D> held = findMeshes(world);
    const std::shared_ptr<const WorldMeshes2D::Place> place = held ? held->find(name) : nullptr;
    return place ? place->crowd : nullptr;
}

std::shared_ptr<WorldMeshes2D> Navigation2DPlugin::findMeshes(const nodes::World& world) {
    const auto* part = static_cast<const WorldMeshes2D::Part*>(world.findPart(kWorldPart));
    return part != nullptr ? part->getMeshes() : nullptr;
}

std::shared_ptr<const nodes::ComponentType> Navigation2DPlugin::getAgentType() const noexcept {
    return agent;
}

std::shared_ptr<const nodes::ComponentType> Navigation2DPlugin::getObstacleType() const noexcept {
    return obstacle;
}

void Navigation2DPlugin::stop(core::Engine&) {
    meshes.clear();
    rebuilding.clear();
    crowds.clear();
    backendsService->stop();
}

void Navigation2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving(engine.getClock())) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Navigation2DPlugin::isMoving(const core::FrameClock& clock) const {
    return meshes.any([](const NavMesh2D& mesh) { return !mesh.isUpToDate(); }) || treeMeshes->isMoving(clock);
}

void Navigation2DPlugin::track(const std::shared_ptr<NavMesh2D>& mesh) {
    if (!meshes.any([&mesh](const NavMesh2D& known) { return &known == mesh.get(); })) {
        meshes.add(mesh);
    }
}

void Navigation2DPlugin::keepUntilUpToDate(const std::shared_ptr<NavMesh2D>& mesh) {
    if (!mesh->isUpToDate() && std::ranges::find(rebuilding, mesh) == rebuilding.end()) {
        rebuilding.push_back(mesh);
    }
}

void Navigation2DPlugin::track(const std::shared_ptr<Crowd2D>& crowd) {
    if (!crowds.any([&crowd](const Crowd2D& known) { return &known == crowd.get(); })) {
        crowds.add(crowd);
    }
}

void Navigation2DPlugin::draw(debug::DebugDrawClient target) {
    const debug::DrawingDestination destination = target.getDestination();
    if (destination != debug::DrawingDestination::World && destination != debug::DrawingDestination::Target) {
        return;
    }

    // clang-format off
    meshes.forEach([this, &target](const NavMesh2D& mesh) {
        if (mesh.getCapabilities().debugDrawing) {
            mesh.debugDraw(target);
        } else {
            noteUndrawn();
        }
    });
    crowds.forEach([&target](const Crowd2D& crowd) {
        if (crowd.isDrawn()) {
            crowd.debugDraw(target);
        }
    });
    // clang-format on
}

// The log says once that the drawing leaves meshes out, since it covers every mesh of the app.
void Navigation2DPlugin::noteUndrawn() {
    if (!std::exchange(undrawnNoted, true)) {
        core::Log::warning("The debug drawing \"navigation2d\" leaves out the navigation meshes and the crowds of a backend that {}.", NavMesh2DClient::kWithoutDebugDrawing);
    }
}

} // namespace haylen::navigation2d
