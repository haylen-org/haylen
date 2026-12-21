#include "haylen/2d/physics/Character2D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

// The capsule that collides runs from the top of the character down to the step height above its feet, and its body follows the motion that the simulation makes for it.
Character2D::Character2D(World2D& owner, const Options& settings) : world(owner), options(settings), position(settings.position) {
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
}

Character2D::~Character2D() {
    destroy();
}

void Character2D::destroy() {
    body.destroy();
    motion.reset();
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
    applyState(changeMotion().setPosition(value));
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

} // namespace haylen::physics2d
