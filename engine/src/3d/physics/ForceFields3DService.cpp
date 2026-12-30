#include "3d/physics/ForceFields3DService.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

ForceFields3DClient::Options ForceFields3DService::getDefaultOptions() noexcept {
    const ForceField3D::Options defaults;
    return {
        .kind = ContractTypes3D::toEnum<ForceFields3DClient::Kind>(defaults.kind),
        .position = defaults.position,
        .rotation = defaults.rotation,
        .radius = defaults.radius,
        .size = defaults.size,
        .strength = defaults.strength,
        .direction = defaults.direction,
        .falloff = ContractTypes3D::toEnum<ForceFields3DClient::Falloff>(defaults.falloff),
        .minDistance = defaults.minDistance,
        .acceleration = defaults.acceleration,
        .replaceGravity = defaults.replaceGravity,
        .linearDrag = defaults.linearDrag,
        .angularDrag = defaults.angularDrag,
        .airDrag = defaults.airDrag,
        .density = defaults.density,
        .flow = defaults.flow,
        .mask = defaults.mask,
        .enabled = defaults.enabled,
    };
}

HaylenHandle ForceFields3DService::add(HaylenHandle world, HaylenOwner owner, const ForceFields3DClient::Options& options) {
    const std::shared_ptr<PhysicsWorld3D> holder = worlds.require(world);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const ForceField3D::Options read = readOptions(*holder, options);
    return fields.add(holder, physics::WorldCalls::run([&] { return std::make_shared<ForceField3D>(*holder, read); }), lifetime);
}

void ForceFields3DService::configure(HaylenHandle field, const ForceFields3DClient::Options& options) {
    ForceField3D& changed = fields.require(field);
    const ForceField3D::Options read = readOptions(changed.getWorld(), options);
    physics::WorldCalls::run([&] { changed.setOptions(read); });
}

ForceFields3DClient::State ForceFields3DService::getState(HaylenHandle field) {
    const ForceField3D& asked = fields.require(field);
    return {.bounds = asked.getBounds(), .bodyCount = static_cast<std::uint32_t>(asked.getBodyCount())};
}

void ForceFields3DService::remove(HaylenHandle field) {
    fields.remove(field);
}

ForceField3D::Options ForceFields3DService::readOptions(PhysicsWorld3D& world, const ForceFields3DClient::Options& options) {
    ForceField3D::Options read{
        .kind = core::ContractEnums::convert<ForceField3D::Kind>(options.kind, "kind of a force field"),
        .position = options.position,
        .rotation = options.rotation,
        .radius = options.radius,
        .size = options.size,
        .strength = options.strength,
        .direction = options.direction,
        .falloff = core::ContractEnums::convert<ForceField3D::Falloff>(options.falloff, "falloff of a force field"),
        .minDistance = options.minDistance,
        .acceleration = options.acceleration,
        .replaceGravity = options.replaceGravity,
        .linearDrag = options.linearDrag,
        .angularDrag = options.angularDrag,
        .airDrag = options.airDrag,
        .density = options.density,
        .flow = options.flow,
        .flowMapColumns = static_cast<int>(options.flowMapColumns),
        .mask = options.mask,
        .enabled = options.enabled,
    };

    std::vector<math::GerstnerWaves3D::Wave> waves;
    waves.reserve(options.waves.size());
    for (const HaylenPhysics3DForceFields3DWave& item : options.waves) {
        const auto wave = ForceFields3DClient::Wave::fromC(item);
        waves.push_back({.direction = wave.direction, .wavelength = wave.wavelength, .amplitude = wave.amplitude, .steepness = wave.steepness, .phase = wave.phase});
    }

    read.waves = math::GerstnerWaves3D(std::move(waves));
    std::ranges::transform(options.flowMap, std::back_inserter(read.flowMap), [](const HaylenVec2& velocity) { return core::ContractValues::fromC(velocity); });
    read.exclusions.reserve(options.exclusions.size());
    for (const HaylenPhysics3DForceFields3DExclusion& item : options.exclusions) {
        const auto exclusion = ForceFields3DClient::Exclusion::fromC(item);
        read.exclusions.push_back({.body = exclusion.body != 0 ? std::optional(Body3D(&world, world.getKey(), exclusion.body)) : std::nullopt, .position = exclusion.position, .rotation = exclusion.rotation, .size = exclusion.size});
    }

    return read;
}

} // namespace haylen::physics3d
