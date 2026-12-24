#include "haylen/2d/physics/Character2D.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/StateBytes2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

void Character2D::describe(core::TypeBuilder<Character2D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    const core::TypeDescriptor::Flags kept{.serialize = true, .inspect = true};
    type.name("Character2D");
    type.validity<&Character2D::isValid>();
    type.property<&Character2D::getPosition, &Character2D::setPosition>("position", {.flags = kept});
    type.property<&Character2D::isOnGround>("onGround", {.flags = shown});
    type.property<&Character2D::isOnWall>("onWall", {.flags = shown});
    type.property<&Character2D::isOnCeiling>("onCeiling", {.flags = shown});
}

// The capsule that collides runs from the top of the character down to the step height above its feet, and its body follows the motion that the simulation makes for it.
Character2D::Character2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings), position(settings.position) {
    if (!(options.radius / world.getPixelsPerMeter() > kMinRadiusMeters) || !(options.stepHeight >= 0.0F) || !(options.height - options.stepHeight >= options.radius * 2.0F)) {
        throw std::invalid_argument("A character needs a radius of more than 0.01 meters, a step height of zero or more and a height that leaves twice the radius above the step height.");
    }

    if (!(options.strength >= 0.0F)) {
        throw std::invalid_argument("A character needs a strength of zero or more.");
    }

    setMaxSlopeAngle(options.maxSlopeAngle);
    setFloorDistance(options.floorDistance);

    const float top = -options.height * 0.5F + options.radius;
    const float bottom = options.height * 0.5F - options.stepHeight - options.radius;
    const std::shared_ptr<const CollisionShape2D> capsule = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, top}, .second = {0.0F, bottom}, .radius = options.radius});
    body = world.addBody({.type = Body2D::Type::Kinematic, .shape = capsule, .filter = options.filter, .events = {.contact = false, .hit = false}, .position = position, .locks = {.rotation = true}});
    try {
        motion = world.changeSimulation().createCharacter(body.getId(), options);
    } catch (...) {
        body.destroy();
        throw;
    }

    applyState(motion->setPosition(position));
    ending = world.addDestroyHook([this] { destroy(); });
    following = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [this](float deltaSeconds) { moveBody(deltaSeconds); });
    world.addHelper(*this);
    world.characters.push_back(this);
}

Character2D::~Character2D() {
    destroy();
}

void Character2D::destroy() {
    if (lifetime.isEnded()) {
        return;
    }

    // Ending the lifetime may let go of the last share of the character, which stays until the call ends.
    const std::shared_ptr<Character2D> held = weak_from_this().lock();
    std::erase(world.characters, this);
    world.removeHelper(*this);
    ending.disconnect();
    following.disconnect();
    body.destroy();
    motion.reset();
    lifetime.end();
}

CharacterMotion2D& Character2D::changeMotion() {
    if (!motion || !body.isValid()) {
        throw std::logic_error("The character was destroyed.");
    }

    world.finishReads();
    return *motion;
}

void Character2D::applyState(const CharacterMotion2D::State& state) noexcept {
    position = state.position;
    grounded = state.grounded;
    onWall = state.onWall;
    onCeiling = state.onCeiling;
}

void Character2D::moveBody(float deltaSeconds) {
    if (deltaSeconds > 0.0F && body.isValid()) {
        body.moveTo(position, 0.0F, deltaSeconds);
    }
}

void Character2D::setMaxSlopeAngle(float value) {
    if (!(value >= 0.0F && value < math::Math::kHalfPi)) {
        throw std::invalid_argument("A character needs a slope of zero or more and below half pi radians.");
    }

    options.maxSlopeAngle = value;
    if (motion) {
        motion->configure(options.maxSlopeAngle, options.floorDistance);
    }
}

void Character2D::setFloorDistance(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("A character needs a finite floor distance of zero or more.");
    }

    options.floorDistance = value;
    if (motion) {
        motion->configure(options.maxSlopeAngle, options.floorDistance);
    }
}

math::Vec2 Character2D::move(math::Vec2 delta) {
    CharacterMotion2D& moving = changeMotion();
    ValueValidator2D::checkFinite(delta, "A character moves by a vector of two finite numbers.");
    const math::Vec2 start = position;
    applyState(moving.move(delta));
    return position - start;
}

math::Vec2 Character2D::clip(math::Vec2 velocity) const {
    if (!motion || !body.isValid()) {
        return velocity;
    }

    return motion->clip(velocity);
}

void Character2D::dropThrough(float seconds) {
    CharacterMotion2D& moving = changeMotion();
    body.dropThrough(seconds);
    moving.leaveGround();
    grounded = false;
}

void Character2D::setPosition(math::Vec2 value) {
    CharacterMotion2D& moving = changeMotion();
    applyState(moving.setPosition(ValueValidator2D::checkBody("position", value)));
    world.restartMotion(body.getId());
}

CharacterGround2D Character2D::getGround() const {
    if (!motion || !body.isValid()) {
        return {};
    }

    const CharacterMotion2D::Ground found = motion->getGround();
    CharacterGround2D ground{.state = found.state, .position = found.position, .normal = found.normal, .velocity = found.velocity};
    if (found.body != 0) {
        ground.body = Body2D(&world, found.body);
    }

    return ground;
}

void Character2D::saveState(std::vector<std::byte>& bytes) const {
    StateBytes2D::write(bytes, options.maxSlopeAngle);
    StateBytes2D::write(bytes, options.floorDistance);
    StateBytes2D::write(bytes, position);
    StateBytes2D::write(bytes, grounded);
    StateBytes2D::write(bytes, onWall);
    StateBytes2D::write(bytes, onCeiling);
    motion->saveState(bytes);
}

// A character leaves the world as it is destroyed, so a character that restores always has its motion.
bool Character2D::restoreState(std::span<const std::byte>& bytes) {
    const bool settled = StateBytes2D::read(bytes, options.maxSlopeAngle) && StateBytes2D::read(bytes, options.floorDistance) && StateBytes2D::read(bytes, position);
    if (!settled || !StateBytes2D::read(bytes, grounded) || !StateBytes2D::read(bytes, onWall) || !StateBytes2D::read(bytes, onCeiling)) {
        return false;
    }

    motion->configure(options.maxSlopeAngle, options.floorDistance);
    return motion->restoreState(bytes);
}

void Character2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void Character2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    StateBytes2D::mix(hash, {options.maxSlopeAngle, options.floorDistance, position.x, position.y});
    hash.mix((grounded ? 1U : 0U) | (onWall ? 2U : 0U) | (onCeiling ? 4U : 0U));
    motion->hashState(hash);
}

} // namespace haylen::physics2d
