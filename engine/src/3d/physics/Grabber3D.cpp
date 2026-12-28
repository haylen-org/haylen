#include "haylen/3d/physics/Grabber3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Math.hpp"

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
    const bool finite = std::isfinite(value.strength) && std::isfinite(value.hertz) && std::isfinite(value.dampingRatio);
    if (!finite || value.strength <= 0.0F || value.hertz <= 0.0F || value.dampingRatio <= 0.0F) {
        throw std::invalid_argument("A 3D grabber needs a positive and finite \"strength\", \"hertz\" and \"dampingRatio\".");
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
    const math::Mat3 effectiveMass = getEffectiveMass(*held, handle - held->getWorldCenter());

    const float angular = 2.0F * math::Math::kPi * options.hertz;
    const float spread = 2.0F * options.dampingRatio + deltaSeconds * angular;
    const float stiffness = deltaSeconds * angular * spread;
    const float share = stiffness / (1.0F + stiffness);
    const float bias = angular / spread;

    const math::Vec3 error = handle - target;
    const math::Vec3 velocity = held->getVelocityAt(handle);
    math::Vec3 impulse = effectiveMass * (velocity + error * bias) * -share;
    const float limit = options.strength * held->getMass() * math::Math::kStandardGravity * deltaSeconds;
    const float size = impulse.getLength();
    if (size > limit) {
        impulse = impulse * (limit / size);
    }

    held->applyImpulse(impulse, handle);
}

// The mass that a point of the body at the arm from its center of mass has against a push, the inverse of how much a unit impulse there changes the velocity of that point through the mass and the inverse inertia of the body.
math::Mat3 Grabber3D::getEffectiveMass(const Body3D& body, math::Vec3 arm) {
    const float inverseMass = 1.0F / body.getMass();
    const math::Mat3 inverseInertia = body.getInverseInertia();
    static constexpr std::array<math::Vec3, 3> kAxes{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};
    std::array<math::Vec3, 3> columns{};
    for (std::size_t axis = 0; axis < kAxes.size(); ++axis) {
        const math::Vec3 push = kAxes[axis];
        columns[axis] = push * inverseMass + math::Vec3::cross(inverseInertia * math::Vec3::cross(arm, push), arm);
    }

    return math::Mat3::fromColumns(columns[0], columns[1], columns[2]).getInverse();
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

// A grabber advances nothing of its own: the app moves its target and the body that it holds is a body of the world.
void Grabber3D::hashState(core::Fnv1a<std::uint64_t>&) const {}

} // namespace haylen::physics3d
