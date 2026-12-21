#include "haylen/3d/navigation/Navigation3DPlugin.hpp"

#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::navigation3d {

void Navigation3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.navigation3d");
    definition.setName("3D navigation");
    definition.provide(*this);
    definition.hook<&Navigation3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Navigation3DPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void Navigation3DPlugin::start(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<NavMesh>, std::shared_ptr<NavMesh>, NavMesh>({
        .name = "navMesh3d",
        .extensions = {".navmesh"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return std::make_shared<NavMesh>(NavMesh::decode(request.bytes, request.path)); },
        .finalize = [this](std::shared_ptr<NavMesh> decoded, const assets::Manager::Request&) {
            track(decoded);
            return decoded;
        },
    }, getLifetime());
    // clang-format on
}

void Navigation3DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    core::JobSystem& jobs = engine.getJobs();
    meshes.forEach([&jobs](NavMesh& mesh) { mesh.update(&jobs); });
}

void Navigation3DPlugin::stop(core::Engine&) {
    meshes.clear();
}

void Navigation3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Navigation3DPlugin::isMoving() const {
    return meshes.any([](const NavMesh& mesh) { return !mesh.isUpToDate(); });
}

void Navigation3DPlugin::track(const std::shared_ptr<NavMesh>& mesh) {
    meshes.add(mesh);
}

} // namespace haylen::navigation3d
