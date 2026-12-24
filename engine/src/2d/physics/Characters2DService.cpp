#include "2d/physics/Characters2DService.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

#include "2d/physics/Bodies2DService.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/HelperVariants.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

Characters2DService::Characters2DService(Worlds2DService& made, Bodies2DService& held) noexcept : worlds(made), bodies(held), characters(made, "character") {}

void Characters2DService::stop() {
    owned.clear();
    characters.clear();
    engine = nullptr;
}

Simulation2DClient::CharacterOptions Characters2DService::getDefaultOptions() noexcept {
    return ContractTypes2D::toContract(Character2D::Options{});
}

HaylenHandle Characters2DService::create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) {
    const std::shared_ptr<PhysicsWorld2D> holder = worlds.require(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto made = physics::WorldCalls::run([&] { return std::make_shared<Character2D>(*holder, ContractTypes2D::fromContract(options)); });
    const HaylenHandle handle = characters.getHandle(world, made.get());
    owned.keep(made, lifetime);
    return handle;
}

void Characters2DService::release(HaylenHandle character) {
    characters.destroy(character);
}

Character2D& Characters2DService::require(HaylenHandle character) const {
    return *std::get<Character2D*>(characters.require(character));
}

void Characters2DService::listCharacters(HaylenHandle world, HaylenSink sink) {
    std::vector<HaylenHandle> handles;
    for (Character2D* each : worlds.require(world)->characters) {
        if (each->isValid()) {
            handles.push_back(characters.getHandle(world, each));
        }
    }

    for (const HaylenHandle handle : handles) {
        ContractTypes2D::write(sink, Characters2DClient::CharacterEntry{.character = handle});
    }
}

HaylenHandle Characters2DService::findOfBody(HaylenHandle world, HaylenHandle body) {
    const Body2D asked = bodies.require(world, body);
    const std::vector<Character2D*>& every = asked.getWorld()->characters;
    const auto found = std::ranges::find_if(every, [&asked](const Character2D* each) { return each->getBody() == asked; });
    return found != every.end() ? characters.getHandle(world, *found) : 0;
}

math::Vec2 Characters2DService::move(HaylenHandle character, math::Vec2 delta) {
    Character2D& moved = require(character);
    return physics::WorldCalls::run([&] { return moved.move(delta); });
}

math::Vec2 Characters2DService::clip(HaylenHandle character, math::Vec2 velocity) {
    return require(character).clip(velocity);
}

void Characters2DService::dropThrough(HaylenHandle character, float seconds) {
    Character2D& falling = require(character);
    physics::WorldCalls::run([&] { falling.dropThrough(seconds); });
}

void Characters2DService::setPosition(HaylenHandle character, math::Vec2 position) {
    Character2D& placed = require(character);
    physics::WorldCalls::run([&] { placed.setPosition(position); });
}

CharacterMotion2DClient::State Characters2DService::getState(HaylenHandle character) {
    const Character2D& asked = require(character);
    return {.position = asked.getPosition(), .grounded = asked.isOnGround(), .onWall = asked.isOnWall(), .onCeiling = asked.isOnCeiling()};
}

CharacterMotion2DClient::Ground Characters2DService::getGround(HaylenHandle character) {
    const CharacterGround2D ground = require(character).getGround();
    return {.state = ContractTypes2D::toEnum<CharacterMotion2DClient::GroundState>(ground.state), .position = ground.position, .normal = ground.normal, .velocity = ground.velocity, .body = ground.body ? ground.body->getId() : 0};
}

HaylenHandle Characters2DService::getBody(HaylenHandle character) {
    return require(character).getBody().getId();
}

void Characters2DService::configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) {
    Character2D& changed = require(character);
    // clang-format off
    physics::WorldCalls::run([&] {
        changed.setMaxSlopeAngle(options.maxSlopeAngle);
        changed.setFloorDistance(options.floorDistance);
    });
    // clang-format on
}

HaylenInstance Characters2DService::getInstance(HaylenHandle character) {
    return physics::HelperVariants::toInstance(engine->getTypes(), characters.require(character));
}

HaylenHandle Characters2DService::fromInstance(HaylenInstance instance) {
    const std::optional<Character> given = physics::HelperVariants::fromInstance<Character>(engine->getTypes(), instance);
    if (!given) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no \"Character2D\".");
    }

    const HaylenHandle world = physics::HelperVariants::isValid(*given) ? worlds.getHandle(&std::get<Character2D*>(*given)->getWorld()) : 0;
    if (world == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The 2D character was destroyed.");
    }

    return characters.getHandle(world, *given);
}

} // namespace haylen::physics2d
