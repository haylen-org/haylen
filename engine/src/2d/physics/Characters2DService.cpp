#include "2d/physics/Characters2DService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <vector>

#include "2d/physics/Bodies2DService.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CharacterGround2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/HelperVariants.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

Characters2DService::Characters2DService(Worlds2DService& made, Bodies2DService& held, Shapes2DService& lender) noexcept : worlds(made), bodies(held), shapes(lender), characters(made, "character") {}

void Characters2DService::stop() {
    owned.clear();
    characters.clear();
    engine = nullptr;
}

template <typename Kind, typename Options> HaylenHandle Characters2DService::keep(HaylenHandle world, HaylenOwner owner, const Options& options) {
    const std::shared_ptr<PhysicsWorld2D> holder = worlds.require(world);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const auto made = physics::WorldCalls::run([&] { return std::make_shared<Kind>(*holder, options); });
    const HaylenHandle handle = characters.getHandle(world, made.get());
    owned.keep(made, lifetime);
    return handle;
}

template <typename Call> auto Characters2DService::visit(HaylenHandle character, Call call) const {
    const Character found = characters.require(character);
    return physics::WorldCalls::run([&] { return std::visit(call, found); });
}

Character2D& Characters2DService::requireWalking(HaylenHandle character) const {
    const Character found = characters.require(character);
    auto* const* walking = std::get_if<Character2D*>(&found);
    if (walking == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 2D character {} is a rigid one, which the steps of its world move. It moves with \"setVelocity\", its settings change through \"configureRigid\" and its place is that of its body.", character));
    }

    return **walking;
}

RigidCharacter2D& Characters2DService::requireRigid(HaylenHandle character) const {
    const Character found = characters.require(character);
    auto* const* rigid = std::get_if<RigidCharacter2D*>(&found);
    if (rigid == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 2D character {} is no rigid one. It moves with \"move\" and its settings change through \"configure\".", character));
    }

    return **rigid;
}

Simulation2DClient::CharacterOptions Characters2DService::getDefaultOptions() noexcept {
    return ContractTypes2D::toContract(Character2D::Options{});
}

Characters2DClient::RigidOptions Characters2DService::getDefaultRigidOptions() noexcept {
    const RigidCharacter2D::Options defaults;
    return {
        .maxSlopeAngle = defaults.maxSlopeAngle,
        .mass = defaults.mass,
        .friction = defaults.friction,
        .gravityScale = defaults.gravityScale,
        .filter = ContractTypes2D::toContract(defaults.filter),
    };
}

HaylenHandle Characters2DService::create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) {
    Character2D::Options made = ContractTypes2D::fromContract(options);
    made.shape = shapes.require(options.shape);
    return keep<Character2D>(world, owner, made);
}

HaylenHandle Characters2DService::createRigid(HaylenHandle world, HaylenOwner owner, const Characters2DClient::RigidOptions& options) {
    // clang-format off
    return keep<RigidCharacter2D>(world, owner, RigidCharacter2D::Options{
        .shape = shapes.require(options.shape),
        .position = options.position,
        .maxSlopeAngle = options.maxSlopeAngle,
        .mass = options.mass,
        .friction = options.friction,
        .gravityScale = options.gravityScale,
        .filter = ContractTypes2D::fromContract(options.filter),
    });
    // clang-format on
}

void Characters2DService::release(HaylenHandle character) {
    characters.destroy(character);
}

std::vector<Characters2DService::Character> Characters2DService::collect(const PhysicsWorld2D& world) {
    std::vector<Character> every;
    every.reserve(world.characters.size() + world.rigidCharacters.size());
    every.insert(every.end(), world.characters.begin(), world.characters.end());
    every.insert(every.end(), world.rigidCharacters.begin(), world.rigidCharacters.end());
    return every;
}

void Characters2DService::listCharacters(HaylenHandle world, HaylenSink sink) {
    std::vector<HaylenHandle> handles;
    for (const Character& each : collect(*worlds.require(world))) {
        if (physics::HelperVariants::isValid(each)) {
            handles.push_back(characters.getHandle(world, each));
        }
    }

    for (const HaylenHandle handle : handles) {
        ContractTypes2D::write(sink, Characters2DClient::CharacterEntry{.character = handle});
    }
}

HaylenHandle Characters2DService::findOfBody(HaylenHandle world, HaylenHandle body) {
    const Body2D asked = bodies.require(world, body);
    const auto moves = [&asked](const auto* known) { return known->getBody() == asked; };
    for (const Character& each : collect(*asked.getWorld())) {
        if (std::visit(moves, each)) {
            return characters.getHandle(world, each);
        }
    }

    return 0;
}

bool Characters2DService::isRigid(HaylenHandle character) {
    return std::holds_alternative<RigidCharacter2D*>(characters.require(character));
}

math::Vec2 Characters2DService::move(HaylenHandle character, math::Vec2 delta) {
    Character2D& moved = requireWalking(character);
    return physics::WorldCalls::run([&] { return moved.move(delta); });
}

math::Vec2 Characters2DService::clip(HaylenHandle character, math::Vec2 velocity) {
    return requireWalking(character).clip(velocity);
}

void Characters2DService::dropThrough(HaylenHandle character, float seconds) {
    Character2D& falling = requireWalking(character);
    physics::WorldCalls::run([&] { falling.dropThrough(seconds); });
}

math::Vec2 Characters2DService::getVelocity(HaylenHandle character) {
    return requireRigid(character).getVelocity();
}

void Characters2DService::setVelocity(HaylenHandle character, math::Vec2 velocity) {
    RigidCharacter2D& changed = requireRigid(character);
    physics::WorldCalls::run([&] { changed.setVelocity(velocity); });
}

void Characters2DService::setPosition(HaylenHandle character, math::Vec2 position) {
    visit(character, [position](auto* placed) { placed->setPosition(position); });
}

CharacterMotion2DClient::State Characters2DService::getState(HaylenHandle character) {
    const Character2D& asked = requireWalking(character);
    return {.position = asked.getPosition(), .grounded = asked.isOnGround(), .onWall = asked.isOnWall(), .onCeiling = asked.isOnCeiling()};
}

CharacterMotion2DClient::Ground Characters2DService::getGround(HaylenHandle character) {
    const CharacterGround2D ground = visit(character, [](const auto* asked) { return asked->getGround(); });
    return {.state = ContractTypes2D::toEnum<CharacterMotion2DClient::GroundState>(ground.state), .position = ground.position, .normal = ground.normal, .velocity = ground.velocity, .body = ground.body ? ground.body->getId() : 0};
}

bool Characters2DService::switchShape(HaylenHandle character, HaylenHandle shape) {
    const std::shared_ptr<const CollisionShape2D> next = shapes.require(shape);
    return visit(character, [&next](auto* changed) { return changed->switchShape(next); });
}

HaylenHandle Characters2DService::getBody(HaylenHandle character) {
    return visit(character, [](const auto* asked) { return asked->getBody().getId(); });
}

void Characters2DService::configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) {
    Character2D& changed = requireWalking(character);
    // clang-format off
    physics::WorldCalls::run([&] {
        changed.setMaxSlopeAngle(options.maxSlopeAngle);
        changed.setFloorDistance(options.floorDistance);
    });
    // clang-format on
}

void Characters2DService::configureRigid(HaylenHandle character, const Characters2DClient::RigidSettings& options) {
    RigidCharacter2D& changed = requireRigid(character);
    physics::WorldCalls::run([&] { changed.setMaxSlopeAngle(options.maxSlopeAngle); });
}

HaylenInstance Characters2DService::getInstance(HaylenHandle character) {
    return physics::HelperVariants::toInstance(engine->getTypes(), characters.require(character));
}

HaylenHandle Characters2DService::fromInstance(HaylenInstance instance) {
    const std::optional<Character> given = physics::HelperVariants::fromInstance<Character>(engine->getTypes(), instance);
    if (!given) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no \"Character2D\" or \"RigidCharacter2D\".");
    }

    const HaylenHandle world = physics::HelperVariants::isValid(*given) ? worlds.getHandle(std::visit([](const auto* known) { return &known->getWorld(); }, *given)) : 0;
    if (world == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The 2D character was destroyed.");
    }

    return characters.getHandle(world, *given);
}

} // namespace haylen::physics2d
