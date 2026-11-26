#include "haylen/3d/physics/Grabber3D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/3d/physics/World.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

Grabber3D::Grabber3D(World& owner, const Options& settings) : world(owner), options(settings) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    hook = world.addStepHook(World::StepPhase::Before, [this](float deltaSeconds) { update(deltaSeconds); });
}

Grabber3D::~Grabber3D() {
    destroy();
}

void Grabber3D::destroy() noexcept {
    world.removeStepHook(hook);
    hook = 0;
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
    if (!hit || hit->body.getType() != Body::Type::Dynamic) {
        return false;
    }

    grab(hit->body, hit->hit.point);
    return true;
}

void Grabber3D::grab(const Body& body, math::Vec3 point) {
    if (body.getWorldKey() != world.getKey() || !body.isValid() || body.getType() != Body::Type::Dynamic) {
        throw std::invalid_argument("A 3D grabber takes a live dynamic body of its world.");
    }

    if (!point.isFinite()) {
        throw std::invalid_argument("A 3D grabber takes a body by a point of finite numbers.");
    }

    const Body::Transform transform = body.getTransform();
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

    const Body::Transform transform = held->getTransform();
    return transform.position + transform.rotation.rotate(anchor);
}

// The spring accelerates the handle by the stiffness and damping of its frequency, and its force stays below the strength times the weight of the body.
void Grabber3D::update(float deltaSeconds) {
    if (!held || deltaSeconds <= 0.0F) {
        return;
    }

    if (!held->isValid() || held->getType() != Body::Type::Dynamic) {
        held.reset();
        return;
    }

    const math::Vec3 handle = getHandle();
    const float mass = held->getMass();
    const float angular = 2.0F * math::Math::kPi * options.hertz;
    const math::Vec3 pull = (target - handle) * (angular * angular) - held->getVelocityAt(handle) * (2.0F * options.dampingRatio * angular);
    math::Vec3 force = pull * mass;
    const float limit = options.strength * mass * math::Math::kStandardGravity;
    const float size = force.getLength();
    if (size > limit) {
        force = force * (limit / size);
    }

    held->applyForce(force, handle);
}

} // namespace haylen::physics3d
