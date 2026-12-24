#include "3d/particles/Cloths3DService.hpp"

#include <cstdint>

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/SimulationMode3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/DeviceCalls.hpp"

namespace haylen::particles3d {

Cloth3D::Obstacle ClothTypes3D::toObstacle(const ContractObstacle& given) noexcept {
    const auto obstacle = Cloths3DClient::Obstacle::fromC(given);
    Cloth3D::Obstacle made{.position = obstacle.position, .radius = obstacle.radius, .velocity = obstacle.velocity};
    if (obstacle.isCapsule) {
        made.tip = obstacle.tip;
    }

    return made;
}

Cloths3DClient::Options Cloths3DService::getDefaults() noexcept {
    const Cloth3D::Options options;
    return {
        .position = options.position,
        .rotation = options.rotation,
        .simulation = SimulationMode3D::Gpu,
        .substeps = static_cast<std::uint32_t>(options.substeps),
        .iterations = static_cast<std::uint32_t>(options.iterations),
        .stiffness = options.stiffness,
        .foldStiffness = options.foldStiffness,
        .selfCollision = options.selfCollision,
        .damping = options.damping,
        .drag = options.drag,
        .gravity = options.gravity,
        .wind = options.wind,
        .gusts = options.gusts,
        .gustLength = options.gustLength,
        .thickness = options.thickness,
        .friction = options.friction,
        .motion = options.motion,
    };
}

HaylenHandle Cloths3DService::create(HaylenOwner owner, const Cloths3DClient::Options& options) {
    const std::shared_ptr<const graphics3d::Mesh3D::KeptData> kept = readMesh(options.mesh);
    const Cloth3D::Options settings = toOptions(options);
    return add(graphics::DeviceCalls::run([&] { return plugin.makeCloth(kept->data, settings); }), owner);
}

Cloths3DClient::Description Cloths3DService::describe(HaylenHandle cloth) {
    const Cloth3D& described = get(cloth);
    return {
        .vertexCount = static_cast<std::uint32_t>(described.getMesh().getVertexCount()),
        .pointCount = static_cast<std::uint32_t>(described.getPointCount()),
        .position = described.getPosition(),
        .rotation = described.getRotation(),
        .held = described.isHeld(),
        .gravity = described.getGravity(),
        .wind = described.getWind(),
        .gusts = described.getGusts(),
        .simulation = core::ContractEnums::convert<SimulationMode3D>(described.getSimulation(), "simulation of a cloth"),
    };
}

void Cloths3DService::setPose(HaylenHandle cloth, math::Vec3 position, math::Quat rotation) {
    Cloth3D& moved = get(cloth);
    core::ContractError::asInvalidResult([&] { moved.setPose(position, rotation); });
}

void Cloths3DService::releasePins(HaylenHandle cloth) {
    Cloth3D& released = get(cloth);
    graphics::DeviceCalls::run([&] { released.release(); });
}

void Cloths3DService::restart(HaylenHandle cloth) {
    get(cloth).restart();
}

void Cloths3DService::setWind(HaylenHandle cloth, math::Vec3 wind) {
    Cloth3D& blown = get(cloth);
    core::ContractError::asInvalidResult([&] { blown.setWind(wind); });
}

void Cloths3DService::setGusts(HaylenHandle cloth, float gusts) {
    Cloth3D& blown = get(cloth);
    core::ContractError::asInvalidResult([&] { blown.setGusts(gusts); });
}

Cloth3D::Options Cloths3DService::toOptions(const Cloths3DClient::Options& given) {
    Cloth3D::Options options{
        .pinned = {given.pinned.begin(), given.pinned.end()},
        .position = given.position,
        .rotation = given.rotation,
        .simulation = core::ContractEnums::convert<EmitterConfig3D::Simulation>(given.simulation, "simulation of a cloth"),
        .substeps = graphics::DeviceCalls::toInt(given.substeps),
        .iterations = graphics::DeviceCalls::toInt(given.iterations),
        .stiffness = given.stiffness,
        .foldStiffness = given.foldStiffness,
        .selfCollision = given.selfCollision,
        .damping = given.damping,
        .drag = given.drag,
        .gravity = given.gravity,
        .wind = given.wind,
        .gusts = given.gusts,
        .gustLength = given.gustLength,
        .thickness = given.thickness,
        .friction = given.friction,
        .motion = given.motion,
    };
    if (given.hasPinnedBox) {
        options.pinnedBox = given.pinnedBox;
    }

    if (given.hasBox) {
        options.box = given.box;
    }

    return options;
}

std::shared_ptr<const graphics3d::Mesh3D::KeptData> Cloths3DService::readMesh(HaylenHandle mesh) const {
    const auto& given = *static_cast<const graphics3d::Mesh3D*>(meshes.getInstance(mesh).pointer);
    std::shared_ptr<const graphics3d::Mesh3D::KeptData> kept = given.getKeptData();
    if (!kept) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The mesh of a cloth keeps no vertices in memory. Make it with \"keepData\".");
    }

    return kept;
}

} // namespace haylen::particles3d
