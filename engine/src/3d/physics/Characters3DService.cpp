#include "3d/physics/Characters3DService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <vector>

#include "3d/physics/Bodies3DService.hpp"
#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/Shapes3DService.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CharacterGround3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/HelperVariants.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

Characters3DService::Characters3DService(Worlds3DService& made, Bodies3DService& held, Shapes3DService& lender) noexcept : worlds(made), bodies(held), shapes(lender), characters(made, "character") {}

void Characters3DService::stop() {
    owned.clear();
    characters.clear();
    engine = nullptr;
}

template <typename Kind, typename Options> HaylenHandle Characters3DService::keep(HaylenHandle world, HaylenOwner owner, Options options) {
    const std::shared_ptr<PhysicsWorld3D> holder = worlds.require(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto made = physics::WorldCalls::run([&] { return std::make_shared<Kind>(*holder, std::move(options)); });
    const HaylenHandle handle = characters.getHandle(world, made.get());
    owned.keep(made, lifetime);
    return handle;
}

template <typename Call> auto Characters3DService::visit(HaylenHandle character, Call call) const {
    const Character found = characters.require(character);
    return physics::WorldCalls::run([&] { return std::visit(call, found); });
}

Character3D& Characters3DService::requireWalking(HaylenHandle character) const {
    const Character found = characters.require(character);
    auto* const* walking = std::get_if<Character3D*>(&found);
    if (walking == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 3D character {} is a rigid one, which the steps of its world move. Its settings change through \"configureRigid\" and through its body.", character));
    }

    return **walking;
}

RigidCharacter3D& Characters3DService::requireRigid(HaylenHandle character) const {
    const Character found = characters.require(character);
    auto* const* rigid = std::get_if<RigidCharacter3D*>(&found);
    if (rigid == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 3D character {} is no rigid one. Its settings change through \"configure\".", character));
    }

    return **rigid;
}

void Characters3DService::apply(const Characters3DClient::Options& options, Character3D::Options& target) noexcept {
    target.up = options.up;
    target.maxSlopeAngle = options.maxSlopeAngle;
    target.stepHeight = options.stepHeight;
    target.floorDistance = options.floorDistance;
    target.mass = options.mass;
    target.strength = options.strength;
    target.padding = options.padding;
    target.recoverySpeed = options.recoverySpeed;
    target.predictiveDistance = options.predictiveDistance;
    target.gravity = options.gravity;
    target.category = options.category;
    target.mask = options.mask;
    target.enabled = options.enabled;
}

Characters3DClient::Options Characters3DService::getDefaultOptions() noexcept {
    const Character3D::Options defaults;
    return {
        .rotation = defaults.rotation,
        .up = defaults.up,
        .maxSlopeAngle = defaults.maxSlopeAngle,
        .stepHeight = defaults.stepHeight,
        .floorDistance = defaults.floorDistance,
        .mass = defaults.mass,
        .strength = defaults.strength,
        .padding = defaults.padding,
        .recoverySpeed = defaults.recoverySpeed,
        .predictiveDistance = defaults.predictiveDistance,
        .gravity = defaults.gravity,
        .category = defaults.category,
        .mask = defaults.mask,
        .innerBody = defaults.innerBody,
        .enabled = defaults.enabled,
    };
}

Characters3DClient::RigidOptions Characters3DService::getDefaultRigidOptions() noexcept {
    const RigidCharacter3D::Options defaults;
    return {
        .rotation = defaults.rotation,
        .up = defaults.up,
        .maxSlopeAngle = defaults.maxSlopeAngle,
        .mass = defaults.mass,
        .friction = defaults.friction,
        .gravityScale = defaults.gravityScale,
        .category = defaults.category,
        .mask = defaults.mask,
    };
}

HaylenHandle Characters3DService::create(HaylenHandle world, HaylenOwner owner, const Characters3DClient::Options& options) {
    Character3D::Options made;
    made.shape = shapes.require(options.shape);
    made.position = options.position;
    made.rotation = options.rotation;
    made.innerBody = options.innerBody;
    if (options.innerShape != 0) {
        made.innerShape = shapes.require(options.innerShape);
    }

    apply(options, made);
    return keep<Character3D>(world, owner, std::move(made));
}

HaylenHandle Characters3DService::createRigid(HaylenHandle world, HaylenOwner owner, const Characters3DClient::RigidOptions& options) {
    // clang-format off
    return keep<RigidCharacter3D>(world, owner, RigidCharacter3D::Options{
        .shape = shapes.require(options.shape),
        .position = options.position,
        .rotation = options.rotation,
        .up = options.up,
        .maxSlopeAngle = options.maxSlopeAngle,
        .mass = options.mass,
        .friction = options.friction,
        .gravityScale = options.gravityScale,
        .category = options.category,
        .mask = options.mask,
    });
    // clang-format on
}

void Characters3DService::release(HaylenHandle character) {
    characters.destroy(character);
}

std::vector<Characters3DService::Character> Characters3DService::collect(const PhysicsWorld3D& world) {
    std::vector<Character> every;
    every.reserve(world.characters.size() + world.rigidCharacters.size());
    every.insert(every.end(), world.characters.begin(), world.characters.end());
    every.insert(every.end(), world.rigidCharacters.begin(), world.rigidCharacters.end());
    return every;
}

void Characters3DService::listCharacters(HaylenHandle world, HaylenSink sink) {
    std::vector<HaylenHandle> handles;
    for (const Character& each : collect(*worlds.require(world))) {
        if (physics::HelperVariants::isValid(each)) {
            handles.push_back(characters.getHandle(world, each));
        }
    }

    for (const HaylenHandle handle : handles) {
        ContractTypes3D::write(sink, Characters3DClient::CharacterEntry{.character = handle});
    }
}

HaylenHandle Characters3DService::findOfBody(HaylenHandle world, HaylenHandle body) {
    const Body3D asked = bodies.require(world, body);
    const auto moves = [&asked](const auto* known) { return std::optional<Body3D>(known->getBody()) == asked; };
    for (const Character& each : collect(*asked.getWorld())) {
        if (std::visit(moves, each)) {
            return characters.getHandle(world, each);
        }
    }

    return 0;
}

bool Characters3DService::isRigid(HaylenHandle character) {
    return std::holds_alternative<RigidCharacter3D*>(characters.require(character));
}

math::Vec3 Characters3DService::getVelocity(HaylenHandle character) {
    return visit(character, [](const auto* asked) { return asked->getVelocity(); });
}

void Characters3DService::setVelocity(HaylenHandle character, math::Vec3 velocity) {
    visit(character, [velocity](auto* changed) { changed->setVelocity(velocity); });
}

void Characters3DService::update(HaylenHandle character, float seconds) {
    Character3D& moved = requireWalking(character);
    physics::WorldCalls::run([&] { moved.update(seconds); });
}

BodyTransform3D Characters3DService::getTransform(HaylenHandle character) {
    return visit(character, [](const auto* asked) { return ContractTypes3D::toContract(asked->getTransform()); });
}

void Characters3DService::setTransform(HaylenHandle character, const BodyTransform3D& transform) {
    visit(character, [&transform](auto* placed) { placed->setTransform(ContractTypes3D::fromContract(transform)); });
}

CharacterMotion3DClient::Ground Characters3DService::getGround(HaylenHandle character) {
    const CharacterGround3D ground = visit(character, [](const auto* asked) { return asked->getGround(); });
    return {.state = ContractTypes3D::toEnum<CharacterMotion3DClient::GroundState>(ground.state), .position = ground.position, .normal = ground.normal, .velocity = ground.velocity, .body = ground.body ? ground.body->getId() : 0};
}

bool Characters3DService::setShape(HaylenHandle character, HaylenHandle shape) {
    const std::shared_ptr<const CollisionShape3D> next = shapes.require(shape);
    return visit(character, [&next](auto* changed) { return changed->setShape(next); });
}

HaylenHandle Characters3DService::getBody(HaylenHandle character) {
    const std::optional<Body3D> body = visit(character, [](const auto* asked) { return std::optional<Body3D>(asked->getBody()); });
    return body ? body->getId() : 0;
}

void Characters3DService::configure(HaylenHandle character, const Characters3DClient::Options& options) {
    Character3D& changed = requireWalking(character);
    Character3D::Options next = changed.getOptions();
    apply(options, next);
    physics::WorldCalls::run([&] { changed.setOptions(next); });
}

void Characters3DService::configureRigid(HaylenHandle character, const Characters3DClient::RigidSettings& options) {
    RigidCharacter3D& changed = requireRigid(character);
    RigidCharacter3D::Options next = changed.getOptions();
    next.up = options.up;
    next.maxSlopeAngle = options.maxSlopeAngle;
    physics::WorldCalls::run([&] { changed.setOptions(next); });
}

HaylenInstance Characters3DService::getInstance(HaylenHandle character) {
    return physics::HelperVariants::toInstance(engine->getTypes(), characters.require(character));
}

HaylenHandle Characters3DService::fromInstance(HaylenInstance instance) {
    const std::optional<Character> given = physics::HelperVariants::fromInstance<Character>(engine->getTypes(), instance);
    if (!given) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no \"Character3D\" or \"RigidCharacter3D\".");
    }

    const HaylenHandle world = physics::HelperVariants::isValid(*given) ? worlds.getHandle(std::visit([](const auto* known) { return &known->getWorld(); }, *given)) : 0;
    if (world == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The 3D character was destroyed.");
    }

    return characters.getHandle(world, *given);
}

} // namespace haylen::physics3d
