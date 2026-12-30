#include "2d/physics/ForceFields2DService.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

ForceFields2DClient::Options ForceFields2DService::getDefaultOptions() noexcept {
    const ForceField2D::Options defaults;
    return {
        .kind = ContractTypes2D::toEnum<ForceFields2DClient::Kind>(defaults.kind),
        .position = defaults.position,
        .radius = defaults.radius,
        .size = defaults.size,
        .strength = defaults.strength,
        .direction = defaults.direction,
        .falloff = ContractTypes2D::toEnum<ForceFields2DClient::Falloff>(defaults.falloff),
        .minDistance = defaults.minDistance,
        .acceleration = defaults.acceleration,
        .density = defaults.density,
        .linearDrag = defaults.linearDrag,
        .angularDrag = defaults.angularDrag,
        .airDrag = defaults.airDrag,
        .lift = defaults.lift,
        .flow = defaults.flow,
        .filter = ContractTypes2D::toContract(defaults.filter),
        .enabled = defaults.enabled,
    };
}

HaylenHandle ForceFields2DService::add(HaylenHandle world, HaylenOwner owner, const ForceFields2DClient::Options& options) {
    const std::shared_ptr<PhysicsWorld2D> holder = worlds.require(world);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const ForceField2D::Options read = readOptions(*holder, options);
    return fields.add(holder, physics::WorldCalls::run([&] { return std::make_shared<ForceField2D>(*holder, read); }), lifetime);
}

void ForceFields2DService::configure(HaylenHandle field, const ForceFields2DClient::Options& options) {
    ForceField2D& changed = fields.require(field);
    const ForceField2D::Options read = readOptions(changed.getWorld(), options);
    physics::WorldCalls::run([&] { changed.setOptions(read); });
}

ForceFields2DClient::State ForceFields2DService::getState(HaylenHandle field) {
    const ForceField2D& asked = fields.require(field);
    return {.bounds = asked.getBounds(), .bodyCount = static_cast<std::uint32_t>(asked.getBodyCount())};
}

void ForceFields2DService::remove(HaylenHandle field) {
    fields.remove(field);
}

ForceField2D::Options ForceFields2DService::readOptions(PhysicsWorld2D& world, const ForceFields2DClient::Options& options) {
    ForceField2D::Options read{
        .kind = core::ContractEnums::convert<ForceField2D::Kind>(options.kind, "kind of a force field"),
        .position = options.position,
        .radius = options.radius,
        .size = options.size,
        .strength = options.strength,
        .direction = options.direction,
        .falloff = core::ContractEnums::convert<ForceField2D::Falloff>(options.falloff, "falloff of a force field"),
        .minDistance = options.minDistance,
        .acceleration = options.acceleration,
        .density = options.density,
        .linearDrag = options.linearDrag,
        .angularDrag = options.angularDrag,
        .airDrag = options.airDrag,
        .lift = options.lift,
        .flow = options.flow,
        .filter = ContractTypes2D::fromContract(options.filter),
        .enabled = options.enabled,
    };

    std::ranges::transform(options.points, std::back_inserter(read.points), [](const HaylenVec2& point) { return core::ContractValues::fromC(point); });
    read.exclusions.reserve(options.exclusions.size());
    for (const HaylenPhysics2DForceFields2DExclusion& item : options.exclusions) {
        const auto exclusion = ForceFields2DClient::Exclusion::fromC(item);
        read.exclusions.push_back({.body = exclusion.body != 0 ? std::optional(Body2D(&world, exclusion.body)) : std::nullopt, .position = exclusion.position, .rotation = exclusion.rotation, .size = exclusion.size});
    }

    return read;
}

} // namespace haylen::physics2d
