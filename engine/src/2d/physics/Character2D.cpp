#include "haylen/2d/physics/Character2D.hpp"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>
#include <variant>
#include <vector>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/physics/StateBytes.hpp"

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

CollisionShape2D::Capsule Character2D::readCapsule(const CollisionShape2D* shape) {
    if (shape != nullptr && shape->getKind() == CollisionShape2D::Kind::Circle) {
        return {.radius = std::get<CollisionShape2D::Circle>(shape->getGeometry()).radius};
    }

    if (shape == nullptr || shape->getKind() != CollisionShape2D::Kind::Capsule) {
        throw std::invalid_argument("A 2D character takes a circle or an upright capsule as its shape.");
    }

    CollisionShape2D::Capsule capsule = std::get<CollisionShape2D::Capsule>(shape->getGeometry());
    if (capsule.first.x != 0.0F || capsule.second.x != 0.0F) {
        throw std::invalid_argument("The capsule of a 2D character stands upright, with both ends on the vertical line through its origin.");
    }

    if (capsule.first.y > capsule.second.y) {
        std::swap(capsule.first, capsule.second);
    }

    return capsule;
}

std::shared_ptr<const CollisionShape2D> Character2D::makeBodyShape(const CollisionShape2D& shape, float stepHeight) {
    CollisionShape2D::Capsule capsule = readCapsule(&shape);
    capsule.second.y -= stepHeight;
    return CollisionShape2D::make(capsule);
}

void Character2D::checkShape(const CollisionShape2D* value) const {
    const CollisionShape2D::Capsule capsule = readCapsule(value);
    const float height = capsule.second.y - capsule.first.y + capsule.radius * 2.0F;
    if (!(capsule.radius / world.getPixelsPerMeter() > kMinRadiusMeters) || !(options.stepHeight >= 0.0F) || !(height - options.stepHeight >= capsule.radius * 2.0F)) {
        throw std::invalid_argument("A character needs a radius of more than 0.01 meters, a step height of zero or more and a shape that leaves twice its radius above the step height.");
    }
}

// The part that collides runs from the top of the character down to the step height above its feet, and its body follows the motion that the simulation makes for it.
Character2D::Character2D(PhysicsWorld2D& owner, const Options& settings) : world(owner), options(settings), position(settings.position) {
    checkShape(options.shape.get());
    if (!(options.strength >= 0.0F)) {
        throw std::invalid_argument("A character needs a strength of zero or more.");
    }

    setMaxSlopeAngle(options.maxSlopeAngle);
    setFloorDistance(options.floorDistance);

    body = world.addBody({.type = Body2D::Type::Kinematic, .shape = makeBodyShape(*options.shape, options.stepHeight), .filter = options.filter, .events = {.contact = false, .hit = false}, .position = position, .locks = {.rotation = true}});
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

bool Character2D::switchShape(std::shared_ptr<const CollisionShape2D> value) {
    CharacterMotion2D& moving = changeMotion();
    checkShape(value.get());
    if (!moving.setShape(value, CharacterMotion2D::Fit::Checked)) {
        return false;
    }

    options.shape = std::move(value);
    return true;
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
    const CollisionShape2D::Capsule capsule = readCapsule(options.shape.get());
    physics::StateBytes::write(bytes, math::Vec3{capsule.first.y, capsule.second.y, capsule.radius});
    physics::StateBytes::write(bytes, options.maxSlopeAngle);
    physics::StateBytes::write(bytes, options.floorDistance);
    physics::StateBytes::write(bytes, position);
    physics::StateBytes::write(bytes, grounded);
    physics::StateBytes::write(bytes, onWall);
    physics::StateBytes::write(bytes, onCeiling);
    motion->saveState(bytes);
}

// A character leaves the world as it is destroyed, so a character that restores always has its motion. The parts of the simulation came back before it, so a shape that differs reaches the motion without a look at what stands around it.
bool Character2D::restoreState(std::span<const std::byte>& bytes) {
    math::Vec3 saved;
    if (!physics::StateBytes::read(bytes, saved)) {
        return false;
    }

    const CollisionShape2D::Capsule capsule = readCapsule(options.shape.get());
    if (saved != math::Vec3{capsule.first.y, capsule.second.y, capsule.radius}) {
        if (saved.x == 0.0F && saved.y == 0.0F) {
            options.shape = CollisionShape2D::make(CollisionShape2D::Circle{.radius = saved.z});
        } else {
            options.shape = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, saved.x}, .second = {0.0F, saved.y}, .radius = saved.z});
        }

        static_cast<void>(motion->setShape(options.shape, CharacterMotion2D::Fit::Forced));
    }

    const bool settled = physics::StateBytes::read(bytes, options.maxSlopeAngle) && physics::StateBytes::read(bytes, options.floorDistance) && physics::StateBytes::read(bytes, position);
    if (!settled || !physics::StateBytes::read(bytes, grounded) || !physics::StateBytes::read(bytes, onWall) || !physics::StateBytes::read(bytes, onCeiling)) {
        return false;
    }

    motion->configure(options.maxSlopeAngle, options.floorDistance);
    return motion->restoreState(bytes);
}

void Character2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void Character2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    const CollisionShape2D::Capsule capsule = readCapsule(options.shape.get());
    physics::StateBytes::mix(hash, {capsule.first.y, capsule.second.y, capsule.radius, options.maxSlopeAngle, options.floorDistance, position.x, position.y});
    hash.mix((grounded ? 1U : 0U) | (onWall ? 2U : 0U) | (onCeiling ? 4U : 0U));
    motion->hashState(hash);
}

} // namespace haylen::physics2d
