#include "haylen/3d/physics/Grabber3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

Grabber3D::Grabber3D(PhysicsWorld3D& owner, const Options& settings) : world(owner), options(settings) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
    world.addHelper(*this);
}

Grabber3D::~Grabber3D() {
    destroy();
}

void Grabber3D::destroy() noexcept {
    destroyed = true;
    world.removeHelper(*this);
    hook.disconnect();
    originHook.disconnect();
    held.reset();
}

void Grabber3D::check(const Options& value) {
    const bool finite = std::isfinite(value.strength) && std::isfinite(value.spring.frequency) && std::isfinite(value.spring.damping);
    if (!finite || value.strength <= 0.0F || value.spring.frequency <= 0.0F || value.spring.damping <= 0.0F) {
        throw std::invalid_argument("A 3D grabber needs a positive and finite \"strength\", and a \"spring\" with a positive and finite \"frequency\" and \"damping\".");
    }
}

void Grabber3D::setOptions(const Options& value) {
    check(value);
    options = value;
}

bool Grabber3D::grab(const math::Ray3D& ray) {
    const std::optional<RaycastHit3D> hit = world.raycast(ray, {.mask = options.mask});
    if (!hit || hit->body.getType() != Body3D::Type::Dynamic) {
        return false;
    }

    grab(hit->body, hit->hit.point);
    return true;
}

void Grabber3D::grab(const Body3D& body, math::Vec3 point) {
    if (body.getWorldKey() != world.getKey() || !body.isValid() || body.getType() != Body3D::Type::Dynamic) {
        throw std::invalid_argument("A 3D grabber takes a live dynamic body of its world.");
    }

    if (!point.isFinite()) {
        throw std::invalid_argument("A 3D grabber takes a body by a point of finite numbers.");
    }

    const Body3D::Transform transform = body.getTransform();
    anchor = transform.rotation.getInverse().rotate(point - transform.position);
    target = point;
    held = body;
}

void Grabber3D::moveTo(math::Vec3 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("A 3D grabber moves to a target of finite numbers.");
    }

    target = value;
}

void Grabber3D::release() noexcept {
    held.reset();
}

math::Vec3 Grabber3D::getHandle() const {
    if (!held || !held->isValid()) {
        return target;
    }

    const Body3D::Transform transform = held->getTransform();
    return transform.position + transform.rotation.rotate(anchor);
}

// The spring is soft and implicit, as a solver solves a soft joint: every step gives the held point the impulse that carries it toward its target by the stiffness and damping of the frequency over that step, through the mass that the point has, which takes the turn of the body around its center of mass with its weight. So a point far from the center of mass follows as calmly as one on it, and no step makes the spring overshoot. The impulse stays below the strength times the weight of the body over the step.
void Grabber3D::update(float deltaSeconds) {
    if (!held || deltaSeconds <= 0.0F) {
        return;
    }

    if (!held->isValid() || held->getType() != Body3D::Type::Dynamic) {
        held.reset();
        return;
    }

    if (!held->isEnabled()) {
        return;
    }

    const math::Vec3 handle = getHandle();
    const math::Vec3 arm = handle - held->getWorldCenter();

    const float angular = 2.0F * math::Math::kPi * options.spring.frequency;
    const float spread = 2.0F * options.spring.damping + deltaSeconds * angular;
    const float stiffness = deltaSeconds * angular * spread;
    const float share = stiffness / (1.0F + stiffness);
    const float bias = angular / spread;

    const math::Vec3 error = handle - target;
    const math::Vec3 velocity = held->getVelocityAt(handle);
    math::Vec3 impulse = getImpulse(*held, arm, (velocity + error * bias) * -share);
    const float limit = options.strength * held->getMass() * math::Math::kStandardGravity * deltaSeconds;
    const float size = impulse.getLength();
    if (size > limit) {
        impulse = impulse * (limit / size);
    }

    held->applyImpulse(impulse, handle);
}

// The columns tell how a unit impulse along each axis changes the velocity of the point, through the mass and the inverse inertia of the body, and make a symmetric matrix, which the pivots of its rows solve. A point far beside a thin body turns it millions of times more easily than it moves it, which only numbers of 64 bits tell apart. The turn of the body only adds to how the point gives way, so no pivot lies below the inverse mass but by the rounding of the inverse inertia.
math::Vec3 Grabber3D::getImpulse(const Body3D& body, math::Vec3 arm, math::Vec3 change) {
    const double inverseMass = 1.0 / body.getMass();
    const math::Mat3 inverseInertia = body.getInverseInertia();
    const math::DVec3 reach = math::DVec3::fromVec3(arm);
    const auto respond = [&](math::DVec3 push) { return push * inverseMass + math::DVec3::cross(multiply(inverseInertia, math::DVec3::cross(reach, push)), reach); };
    const math::DVec3 x = respond({1.0, 0.0, 0.0});
    const math::DVec3 y = respond({0.0, 1.0, 0.0});
    const math::DVec3 z = respond({0.0, 0.0, 1.0});

    const double pivotX = std::max(x.x, inverseMass);
    const double shareXy = x.y / pivotX;
    const double shareXz = x.z / pivotX;
    const double pivotY = std::max(y.y - shareXy * x.y, inverseMass);
    const double shareYz = (y.z - shareXy * x.z) / pivotY;
    const double pivotZ = std::max(z.z - shareXz * x.z - shareYz * shareYz * pivotY, inverseMass);

    const double restY = change.y - shareXy * change.x;
    const double restZ = change.z - shareXz * change.x - shareYz * restY;
    const double impulseZ = restZ / pivotZ;
    const double impulseY = restY / pivotY - shareYz * impulseZ;
    const double impulseX = change.x / pivotX - shareXy * impulseY - shareXz * impulseZ;
    return math::DVec3{impulseX, impulseY, impulseZ}.toVec3();
}

math::DVec3 Grabber3D::multiply(const math::Mat3& matrix, math::DVec3 value) noexcept {
    return math::DVec3::fromVec3(matrix.getColumn(0)) * value.x + math::DVec3::fromVec3(matrix.getColumn(1)) * value.y + math::DVec3::fromVec3(matrix.getColumn(2)) * value.z;
}

// The point that the grabber pulls toward lies in the world, so it moves with its origin.
void Grabber3D::shift(math::Vec3 offset) {
    target -= offset;
}

void Grabber3D::saveState(WorldState3D::Writer& state) const {
    state.write(options);
    state.write(held ? held->getId() : kNothing);
    state.write(anchor);
    state.write(target);
}

bool Grabber3D::restoreState(WorldState3D::Reader& state) {
    std::uint64_t body = kNothing;
    if (!state.read(options) || !state.read(body) || !state.read(anchor) || !state.read(target)) {
        return false;
    }

    held = body != kNothing ? std::optional(Body3D(&world, world.getKey(), body)) : std::nullopt;
    return true;
}

void Grabber3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
}

void Grabber3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {options.strength, options.spring.frequency, options.spring.damping, anchor.x, anchor.y, anchor.z, target.x, target.y, target.z});
    hash.mix(options.mask);
    hash.mix(held ? held->getId() : kNothing);
}

} // namespace haylen::physics3d
