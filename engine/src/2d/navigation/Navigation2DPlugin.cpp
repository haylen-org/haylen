#include "haylen/2d/navigation/Navigation2DPlugin.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "2d/navigation/Backends2DService.hpp"
#include "2d/navigation/NavMeshes2DService.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/2d/navigation/NavMeshes2DClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::navigation2d {

Navigation2DPlugin::Navigation2DPlugin() : backendsService(std::make_unique<Backends2DService>(backends)), meshesService(std::make_unique<NavMeshes2DService>(*this)) {}

Navigation2DPlugin::~Navigation2DPlugin() = default;

void Navigation2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation2d");
    definition.setName("2D navigation");
    definition.provide(*this);
    definition.provide(Backends2DClient::kName, backendsService->getObject());
    definition.provide(NavMeshes2DClient::kName, meshesService->getObject());
    definition.readSection(kSection);
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Navigation2DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Navigation2DPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void Navigation2DPlugin::start(core::Engine& engine) {
    readSection(engine.getConfig());
    backendsService->start(core::LifetimesClient(lifetimesObject), engine.getJobs());
    meshesService->start(engine);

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

    drawings = debug::DrawingsClient(drawingsObject);
    if (drawings.isPresent()) {
        drawer = drawings.add(kDrawing, getClient(), 0);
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

void Navigation2DPlugin::stop(core::Engine&) {
    if (drawer != 0) {
        drawings.remove(std::exchange(drawer, 0));
    }

    meshes.clear();
    rebuilding.clear();
    crowds.clear();
    backendsService->stop();
}

void Navigation2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Navigation2DPlugin::isMoving() const {
    return meshes.any([](const NavMesh2D& mesh) { return !mesh.isUpToDate(); });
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

    meshes.forEach([&target](const NavMesh2D& mesh) { mesh.debugDraw(target); });
    crowds.forEach([&target](const Crowd2D& crowd) { crowd.debugDraw(target); });
}

} // namespace haylen::navigation2d
