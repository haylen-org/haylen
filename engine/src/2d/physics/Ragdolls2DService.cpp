#include "2d/physics/Ragdolls2DService.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <vector>

#include "2d/physics/Bodies2DService.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

Ragdolls2DService::Ragdolls2DService(Worlds2DService& made, Bodies2DService& held) noexcept : worlds(made), bodies(held) {}

void Ragdolls2DService::stop() {
    owned.clear();
    handed.reset();
    engine = nullptr;
}

bool Ragdolls2DService::Owned::isValid() const noexcept {
    return std::ranges::any_of(ragdoll.getBodies(), &Body2D::isValid);
}

void Ragdolls2DService::Owned::destroy() {
    ragdoll.destroy();
}

Ragdolls2DClient::Options Ragdolls2DService::getDefaultOptions() noexcept {
    const Ragdoll2D::Options defaults;
    return {
        .position = defaults.position,
        .height = defaults.height,
        .density = defaults.density,
        .friction = defaults.friction,
        .stiffness = defaults.stiffness,
        .filter = ContractTypes2D::toContract(defaults.filter),
        .linearVelocity = defaults.linearVelocity,
    };
}

HaylenHandle Ragdolls2DService::add(HaylenHandle world, HaylenOwner owner, const Ragdolls2DClient::Options& options) {
    const std::shared_ptr<World2D> holder = worlds.require(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const Ragdoll2D::Options settings{
        .position = options.position,
        .height = options.height,
        .density = options.density,
        .friction = options.friction,
        .stiffness = options.stiffness,
        .filter = ContractTypes2D::fromContract(options.filter),
        .linearVelocity = options.linearVelocity,
    };
    const Ragdoll2D made = physics::WorldCalls::run([&] { return Ragdoll2D::create(*holder, settings); });
    if (owner != 0) {
        owned.keep({.ragdoll = made}, lifetime);
    }

    return getRoot(made).getId();
}

void Ragdolls2DService::remove(HaylenHandle world, HaylenHandle ragdoll) {
    Ragdoll2D removed = require(world, ragdoll);
    physics::WorldCalls::run([&] { removed.destroy(); });
}

void Ragdolls2DService::listRagdolls(HaylenHandle world, HaylenSink ragdolls) {
    const std::vector<Ragdoll2D> every = worlds.require(world)->ragdolls;
    for (const Ragdoll2D& each : every) {
        if (getRoot(each).isValid()) {
            ContractTypes2D::write(ragdolls, Ragdolls2DClient::RagdollEntry{.ragdoll = getRoot(each).getId()});
        }
    }
}

HaylenHandle Ragdolls2DService::findOfBody(HaylenHandle world, HaylenHandle body) {
    const Body2D asked = bodies.require(world, body);
    const std::vector<Ragdoll2D>& every = asked.getWorld()->ragdolls;
    const auto holds = [&asked](const Ragdoll2D& each) { return getRoot(each).isValid() && std::ranges::find(each.getBodies(), asked) != each.getBodies().end(); };
    const auto found = std::ranges::find_if(every, holds);
    return found != every.end() ? getRoot(*found).getId() : 0;
}

Ragdoll2D Ragdolls2DService::require(HaylenHandle world, HaylenHandle ragdoll) const {
    const std::vector<Ragdoll2D>& every = worlds.require(world)->ragdolls;
    const auto found = std::ranges::find_if(every, [ragdoll](const Ragdoll2D& each) { return getRoot(each).isValid() && getRoot(each).getId() == ragdoll; });
    if (found == every.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 2D physics world {} holds no ragdoll with the root body {}. It was removed, its root body is gone, or it belongs to another world.", world, ragdoll));
    }

    return *found;
}

Ragdolls2DClient::PartState Ragdolls2DService::getPart(HaylenHandle world, HaylenHandle ragdoll, Ragdolls2DClient::Part part) {
    const auto place = core::ContractEnums::convert<Ragdoll2D::Part>(part, "part of a ragdoll");
    const Ragdoll2D asked = require(world, ragdoll);
    const Body2D body = asked.getBody(place);
    const std::optional<Joint2D> joint = asked.getJoint(place);
    return {.body = body.isValid() ? body.getId() : 0, .joint = joint && joint->isValid() ? joint->getId() : 0};
}

float Ragdolls2DService::getMass(HaylenHandle world, HaylenHandle ragdoll) {
    return require(world, ragdoll).getMass();
}

HaylenInstance Ragdolls2DService::getInstance(HaylenHandle world, HaylenHandle ragdoll) {
    handed = require(world, ragdoll);
    return {.type = engine->getTypes().get<Ragdoll2D>().getId(), .pointer = &*handed};
}

Ragdolls2DClient::RagdollOfWorld Ragdolls2DService::fromInstance(HaylenInstance instance) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Ragdoll2D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no \"Ragdoll2D\".");
    }

    const Ragdoll2D& given = *static_cast<const Ragdoll2D*>(instance.pointer);
    const HaylenHandle world = getRoot(given).isValid() ? worlds.getHandle(given.getWorld()) : 0;
    if (world == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The 2D ragdoll was destroyed.");
    }

    return {.world = world, .ragdoll = getRoot(given).getId()};
}

} // namespace haylen::physics2d
