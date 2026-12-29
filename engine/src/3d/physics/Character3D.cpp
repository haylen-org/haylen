#include "haylen/3d/physics/Character3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>

#include "3d/physics/CharacterChecks3D.hpp"
#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/CharacterMotion3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

void Character3D::describe(core::TypeBuilder<Character3D>& type) {
    type.name("Character3D");
    type.validity<&Character3D::isValid>();
    type.property<&Character3D::getVelocity, &Character3D::setVelocity>("velocity", {.flags = {.serialize = true, .animate = true, .inspect = true}, .unit = "meters per second"});
    type.property<&Character3D::isOnGround>("onGround", {.flags = {.inspect = true}});
}

Character3D::Character3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    CharacterChecks3D::checkShape(world, options.shape);
    if (options.innerShape != nullptr) {
        CharacterChecks3D::checkShape(world, options.innerShape);
    }

    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    options.rotation = options.rotation.getNormalized();
    options.maxSlopeAngle = math::AngleLimit::quarterTurn().toExact(options.maxSlopeAngle);
    motion = world.changeSimulation().createCharacter(options);
    if (options.innerBody) {
        body = world.adoptBody(motion->getBodyId());
    }

    hook = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { destroy(); });
    world.characters.push_back(this);
    world.addHelper(*this);
}

Character3D::~Character3D() {
    destroy();
}

// The body leaves the count of the world before the motion takes it out of the simulation.
void Character3D::destroy() noexcept {
    if (motion == nullptr) {
        return;
    }

    // Ending the lifetime may let go of the last share of the character, which stays until the call ends.
    const std::shared_ptr<Character3D> held = weak_from_this().lock();
    std::erase(world.characters, this);
    world.removeHelper(*this);
    hook.disconnect();
    ending.disconnect();
    if (body) {
        world.forgetBody(body->getId());
        body.reset();
    }

    motion.reset();
    lifetime.end();
}

void Character3D::check(const Options& value) const {
    CharacterChecks3D::checkUp(value.up);
    CharacterChecks3D::checkSlope(value.maxSlopeAngle);

    const std::array<float, 7> sizes{value.stepHeight, value.floorDistance, value.mass, value.strength, value.padding, value.recoverySpeed, value.predictiveDistance};
    if (!std::ranges::all_of(sizes, [](float each) { return std::isfinite(each) && each >= 0.0F; })) {
        throw std::invalid_argument("The step height, floor distance, mass, strength, padding, recovery speed and predictive distance of a 3D character must be finite numbers of zero or more.");
    }

    if (value.mass > Body3D::kMaxMass) {
        throw std::invalid_argument("The mass of a 3D character must be a number from 0 to 1e15 kilograms.");
    }

    if (value.recoverySpeed > 1.0F) {
        throw std::invalid_argument("The \"recoverySpeed\" of a 3D character is the share of an overlap that a step resolves, from 0 to 1.");
    }
}

void Character3D::requireLive() const {
    if (motion == nullptr) {
        throw std::logic_error("The 3D character was destroyed.");
    }
}

void Character3D::setOptions(const Options& value) {
    requireLive();
    check(value);
    if (value.padding != options.padding || value.predictiveDistance != options.predictiveDistance) {
        throw std::invalid_argument("The \"padding\" and the \"predictiveDistance\" of a 3D character stay as it was made with. Make another character to change them.");
    }

    if (value.innerBody != options.innerBody || value.innerShape != options.innerShape || value.category != options.category) {
        throw std::invalid_argument("The body of a 3D character stays as the character was made with. Change its category, mask and data through the body, or make another character.");
    }

    const std::shared_ptr<const CollisionShape3D> shape = options.shape;
    const math::Vec3 position = options.position;
    const math::Quat rotation = options.rotation;
    const bool masked = value.mask != options.mask;
    options = value;
    options.shape = shape;
    options.position = position;
    options.rotation = rotation;
    options.maxSlopeAngle = math::AngleLimit::quarterTurn().toExact(value.maxSlopeAngle);
    motion->configure(options);
    if (body && masked) {
        CollisionFilter3D filter = body->getFilter();
        filter.mask = options.mask;
        body->setFilter(filter);
    }
}

// A character on ground it can climb rides the velocity of the ground, walks along the ground at the full length of its sideways velocity, which it keeps, and the ground holds what pulls it down. Anywhere else, and while it rises, as in a jump, the gravity of the world pulls it.
void Character3D::update(float deltaSeconds) {
    requireLive();
    if (!options.enabled || deltaSeconds <= 0.0F) {
        return;
    }

    motion->refreshGround();
    const CharacterGround3D::Found ground = motion->getGround();
    const bool held = ground.state == CharacterGround3D::State::OnGround;
    const bool walking = held && math::Vec3::dot(velocity, options.up) <= 0.0F;
    const math::Vec3 carried = held ? ground.velocity : math::Vec3{};
    const math::Vec3 gravity = options.gravity ? world.getGravity() : math::Vec3{};
    if (!walking) {
        velocity = velocity + gravity * deltaSeconds;
        velocity = motion->move(velocity + carried, gravity, deltaSeconds) - carried;
        return;
    }

    // The motion slides a sideways velocity along a slope at the share of it that lies in the slope, so the character moves faster sideways by the inverse of that share, and keeps the sideways part of the velocity that the geometry let through at that share, so walls and steep ground take from it while a slope it can climb leaves it whole. The ground averages the normals of what the character touches, so a ground that leans more than the slope of the character holds a wall or an edge beside the floor, which the character slides along as it is.
    const math::Vec3 sideways = velocity - options.up * math::Vec3::dot(velocity, options.up);
    const math::Vec3 inSlope = sideways - ground.normal * math::Vec3::dot(sideways, ground.normal);
    const bool slope = math::Vec3::dot(ground.normal, options.up) >= math::Math::cos(options.maxSlopeAngle);
    const float share = slope && inSlope.getLength() > kStill ? inSlope.getLength() / sideways.getLength() : 1.0F;
    const math::Vec3 moved = motion->move(sideways / share + carried, gravity, deltaSeconds) - carried;
    velocity = (moved - options.up * math::Vec3::dot(moved, options.up)) * share;
}

math::Vec3 Character3D::getVelocity() const {
    requireLive();
    return velocity;
}

void Character3D::setVelocity(math::Vec3 value) {
    requireLive();
    if (!value.isFinite()) {
        throw std::invalid_argument("The velocity of a 3D character must be a vector of finite numbers.");
    }

    velocity = value;
}

Body3D::Transform Character3D::getTransform() const {
    requireLive();
    return motion->getTransform();
}

void Character3D::setTransform(const Body3D::Transform& value) {
    requireLive();
    QueryValidator3D::checkTransform(value);
    motion->setTransform({.position = value.position, .rotation = value.rotation.getNormalized()});
    if (body) {
        world.restartMotion(body->getId());
    }
}

CharacterGround3D Character3D::getGround() const {
    requireLive();
    return CharacterGround3D::resolve(world, motion->getGround());
}

std::optional<Body3D> Character3D::getBody() const {
    requireLive();
    return body;
}

bool Character3D::isOnGround() const {
    return getGround().state == CharacterGround3D::State::OnGround;
}

bool Character3D::switchShape(std::shared_ptr<const CollisionShape3D> value) {
    requireLive();
    CharacterChecks3D::checkShape(world, value);
    if (!motion->setShape(value, CharacterFit3D::Checked)) {
        return false;
    }

    options.shape = std::move(value);
    return true;
}

void Character3D::saveState(WorldState3D::Writer& state) const {
    state.write(Settings::of(options));
    state.write(velocity);
    state.share(options.shape);
}

// The shape comes back without a look at the room around it, since the geometry of the world comes back after it, and only when it differs, so a character that kept its shape keeps the contacts of its body.
bool Character3D::restoreState(WorldState3D::Reader& state) {
    Settings settings;
    std::shared_ptr<const CollisionShape3D> shape;
    if (!state.read(settings) || !state.read(velocity) || !state.take(shape)) {
        return false;
    }

    if (shape != options.shape) {
        static_cast<void>(motion->setShape(shape, CharacterFit3D::Forced));
        options.shape = std::move(shape);
    }

    settings.applyTo(options);
    motion->configure(options);
    return true;
}

void Character3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(std::bit_cast<std::uint32_t>(options.padding));
    hash.mix(std::bit_cast<std::uint32_t>(options.predictiveDistance));
    hash.mix(static_cast<std::uint64_t>(options.innerBody));
    hash.mix(static_cast<std::uint64_t>(options.innerShape != nullptr));
}

void Character3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    const auto [position, rotation] = motion->getTransform();
    physics::StateBytes::mix(hash, {position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, rotation.w, velocity.x, velocity.y, velocity.z});
    physics::StateBytes::mix(hash, {options.up.x, options.up.y, options.up.z, options.maxSlopeAngle, options.stepHeight, options.floorDistance, options.mass, options.strength, options.recoverySpeed});
    hash.mix(options.mask);
    hash.mix((options.gravity ? 1U : 0U) | (options.enabled ? 2U : 0U));

    // The shape shows in its size, as when the character crouches.
    const math::Box3D bounds = options.shape->getBounds();
    physics::StateBytes::mix(hash, {bounds.min.x, bounds.min.y, bounds.min.z, bounds.max.x, bounds.max.y, bounds.max.z, options.shape->getVolume()});
}

Character3D::Settings Character3D::Settings::of(const Options& options) noexcept {
    return {
        .up = options.up,
        .maxSlopeAngle = options.maxSlopeAngle,
        .stepHeight = options.stepHeight,
        .floorDistance = options.floorDistance,
        .mass = options.mass,
        .strength = options.strength,
        .recoverySpeed = options.recoverySpeed,
        .mask = options.mask,
        .gravity = options.gravity,
        .enabled = options.enabled,
    };
}

void Character3D::Settings::applyTo(Options& target) const noexcept {
    target.up = up;
    target.maxSlopeAngle = maxSlopeAngle;
    target.stepHeight = stepHeight;
    target.floorDistance = floorDistance;
    target.mass = mass;
    target.strength = strength;
    target.recoverySpeed = recoverySpeed;
    target.mask = mask;
    target.gravity = gravity;
    target.enabled = enabled;
}

} // namespace haylen::physics3d
