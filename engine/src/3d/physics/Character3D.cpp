#include "haylen/3d/physics/Character3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/CharacterMotion3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, Character3D::GroundState>, 4> Character3D::kGroundStateNames{{{"onGround", GroundState::OnGround}, {"onSteepGround", GroundState::OnSteepGround}, {"notSupported", GroundState::NotSupported}, {"inAir", GroundState::InAir}}};

std::optional<Character3D::GroundState> Character3D::groundStateFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kGroundStateNames, name, &std::pair<std::string_view, GroundState>::first);
    return found != kGroundStateNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Character3D::groundStateName(GroundState value) noexcept {
    return std::ranges::find(kGroundStateNames, value, &std::pair<std::string_view, GroundState>::second)->first;
}

Character3D::Character3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    checkShape(options.shape);
    if (options.innerShape != nullptr) {
        checkShape(options.innerShape);
    }

    QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
    options.rotation = options.rotation.getNormalized();
    motion = world.changeSimulation().createCharacter(options);
    if (options.innerBody) {
        body = world.adoptBody(motion->getBodyId());
    }

    hook = world.addStepHook(World::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
}

Character3D::~Character3D() {
    destroy();
}

// The body leaves the count of the world before the motion takes it out of the simulation.
void Character3D::destroy() noexcept {
    world.removeStepHook(hook);
    hook = 0;
    if (body) {
        world.forgetBody(body->getId());
        body.reset();
    }

    motion.reset();
}

void Character3D::check(const Options& value) const {
    const float upLength = value.up.getLength();
    if (!std::isfinite(upLength) || std::abs(upLength - 1.0F) > 1.0e-3F) {
        throw std::invalid_argument("The \"up\" direction of a 3D character must be a vector of length one.");
    }

    if (!std::isfinite(value.maxSlopeAngle) || value.maxSlopeAngle < 0.0F || value.maxSlopeAngle > math::Math::kPi * 0.5F) {
        throw std::invalid_argument("The \"maxSlopeAngle\" of a 3D character must be an angle from 0 to a quarter turn, in radians.");
    }

    const std::array<float, 7> sizes{value.stepHeight, value.floorDistance, value.mass, value.strength, value.padding, value.recoverySpeed, value.predictiveDistance};
    if (!std::ranges::all_of(sizes, [](float each) { return std::isfinite(each) && each >= 0.0F; })) {
        throw std::invalid_argument("The step height, floor distance, mass, strength, padding, recovery speed and predictive distance of a 3D character must be finite numbers of zero or more.");
    }

    if (value.recoverySpeed > 1.0F) {
        throw std::invalid_argument("The \"recoverySpeed\" of a 3D character is the share of an overlap that a step resolves, from 0 to 1.");
    }
}

void Character3D::checkShape(const std::shared_ptr<const CollisionShape3D>& value) const {
    if (value == nullptr) {
        throw std::invalid_argument("A 3D character needs a shape, such as a capsule.");
    }

    if (value->getBackendName() != world.getBackendName()) {
        throw std::invalid_argument(std::format("The shape of a 3D character was made by the 3D physics backend \"{}\", and the world takes only shapes of its own backend \"{}\".", value->getBackendName(), world.getBackendName()));
    }

    if (!value->isSolid()) {
        throw std::invalid_argument(std::format("A 3D character needs a shape with a volume, and a {} has none. Give it a capsule or a compound of convex shapes.", CollisionShape3D::kindName(value->getKind())));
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
    options = value;
    options.shape = shape;
    options.position = position;
    options.rotation = rotation;
    motion->configure(options);
}

// A character on ground it can climb rides the velocity of the ground, walks along the ground at the full length of its sideways velocity, which it keeps, and the ground holds what pulls it down. Anywhere else, and while it rises, as in a jump, the gravity of the world pulls it.
void Character3D::update(float deltaSeconds) {
    requireLive();
    if (!options.enabled || deltaSeconds <= 0.0F) {
        return;
    }

    motion->refreshGround();
    const CharacterMotion3D::Ground ground = motion->getGround();
    const bool held = ground.state == GroundState::OnGround;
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
    const bool slope = math::Vec3::dot(ground.normal, options.up) >= std::cos(options.maxSlopeAngle);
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

Body::Transform Character3D::getTransform() const {
    requireLive();
    return motion->getTransform();
}

void Character3D::setTransform(const Body::Transform& value) {
    requireLive();
    QueryValidator3D::checkTransform(value);
    motion->setTransform({.position = value.position, .rotation = value.rotation.getNormalized()});
}

Character3D::Ground Character3D::getGround() const {
    requireLive();
    const CharacterMotion3D::Ground ground = motion->getGround();
    Ground result{.state = ground.state, .position = ground.position, .normal = ground.normal, .velocity = ground.velocity};
    if (ground.body) {
        const Body standingOn{&world, world.getKey(), *ground.body};
        if (standingOn.isValid()) {
            result.body = standingOn;
        }
    }

    return result;
}

std::optional<Body> Character3D::getBody() const {
    requireLive();
    return body;
}

bool Character3D::isOnGround() const {
    return getGround().state == GroundState::OnGround;
}

bool Character3D::setShape(std::shared_ptr<const CollisionShape3D> value) {
    requireLive();
    checkShape(value);
    if (!motion->setShape(value)) {
        return false;
    }

    options.shape = std::move(value);
    return true;
}

} // namespace haylen::physics3d
