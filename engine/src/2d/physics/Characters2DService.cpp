#include "2d/physics/Characters2DService.hpp"

#include <memory>
#include <utility>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

Characters2DService::Characters2DService(Worlds2DService& made) noexcept : worlds(made), characters(made, "character") {}

void Characters2DService::stop() noexcept {
    characters.clear();
    engine = nullptr;
}

Simulation2DClient::CharacterOptions Characters2DService::getDefaultOptions() noexcept {
    return ContractTypes2D::toContract(Character2D::Options{});
}

HaylenHandle Characters2DService::create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) {
    const std::shared_ptr<World2D> holder = worlds.require(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    auto made = physics::WorldCalls::run([&] { return std::make_unique<Character2D>(*holder, ContractTypes2D::fromContract(options)); });
    return characters.add(world, std::move(made), lifetime);
}

void Characters2DService::release(HaylenHandle character) {
    characters.release(character);
}

math::Vec2 Characters2DService::move(HaylenHandle character, math::Vec2 delta) {
    Character2D& moved = characters.require(character);
    return physics::WorldCalls::run([&] { return moved.move(delta); });
}

math::Vec2 Characters2DService::clip(HaylenHandle character, math::Vec2 velocity) {
    return characters.require(character).clip(velocity);
}

void Characters2DService::dropThrough(HaylenHandle character, float seconds) {
    Character2D& falling = characters.require(character);
    physics::WorldCalls::run([&] { falling.dropThrough(seconds); });
}

void Characters2DService::setPosition(HaylenHandle character, math::Vec2 position) {
    Character2D& placed = characters.require(character);
    physics::WorldCalls::run([&] { placed.setPosition(position); });
}

CharacterMotion2DClient::State Characters2DService::getState(HaylenHandle character) {
    const Character2D& asked = characters.require(character);
    return {.position = asked.getPosition(), .grounded = asked.isOnGround(), .onWall = asked.isOnWall(), .onCeiling = asked.isOnCeiling()};
}

CharacterMotion2DClient::Ground Characters2DService::getGround(HaylenHandle character) {
    const CharacterGround2D ground = characters.require(character).getGround();
    return {.state = ContractTypes2D::toEnum<CharacterMotion2DClient::GroundState>(ground.state), .position = ground.position, .normal = ground.normal, .velocity = ground.velocity, .body = ground.body ? ground.body->getId() : 0};
}

HaylenHandle Characters2DService::getBody(HaylenHandle character) {
    return characters.require(character).getBody().getId();
}

void Characters2DService::configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) {
    Character2D& changed = characters.require(character);
    // clang-format off
    physics::WorldCalls::run([&] {
        changed.setMaxSlopeAngle(options.maxSlopeAngle);
        changed.setFloorDistance(options.floorDistance);
    });
    // clang-format on
}

} // namespace haylen::physics2d
