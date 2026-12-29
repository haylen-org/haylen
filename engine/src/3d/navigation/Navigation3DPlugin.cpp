#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "3d/navigation/AgentComponent3D.hpp"
#include "3d/navigation/Agents3DService.hpp"
#include "3d/navigation/Backends3DService.hpp"
#include "3d/navigation/NavMeshes3DService.hpp"
#include "3d/navigation/ObstacleComponent3D.hpp"
#include "3d/navigation/PlacedDrawing3D.hpp"
#include "3d/navigation/TreeMeshes3D.hpp"
#include "3d/navigation/WorldMeshes3D.hpp"
#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DClient.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::navigation3d {

Navigation3DPlugin::Navigation3DPlugin() : backendsService(std::make_unique<Backends3DService>(backends)), treeMeshes(std::make_shared<TreeMeshes3D>()), meshesService(std::make_unique<NavMeshes3DService>(*this, treeMeshes)), agentsService(std::make_unique<Agents3DService>(*this)) {}

Navigation3DPlugin::~Navigation3DPlugin() = default;

void Navigation3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation3d");
    definition.setName("3D navigation");
    definition.provide(*this);
    definition.provide(Backends3DClient::kName, backendsService->getObject());
    definition.provide(NavMeshes3DClient::kName, meshesService->getObject());
    definition.provide(Agents3DClient::kName, agentsService->getObject());
    definition.readSection(kSection);
    definition.require(nodes::NodesPlugin::kService, nodesObject);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Navigation3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Navigation3DPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&Navigation3DPlugin::stepCrowds>(core::Stages::kUpdate, {.before = {"haylen.nodes"}, .after = {}});
}

void Navigation3DPlugin::start(core::Engine& engine) {
    readSection(engine.getConfig());
    backendsService->start(core::Owners(engine.getKernel()), engine.getJobs());
    meshesService->start(engine);
    agentsService->start(engine);

    // clang-format off
    engine.getAssets().addType<std::shared_ptr<NavMesh3D>, std::shared_ptr<NavMesh3D>, NavMesh3D>({
        .name = "navMesh3d",
        .extensions = {".navmesh3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [this](assets::Manager::Request& request) { return std::make_shared<NavMesh3D>(NavMesh3D::decode(*backends.getSelected(), request.bytes, request.path)); },
        .finalize = [this](std::shared_ptr<NavMesh3D> decoded, const assets::Manager::Request&) {
            track(decoded);
            return decoded;
        },
    }, getLifetime());
    engine.getAssets().addKind<std::shared_ptr<NavMesh3D>, NavMesh3D>("navMesh3d", engine.getTypes(), [](NavMesh3D& mesh, const assets::Manager::Request&) { return mesh.shared_from_this(); });
    // clang-format on

    // The obstacles stand before the agents take their way around them.
    obstacle = std::make_shared<ObstacleComponent3D>(engine.getTypes(), treeMeshes);
    agent = std::make_shared<AgentComponent3D>(engine.getTypes(), treeMeshes);
    nodes::ComponentTypes& types = engine.getService<nodes::NodesPlugin>().getComponentTypes();
    types.add(obstacle);
    types.add(agent);

    const debug::DrawingsClient drawings(drawingsObject);
    if (drawings.isPresent()) {
        drawings.add(kDrawing, getClient(), getOwner());
    }
}

void Navigation3DPlugin::readSection(const core::AppConfig& config) {
    const auto section = config.sections.find(kSection);
    if (section == config.sections.end()) {
        return;
    }

    const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
    reader.requireObject(kSectionKeys);
    if (const std::optional<core::JsonReader> backend = reader.find("backend")) {
        std::string name = backend->readText();
        if (name.empty()) {
            backend->fail("the name of a 3D navigation backend");
        }

        backends.choose(std::move(name));
    }
}

void Navigation3DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    core::JobSystem& jobs = engine.getJobs();
    meshes.forEach([&jobs](NavMesh3D& mesh) { mesh.update(&jobs); });
    std::erase_if(rebuilding, [](const std::shared_ptr<NavMesh3D>& mesh) { return mesh->isUpToDate(); });
}

// The agents walk before the components of the nodes run, so their nodes stand where the agents are before the scenes update.
void Navigation3DPlugin::stepCrowds(core::Engine& engine, const core::Plugin::StageContext& context) {
    const float deltaSeconds = context.delta;
    treeMeshes->step(engine.getClock(), deltaSeconds, engine.getJobs());
}

std::shared_ptr<Crowd3D> Navigation3DPlugin::setMesh(nodes::World& world, std::shared_ptr<NavMesh3D> mesh, std::string_view name, const Crowd3D::Options& options, const std::optional<math::DVec3>& origin) {
    std::shared_ptr<WorldMeshes3D> held = findMeshes(world);
    if (!mesh) {
        if (held) {
            held->remove(name);
        }

        return nullptr;
    }

    if (!held) {
        held = std::make_shared<WorldMeshes3D>(world, world.getTree<nodes3d::NodeTree3D>());
        world.setPart(kWorldPart, std::make_unique<WorldMeshes3D::Part>(held));
        treeMeshes->add(held);
    }

    track(mesh);
    std::shared_ptr<Crowd3D> crowd = held->set(name, std::move(mesh), options, origin);
    track(crowd);
    return crowd;
}

std::shared_ptr<NavMesh3D> Navigation3DPlugin::findMesh(const nodes::World& world, std::string_view name) const {
    const std::shared_ptr<WorldMeshes3D> held = findMeshes(world);
    const std::shared_ptr<const WorldMeshes3D::Place> place = held ? held->find(name) : nullptr;
    return place ? place->mesh : nullptr;
}

std::shared_ptr<Crowd3D> Navigation3DPlugin::findCrowd(const nodes::World& world, std::string_view name) const {
    const std::shared_ptr<WorldMeshes3D> held = findMeshes(world);
    const std::shared_ptr<const WorldMeshes3D::Place> place = held ? held->find(name) : nullptr;
    return place ? place->crowd : nullptr;
}

std::optional<math::DVec3> Navigation3DPlugin::findMeshOrigin(const nodes::World& world, std::string_view name) const {
    const std::shared_ptr<WorldMeshes3D> held = findMeshes(world);
    const std::shared_ptr<const WorldMeshes3D::Place> place = held ? held->find(name) : nullptr;
    return place ? std::optional(place->origin) : std::nullopt;
}

std::shared_ptr<WorldMeshes3D> Navigation3DPlugin::findMeshes(const nodes::World& world) {
    const auto* part = static_cast<const WorldMeshes3D::Part*>(world.findPart(kWorldPart));
    return part != nullptr ? part->getMeshes() : nullptr;
}

std::shared_ptr<const nodes::ComponentType> Navigation3DPlugin::getAgentType() const noexcept {
    return agent;
}

std::shared_ptr<const nodes::ComponentType> Navigation3DPlugin::getObstacleType() const noexcept {
    return obstacle;
}

void Navigation3DPlugin::stop(core::Engine&) {
    meshes.clear();
    rebuilding.clear();
    volumes.clear();
    crowds.clear();
    backendsService->stop();
}

void Navigation3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving(engine.getClock())) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Navigation3DPlugin::isMoving(const core::FrameClock& clock) const {
    return meshes.any([](const NavMesh3D& mesh) { return !mesh.isUpToDate(); }) || treeMeshes->isMoving(clock);
}

void Navigation3DPlugin::track(const std::shared_ptr<NavMesh3D>& mesh) {
    if (!meshes.any([&mesh](const NavMesh3D& known) { return &known == mesh.get(); })) {
        meshes.add(mesh);
    }
}

void Navigation3DPlugin::track(const std::shared_ptr<const NavVolume3D>& volume) {
    volumes.add(volume);
}

void Navigation3DPlugin::keepUntilUpToDate(const std::shared_ptr<NavMesh3D>& mesh) {
    if (!mesh->isUpToDate() && std::ranges::find(rebuilding, mesh) == rebuilding.end()) {
        rebuilding.push_back(mesh);
    }
}

void Navigation3DPlugin::track(const std::shared_ptr<Crowd3D>& crowd) {
    if (!crowds.any([&crowd](const Crowd3D& known) { return &known == crowd.get(); })) {
        crowds.add(crowd);
    }
}

void Navigation3DPlugin::draw(debug::DebugDrawClient target) {
    if (target.getDestination() != debug::DrawingDestination::View) {
        return;
    }

    // clang-format off
    meshes.forEach([this, &target](const NavMesh3D& mesh) {
        if (!mesh.getCapabilities().debugDrawing) {
            noteUndrawn();
            return;
        }

        PlacedDrawing3D placed(target, treeMeshes->getOffset(mesh));
        mesh.debugDraw(placed.getClient());
    });
    crowds.forEach([this, &target](const Crowd3D& crowd) {
        if (crowd.isDrawn()) {
            PlacedDrawing3D placed(target, treeMeshes->getOffset(crowd));
            crowd.debugDraw(placed.getClient());
        }
    });
    // clang-format on
    volumes.forEach([&target](const NavVolume3D& volume) { volume.debugDraw(target); });
}

// The log says once that the drawing leaves meshes out, since it covers every mesh of the app.
void Navigation3DPlugin::noteUndrawn() {
    if (!std::exchange(undrawnNoted, true)) {
        core::Log::warning("The debug drawing \"navigation3d\" leaves out the navigation meshes and the crowds of a backend that {}.", NavMesh3DClient::kWithoutDebugDrawing);
    }
}

} // namespace haylen::navigation3d
